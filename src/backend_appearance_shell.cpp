#include "backend.h"
#include "backend_internal.h"
#include "theme.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPainter>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <memory>

using namespace backend_detail;

namespace {

QString stripQuotedLiterals(const QString &format) {
    QString out = format;
    static const QRegularExpression quoted("'[^']*'");
    out.remove(quoted);
    return out;
}

bool isClockWidgetId(const QString &id) {
    return id == "omarchy.clock" || id.endsWith(".clock");
}

} // namespace

// --- Theme & Wallpaper Static Helpers ---

QImage Backend::composeScaledWallpaper(const QImage &src, const QSize &targetSize, const QString &mode,
                                       const QColor &bgColor) {
    if (src.isNull() || !targetSize.isValid())
        return {};

    QImage canvas(targetSize, QImage::Format_RGB32);
    canvas.fill(bgColor.isValid() ? bgColor : QColor("#0e0e10"));
    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    if (mode == "stretch") {
        painter.drawImage(QRect(QPoint(0, 0), targetSize), src);
    } else if (mode == "fit") {
        const QImage scaled = src.scaled(targetSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const QPoint offset((targetSize.width() - scaled.width()) / 2, (targetSize.height() - scaled.height()) / 2);
        painter.drawImage(offset, scaled);
    } else if (mode == "center") {
        const QPoint offset((targetSize.width() - src.width()) / 2, (targetSize.height() - src.height()) / 2);
        painter.drawImage(offset, src);
    } else if (mode == "tile") {
        for (int y = 0; y < targetSize.height(); y += src.height())
            for (int x = 0; x < targetSize.width(); x += src.width())
                painter.drawImage(x, y, src);
    } else {
        const QImage scaled = src.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const QPoint offset((targetSize.width() - scaled.width()) / 2, (targetSize.height() - scaled.height()) / 2);
        painter.drawImage(offset, scaled);
    }

    painter.end();
    return canvas;
}

QVariantMap Backend::inspectThemeEntry(const QString &themeName, const QString &userThemesDir,
                                       const QString &stockThemesDir) {
    QVariantMap entry;
    entry["name"] = themeName;
    entry["mode"] = QStringLiteral("dark");
    entry["isLight"] = false;
    entry["background"] = QString();
    entry["foreground"] = QString();
    entry["accent"] = QString();
    entry["color1"] = QString();
    entry["color2"] = QString();
    entry["color4"] = QString();

    const QString slug = themeName.trimmed().toLower().replace(' ', '-');
    if (slug.isEmpty())
        return entry;

    QHash<QString, QString> kv;
    auto readToml = [&kv](const QString &filePath) {
        QFile f(filePath);
        if (!f.open(QIODevice::ReadOnly))
            return;
        static const QRegularExpression lineRe(
            QStringLiteral("^\\s*([A-Za-z0-9_]+)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^#\\s]+))"));
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine());
            const auto m = lineRe.match(line);
            if (!m.hasMatch())
                continue;
            const QString key = m.captured(1).toLower();
            QString val = m.captured(2);
            if (val.isEmpty() && m.capturedStart(3) >= 0)
                val = m.captured(3);
            if (val.isEmpty() && m.capturedStart(4) >= 0)
                val = m.captured(4);
            if (!val.isEmpty())
                kv[key] = val.trimmed();
        }
    };

    const QString stockDir = stockThemesDir.isEmpty() ? QString() : (stockThemesDir + "/" + slug);
    const QString userDir = userThemesDir.isEmpty() ? QString() : (userThemesDir + "/" + slug);
    if (!stockDir.isEmpty())
        readToml(stockDir + "/colors.toml");
    if (!userDir.isEmpty())
        readToml(userDir + "/colors.toml");

    const QString bgHex = kv.value("background", kv.value("bg", kv.value("color0")));
    const QString fgHex = kv.value("foreground", kv.value("fg", kv.value("color7")));
    const QString accentHex = kv.value("accent", kv.value("blue", kv.value("color4")));
    entry["background"] = bgHex;
    entry["foreground"] = fgHex;
    entry["accent"] = accentHex;
    entry["color1"] = kv.value("red", kv.value("color1"));
    entry["color2"] = kv.value("green", kv.value("color2"));
    entry["color4"] = kv.value("blue", kv.value("color4", accentHex));

    bool isLight = false;
    const QString explicitMode = kv.value("mode", kv.value("theme_type")).toLower();
    if (explicitMode == "light") {
        isLight = true;
    } else if (explicitMode == "dark") {
        isLight = false;
    } else if ((!userDir.isEmpty() && QFileInfo::exists(userDir + "/light.mode"))
               || (!stockDir.isEmpty() && QFileInfo::exists(stockDir + "/light.mode"))) {
        isLight = true;
    } else if (!bgHex.isEmpty()) {
        const QColor bg(bgHex);
        if (bg.isValid()) {
            auto linear = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            const double lum = 0.2126 * linear(bg.redF()) + 0.7152 * linear(bg.greenF()) + 0.0722 * linear(bg.blueF());
            isLight = lum > 0.45;
        }
    }

    entry["isLight"] = isLight;
    entry["mode"] = isLight ? QStringLiteral("light") : QStringLiteral("dark");
    return entry;
}

QString Backend::extractThemeRepoUrl(const QString &input) {
    QString text = input.trimmed();
    if (text.isEmpty() || text.contains('\n') || text.contains('\r'))
        return {};

    static const QRegularExpression cmdPrefix("^(?:omarchy\\s+theme\\s+install|omarchy-theme-install)\\s+(.+)$");
    if (const auto m = cmdPrefix.match(text); m.hasMatch())
        text = m.captured(1).trimmed();

    if ((text.startsWith('"') && text.endsWith('"')) || (text.startsWith('\'') && text.endsWith('\'')))
        text = text.mid(1, text.size() - 2).trimmed();

    if (text.isEmpty() || text.startsWith('-') || text.contains(QRegularExpression("\\s")))
        return {};

    if (text.startsWith("https://") || text.startsWith("http://")
        || text.startsWith("git@") || text.startsWith("ssh://")) {
        return text;
    }

    static const QRegularExpression githubShorthand("^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$");
    if (githubShorthand.match(text).hasMatch())
        return QStringLiteral("https://github.com/") + text;

    return {};
}

// --- Status Bar Clock Format Static Helpers ---

bool Backend::isClockFormat12Hour(const QString &format) {
    const QString stripped = stripQuotedLiterals(format);
    if (stripped.contains("AP", Qt::CaseInsensitive))
        return true;
    static const QRegularExpression lowerH("\\bh{1,2}\\b");
    return lowerH.match(stripped).hasMatch();
}

bool Backend::clockFormatHasSeconds(const QString &format) {
    return stripQuotedLiterals(format).contains('s');
}

QString Backend::convertClockFormat12Hour(const QString &format, bool use12Hour) {
    if (format.trimmed().isEmpty())
        return use12Hour ? QStringLiteral("h:mm AP") : QStringLiteral("HH:mm");
    if (isClockFormat12Hour(format) == use12Hour)
        return format;

    QString out = format;
    if (use12Hour) {
        static const QRegularExpression re24("HH?(:mm(?::ss)?)");
        if (re24.match(out).hasMatch())
            out.replace(re24, QStringLiteral("h\\1 AP"));
        return out;
    } else {
        static const QRegularExpression re12("hh?(:mm(?::ss)?)\\s*(?:AP|ap|A|a)?");
        if (re12.match(out).hasMatch())
            out.replace(re12, QStringLiteral("HH\\1"));
        return out.trimmed();
    }
}

QString Backend::convertClockFormatSeconds(const QString &format, bool showSeconds) {
    if (format.trimmed().isEmpty())
        return showSeconds ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm");
    if (clockFormatHasSeconds(format) == showSeconds)
        return format;

    QString out = format;
    if (showSeconds) {
        static const QRegularExpression reMin(":mm(?!:ss)");
        if (reMin.match(out).hasMatch())
            out.replace(reMin, QStringLiteral(":mm:ss"));
    } else {
        static const QRegularExpression reSec(":ss?");
        out.remove(reSec);
    }
    return out;
}

QString Backend::formatClockPreview(const QString &format, const QDateTime &dt) {
    if (format.trimmed().isEmpty())
        return {};
    const int weekNum = dt.date().weekNumber();
    const QString weekStr = QStringLiteral("%1").arg(weekNum, 2, 10, QLatin1Char('0'));

    // Replace unquoted `ww` with quoted two-digit ISO week so Qt's toString renders it cleanly.
    QString resolved;
    resolved.reserve(format.size() + 8);
    bool inQuote = false;
    for (int i = 0; i < format.size(); ++i) {
        const QChar c = format[i];
        if (c == '\'') {
            inQuote = !inQuote;
            resolved.append(c);
        } else if (!inQuote && i + 1 < format.size() && c == 'w' && format[i + 1] == 'w') {
            resolved.append(weekStr);
            ++i;
        } else {
            resolved.append(c);
        }
    }
    return QLocale().toString(dt, resolved);
}

// --- Appearance & Wallpaper ---

void Backend::readWallpaperInfo() {
    QString linkedPath;
    const QString bgLink = m_paths.themeCurrentDir + "/background";
    if (QFileInfo::exists(bgLink)) {
        const QString canonical = QFileInfo(bgLink).canonicalFilePath();
        linkedPath = canonical.isEmpty() ? bgLink : canonical;
    }

    QString savedSource;
    QString savedScaling = "fill";
    if (!m_paths.wallpaperStateJson.isEmpty()) {
        if (QFile f(m_paths.wallpaperStateJson); f.open(QIODevice::ReadOnly)) {
            const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
            savedSource = obj.value("source").toString();
            const QString s = obj.value("scaling").toString();
            if (s == "fill" || s == "fit" || s == "stretch" || s == "center" || s == "tile")
                savedScaling = s;
        }
    }

    const QString scaledCanonical = QFileInfo(m_paths.scaledWallpaperOutput).canonicalFilePath();
    const bool usingScaled = !linkedPath.isEmpty()
                             && (linkedPath == m_paths.scaledWallpaperOutput
                                 || (!scaledCanonical.isEmpty() && linkedPath == scaledCanonical));

    QString resolvedSource = linkedPath;
    QString resolvedScaling = "fill";
    if (usingScaled && !savedSource.isEmpty() && QFileInfo::exists(savedSource)) {
        resolvedSource = savedSource;
        resolvedScaling = savedScaling;
    }

    QStringList searchDirs;
    const QString themeSlug = readTrimmedFile(m_paths.themeCurrentDir + "/theme.name");
    if (!m_paths.userBackgroundsDir.isEmpty() && !themeSlug.isEmpty())
        searchDirs << (m_paths.userBackgroundsDir + "/" + themeSlug);
    if (!m_paths.themeCurrentDir.isEmpty())
        searchDirs << (m_paths.themeCurrentDir + "/theme/backgrounds");

    QVariantList wallpapers;
    QSet<QString> seen;
    for (const QString &dirPath : searchDirs) {
        const QDir dir(dirPath);
        if (!dir.exists())
            continue;
        const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
        for (const QFileInfo &fi : entries) {
            const QString path = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
            if (!isWallpaperFile(path) || seen.contains(path))
                continue;
            seen.insert(path);
            QVariantMap item;
            item["path"] = path;
            item["name"] = fi.fileName();
            item["url"] = QUrl::fromLocalFile(path);
            item["isVideo"] = isVideoFile(path);
            wallpapers << item;
        }
    }

    ++m_wallpaperRevision;
    m_currentWallpaperPath = resolvedSource;
    m_currentWallpaperName = resolvedSource.isEmpty() ? QString() : QFileInfo(resolvedSource).fileName();
    m_currentWallpaperIsVideo = isVideoFile(resolvedSource);
    if (!resolvedSource.isEmpty() && !m_currentWallpaperIsVideo) {
        QUrl url = QUrl::fromLocalFile(resolvedSource);
        url.setQuery("v=" + QString::number(m_wallpaperRevision));
        m_currentWallpaperUrl = url;
    } else {
        m_currentWallpaperUrl = QUrl();
    }
    m_wallpaperScaling = resolvedScaling;
    m_availableWallpapers = wallpapers;
    emit appearanceChanged();
}

void Backend::saveWallpaperState(const QString &sourcePath, const QString &scalingMode) {
    if (m_paths.wallpaperStateJson.isEmpty())
        return;
    markSelfWrite();
    QDir().mkpath(QFileInfo(m_paths.wallpaperStateJson).absolutePath());
    QSaveFile out(m_paths.wallpaperStateJson);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly))
        return;
    QJsonObject obj;
    obj["source"] = sourcePath;
    obj["scaling"] = scalingMode;
    out.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    out.commit();
}

void Backend::refreshAppearance() {
    readWallpaperInfo();

    runQuery("omarchy", {"theme", "current"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_currentTheme = firstNonEmptyLine(res.stdoutText);
            emit appearanceChanged();
        }
    });

    runQuery("omarchy", {"theme", "list"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_availableThemes = nonEmptyLines(res.stdoutText);
            m_themeEntries.clear();
            m_themeEntries.reserve(m_availableThemes.size());
            for (const QString &name : m_availableThemes)
                m_themeEntries << inspectThemeEntry(name, m_paths.userThemesDir, m_paths.stockThemesDir);
            emit appearanceChanged();
        }
    });

    runQuery("omarchy", {"hyprland", "corners"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_windowCorners = val;
                emit appearanceChanged();
            }
        }
    });

    runQuery("omarchy", {"hyprland", "window", "transparency"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_windowTransparency = val;
                emit appearanceChanged();
            }
        }
    });

    runQuery("omarchy-hyprland-animations-off", {}, [this](const SystemRunner::Result &res) {
        if (res.started && !res.timedOut) {
            m_animationsEnabled = (res.exitCode != 0);
            emit appearanceChanged();
        }
    });

    runQuery("omarchy", {"font", "current"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_currentFont = firstNonEmptyLine(res.stdoutText);
            emit appearanceChanged();
        }
    });

    runQuery("omarchy", {"font", "list"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_availableFonts = nonEmptyLines(res.stdoutText);
            emit appearanceChanged();
        }
    });

    runQuery("omarchy", {"icons", "current"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_currentIconSet = firstNonEmptyLine(res.stdoutText);
            emit appearanceChanged();
        }
    });

    runQuery("omarchy", {"icons", "list"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_availableIconSets = nonEmptyLines(res.stdoutText);
            emit appearanceChanged();
        }
    });
}

void Backend::setTheme(const QString &name) {
    if (name.isEmpty())
        return;
    m_currentTheme = name;
    emit appearanceChanged();
    runAction("omarchy", {"theme", "set", name}, "themeApplied", "appearance", 20000);
}

void Backend::installTheme(const QString &source) {
    const QString url = extractThemeRepoUrl(source);
    if (url.isEmpty()) {
        setStatus("invalidThemeSource", {}, true);
        return;
    }
    runAction("omarchy", {"theme", "install", url}, "themeInstalled", "appearance", 60000);
}

void Backend::updateThemes() {
    runAction("omarchy", {"theme", "update"}, "themesUpdated", "appearance", 60000);
}

void Backend::nextWallpaper() {
    runAction("omarchy", {"theme", "bg", "next"}, "wallpaperChanged", "appearance");
}

void Backend::setWallpaper(const QString &path) {
    if (path.isEmpty())
        return;
    applyWallpaperWithScaling(path, m_wallpaperScaling);
}

void Backend::setWallpaperScaling(const QString &mode) {
    if (mode != "fill" && mode != "fit" && mode != "stretch" && mode != "center" && mode != "tile")
        return;
    m_wallpaperScaling = mode;
    emit appearanceChanged();
    if (m_currentWallpaperPath.isEmpty()) {
        saveWallpaperState({}, mode);
        return;
    }
    applyWallpaperWithScaling(m_currentWallpaperPath, mode);
}

void Backend::chooseWallpaperFile(const QString &title) {
    if (!m_filePicker) {
        setStatus("missingTool", "xdg-desktop-portal", true);
        return;
    }
    m_filePicker->openImage(title, [this](const QString &path, const QString &error) {
        if (!error.isEmpty()) {
            setStatus("actionFailed", error, true);
            return;
        }
        if (!path.isEmpty())
            setWallpaper(path);
    });
}

void Backend::applyWallpaperWithScaling(const QString &sourcePath, const QString &scalingMode) {
    const QString canonical = QFileInfo(sourcePath).canonicalFilePath();
    const QString resolved = canonical.isEmpty() ? sourcePath : canonical;
    saveWallpaperState(resolved, scalingMode);

    ++m_wallpaperRevision;
    m_currentWallpaperPath = resolved;
    m_currentWallpaperName = QFileInfo(resolved).fileName();
    m_currentWallpaperIsVideo = isVideoFile(resolved);
    m_wallpaperScaling = scalingMode;
    if (!m_currentWallpaperIsVideo) {
        QUrl url = QUrl::fromLocalFile(resolved);
        url.setQuery("v=" + QString::number(m_wallpaperRevision));
        m_currentWallpaperUrl = url;
    } else {
        m_currentWallpaperUrl = QUrl();
    }
    emit appearanceChanged();

    if (scalingMode == "fill" || m_currentWallpaperIsVideo || m_paths.scaledWallpaperOutput.isEmpty()) {
        runAction("omarchy", {"theme", "bg", "set", resolved}, "wallpaperChanged", "");
        return;
    }

    QSize targetSize(1920, 1080);
    if (!m_monitors.isEmpty()) {
        const QVariantMap primary = m_monitors[0].toMap();
        const int w = primary.value("width").toInt();
        const int h = primary.value("height").toInt();
        if (w >= 640 && h >= 480)
            targetSize = QSize(w, h);
    }

    const Theme::Palette pal = Theme::readThemeColors(m_paths.themeCurrentDir + "/theme/colors.toml");
    const QColor bgColor = pal.colors.value("background", QColor("#0e0e10"));
    const QString outputPath = m_paths.scaledWallpaperOutput;

    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    QPointer<Backend> guard(this);
    auto locker = std::make_shared<QEventLoopLocker>();
    QThread *worker = QThread::create([guard, locker, resolved, targetSize, scalingMode, bgColor, outputPath]() {
        QString error;
        const QImage src(resolved);
        if (src.isNull()) {
            error = QStringLiteral("Could not read image");
        } else {
            const QImage rendered = composeScaledWallpaper(src, targetSize, scalingMode, bgColor);
            QDir().mkpath(QFileInfo(outputPath).absolutePath());
            QSaveFile out(outputPath);
            out.setDirectWriteFallback(false);
            if (!out.open(QIODevice::WriteOnly) || !rendered.save(&out, "PNG") || !out.commit())
                error = out.errorString();
        }
        if (guard) {
            QMetaObject::invokeMethod(
                guard,
                [guard, error, outputPath]() {
                    if (!guard)
                        return;
                    guard->m_pendingOps = std::max(0, guard->m_pendingOps - 1);
                    if (guard->m_pendingOps == 0)
                        emit guard->busyChanged();
                    if (!error.isEmpty()) {
                        guard->setStatus("actionFailed", error, true);
                        return;
                    }
                    guard->runAction("omarchy", {"theme", "bg", "set", outputPath}, "wallpaperChanged", "");
                },
                Qt::QueuedConnection);
        }
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void Backend::setWindowCorners(const QString &mode) {
    m_windowCorners = mode;
    emit appearanceChanged();
    runAction("omarchy", {"hyprland", "corners", mode}, "saved", "appearance+windows");
}

void Backend::setWindowTransparency(const QString &mode) {
    m_windowTransparency = mode;
    emit appearanceChanged();
    runAction("omarchy", {"hyprland", "window", "transparency", mode}, "saved", "appearance+windows");
}

void Backend::setAnimationsEnabled(bool enabled) {
    m_animationsEnabled = enabled;
    emit appearanceChanged();
    runAction("omarchy", {"toggle", "animations", enabled ? "on" : "off"}, "saved", "appearance+windows");
}

void Backend::setFont(const QString &font) {
    if (font.isEmpty())
        return;
    m_currentFont = font;
    emit appearanceChanged();
    runAction("omarchy", {"font", "set", font}, "saved", "appearance");
}

void Backend::setIconSet(const QString &iconSet) {
    if (iconSet.isEmpty())
        return;
    m_currentIconSet = iconSet;
    emit appearanceChanged();
    runAction("omarchy", {"icons", "set", iconSet}, "saved", "appearance");
}

// --- Desktop & Shell + Status Bar Clock ---

void Backend::readClockConfig() {
    QString fmt = QStringLiteral("dddd HH:mm");
    QString vFmt = QStringLiteral("HH\n—\nmm");

    if (QFile file(m_paths.shellJson); file.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        const QJsonObject layout = root.value("bar").toObject().value("layout").toObject();
        static const QStringList zones{"left", "centerBegin", "center", "centerEnd", "right"};
        bool found = false;
        for (const QString &zone : zones) {
            for (const QJsonValue &val : layout.value(zone).toArray()) {
                const QJsonObject obj = val.toObject();
                if (isClockWidgetId(obj.value("id").toString())) {
                    if (obj.contains("format") && !obj.value("format").toString().isEmpty())
                        fmt = obj.value("format").toString();
                    if (obj.contains("verticalFormat") && !obj.value("verticalFormat").toString().isEmpty())
                        vFmt = obj.value("verticalFormat").toString();
                    found = true;
                    break;
                }
            }
            if (found)
                break;
        }
    }

    if (fmt != m_clockFormat || vFmt != m_clockVerticalFormat) {
        m_clockFormat = fmt;
        m_clockVerticalFormat = vFmt;
        emit clockChanged();
    }
}

bool Backend::writeClockConfig(const QString &format, const QString &verticalFormat) {
    if (m_paths.shellJson.isEmpty())
        return false;

    QJsonObject root;
    if (QFile existing(m_paths.shellJson); existing.open(QIODevice::ReadOnly)) {
        const QJsonDocument parsed = QJsonDocument::fromJson(existing.readAll());
        if (parsed.isObject())
            root = parsed.object();
    }

    QJsonObject bar = root.value("bar").toObject();
    QJsonObject layout = bar.value("layout").toObject();
    static const QStringList zones{"left", "centerBegin", "center", "centerEnd", "right"};
    bool updatedAny = false;

    for (const QString &zone : zones) {
        if (!layout.contains(zone) || !layout.value(zone).isArray())
            continue;
        QJsonArray arr = layout.value(zone).toArray();
        bool changedZone = false;
        for (int i = 0; i < arr.size(); ++i) {
            QJsonObject obj = arr[i].toObject();
            if (isClockWidgetId(obj.value("id").toString())) {
                if (!format.isEmpty())
                    obj["format"] = format;
                if (!verticalFormat.isEmpty())
                    obj["verticalFormat"] = verticalFormat;
                arr[i] = obj;
                changedZone = true;
                updatedAny = true;
            }
        }
        if (changedZone)
            layout[zone] = arr;
    }

    if (!updatedAny) {
        QJsonArray center = layout.value("center").toArray();
        QJsonObject clockObj;
        clockObj["id"] = QStringLiteral("omarchy.clock");
        if (!format.isEmpty())
            clockObj["format"] = format;
        if (!verticalFormat.isEmpty())
            clockObj["verticalFormat"] = verticalFormat;
        center.append(clockObj);
        layout["center"] = center;
    }

    bar["layout"] = layout;
    root["bar"] = bar;

    QDir().mkpath(QFileInfo(m_paths.shellJson).absolutePath());
    markSelfWrite();
    QSaveFile out(m_paths.shellJson);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        setStatus("actionFailed", out.errorString(), true);
        return false;
    }
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!out.commit()) {
        setStatus("actionFailed", out.errorString(), true);
        return false;
    }
    return true;
}

void Backend::setClockFormat(const QString &format) {
    const QString trimmed = format.trimmed();
    if (trimmed.isEmpty())
        return;
    if (!writeClockConfig(trimmed, m_clockVerticalFormat))
        return;
    m_clockFormat = trimmed;
    emit clockChanged();
    setStatus("saved", {}, false);
}

void Backend::setClockVerticalFormat(const QString &format) {
    if (format.trimmed().isEmpty())
        return;
    if (!writeClockConfig(m_clockFormat, format))
        return;
    m_clockVerticalFormat = format;
    emit clockChanged();
    setStatus("saved", {}, false);
}

void Backend::setClockUse12Hour(bool use12Hour) {
    const QString next = convertClockFormat12Hour(m_clockFormat, use12Hour);
    QString nextVert = m_clockVerticalFormat;
    if (use12Hour && m_clockVerticalFormat == "HH\n—\nmm")
        nextVert = QStringLiteral("h\n—\nmm\nAP");
    else if (!use12Hour && m_clockVerticalFormat == "h\n—\nmm\nAP")
        nextVert = QStringLiteral("HH\n—\nmm");

    if (!writeClockConfig(next, nextVert))
        return;
    m_clockFormat = next;
    m_clockVerticalFormat = nextVert;
    emit clockChanged();
    setStatus("saved", {}, false);
}

void Backend::setClockShowSeconds(bool showSeconds) {
    const QString next = convertClockFormatSeconds(m_clockFormat, showSeconds);
    if (!writeClockConfig(next, m_clockVerticalFormat))
        return;
    m_clockFormat = next;
    emit clockChanged();
    setStatus("saved", {}, false);
}

QString Backend::previewClockFormat(const QString &format) const {
    return formatClockPreview(format, QDateTime::currentDateTime());
}

void Backend::refreshShell() {
    readLocalToggles();
    readClockConfig();

    runQuery("omarchy", {"bar", "position"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_barPosition = val;
                emit shellChanged();
            }
        }
    });

    runQuery("omarchy", {"bar", "background"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_barBackground = val;
                emit shellChanged();
            }
        }
    });

    runQuery("omarchy", {"dock", "position"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_dockPosition = val;
                emit shellChanged();
            }
        }
    });

    runQuery("omarchy", {"dock", "visibility"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_dockVisibility = val;
                emit shellChanged();
            }
        }
    });
}

void Backend::setBarVisible(bool visible) {
    m_barVisible = visible;
    emit shellChanged();
    runAction("omarchy", {"toggle", "bar", visible ? "off" : "on"}, "saved", "shell");
}

void Backend::setBarPosition(const QString &position) {
    m_barPosition = position;
    emit shellChanged();
    runAction("omarchy", {"bar", "position", position}, "saved", "shell");
}

void Backend::setBarBackground(const QString &background) {
    m_barBackground = background;
    emit shellChanged();
    runAction("omarchy", {"bar", "background", background}, "saved", "shell");
}

void Backend::setDockPosition(const QString &position) {
    m_dockPosition = position;
    emit shellChanged();
    runAction("omarchy", {"dock", "position", position}, "saved", "shell");
}

void Backend::setDockVisibility(const QString &visibility) {
    m_dockVisibility = visibility;
    emit shellChanged();
    runAction("omarchy", {"dock", "visibility", visibility}, "saved", "shell");
}

void Backend::setFullscreenDesktop(bool enabled) {
    m_fullscreenDesktop = enabled;
    emit shellChanged();
    runAction("omarchy", {"toggle", "fullscreen-desktop", enabled ? "on" : "off"}, "saved", "shell");
}

void Backend::restartShell() {
    runAction("omarchy", {"restart", "shell"}, "restarted", "shell");
}

// --- Notifications & Focus ---

void Backend::refreshNotifications() {
    readLocalToggles();
    runQuery("omarchy-shell", {"notifications", "isDnd"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_doNotDisturb = firstNonEmptyLine(res.stdoutText) == "on";
            emit notificationsChanged();
        }
    });
}

void Backend::setDoNotDisturb(bool enabled) {
    if (enabled == m_doNotDisturb)
        return;
    m_doNotDisturb = enabled;
    emit notificationsChanged();
    runAction("omarchy", {"toggle", "notification", "silencing"}, "saved", "notifications");
}

void Backend::setScreensaverEnabled(bool enabled) {
    if (enabled == m_screensaverEnabled)
        return;
    m_screensaverEnabled = enabled;
    emit notificationsChanged();
    runAction("omarchy", {"toggle", "screensaver"}, "saved", "notifications");
}

void Backend::setCrashCaptureEnabled(bool enabled) {
    if (enabled == m_crashCaptureEnabled)
        return;
    m_crashCaptureEnabled = enabled;
    emit notificationsChanged();
    runAction("omarchy", {"toggle", "crash-capture"}, "saved", "notifications");
}

// --- Power & Battery ---

void Backend::refreshPower() {
    readLocalToggles();
    readBatteryInfo();
    readIdleTimers();

    runQuery("powerprofilesctl", {"list"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        QStringList profiles;
        QString active;
        static const QRegularExpression re("^([* ])\\s+([a-z-]+):$");
        for (const QString &line : res.stdoutText.split('\n')) {
            const auto m = re.match(line);
            if (m.hasMatch()) {
                const QString name = m.captured(2);
                profiles << name;
                if (m.captured(1) == "*")
                    active = name;
            }
        }
        if (!profiles.isEmpty())
            m_availablePowerProfiles = profiles;
        if (!active.isEmpty())
            m_powerProfile = active;
        emit powerChanged();
    });

    runQuery("omarchy", {"toggle", "idle", "status"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        const QJsonObject obj = QJsonDocument::fromJson(res.stdoutText.toUtf8()).object();
        m_stayAwake = obj.value("enabled").toBool();
        emit powerChanged();
    });
}

void Backend::setPowerProfile(const QString &profile) {
    m_powerProfile = profile;
    emit powerChanged();
    runAction("omarchy", {"powerprofiles", "set", "autodetect", profile}, "saved", "power");
}

void Backend::setStayAwake(bool enabled) {
    m_stayAwake = enabled;
    emit powerChanged();
    runAction("omarchy", {"toggle", "idle", enabled ? "stay-awake" : "allow-idle"}, "saved", "power");
}

void Backend::setSuspendEnabled(bool enabled) {
    if (enabled == m_suspendEnabled)
        return;
    m_suspendEnabled = enabled;
    emit powerChanged();
    runAction("omarchy", {"toggle", "suspend"}, "saved", "power");
}

void Backend::setIdleTimers(int screensaverSeconds, int lockSeconds) {
    screensaverSeconds = std::max(0, screensaverSeconds);
    lockSeconds = std::max(0, lockSeconds);

    QJsonObject root;
    if (QFile existing(m_paths.shellJson); existing.open(QIODevice::ReadOnly)) {
        const QJsonDocument parsed = QJsonDocument::fromJson(existing.readAll());
        if (parsed.isObject())
            root = parsed.object();
    }
    QJsonObject idle = root.value("idle").toObject();
    idle["screensaver"] = screensaverSeconds;
    idle["lock"] = lockSeconds;
    root["idle"] = idle;

    QDir().mkpath(QFileInfo(m_paths.shellJson).absolutePath());
    markSelfWrite();
    QSaveFile out(m_paths.shellJson);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        setStatus("actionFailed", out.errorString(), true);
        return;
    }
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!out.commit()) {
        setStatus("actionFailed", out.errorString(), true);
        return;
    }

    m_idleScreensaverSeconds = screensaverSeconds;
    m_idleLockSeconds = lockSeconds;
    emit powerChanged();
    setStatus("saved", {}, false);
}
