#include "backend.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStorageInfo>
#include <QSysInfo>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <memory>

#include "portalfilepicker.h"
#include "theme.h"

namespace {

QString readTrimmedFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).trimmed();
}

QString firstNonEmptyLine(const QString &text) {
    for (const QString &line : text.split('\n')) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            return trimmed;
    }
    return {};
}

QStringList nonEmptyLines(const QString &text) {
    QStringList out;
    for (const QString &line : text.split('\n')) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            out << trimmed;
    }
    return out;
}

int rotationFromTransform(int transform) {
    switch (transform % 4) {
    case 1: return 90;
    case 2: return 180;
    case 3: return 270;
    default: return 0;
    }
}

bool isInternalConnector(const QString &name) {
    return name.startsWith("eDP-") || name.startsWith("LVDS-") || name.startsWith("DSI-");
}

bool isVideoFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "mp4" || ext == "m4v" || ext == "mov" || ext == "webm" || ext == "mkv" || ext == "avi";
}

bool isWallpaperFile(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    return ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "bmp" || ext == "webp"
           || isVideoFile(path);
}

} // namespace

Backend::Paths Backend::Paths::defaults() {
    const QString home = QDir::homePath();
    return {
        home + "/.config/omarchy/shell.json",
        home + "/.local/state/omarchy/toggles",
        "/sys/class/power_supply",
        "/proc/meminfo",
        "/proc/uptime",
        "/proc/cpuinfo",
        home + "/.local/state/omarchy/current",
        home + "/.config/omarchy/backgrounds",
        home + "/.local/state/omarchy/settings-wallpaper.json",
        home + "/.local/state/omarchy/settings-wallpaper-scaled.png",
        home + "/.local/share/applications",
        "/usr/share/applications",
        "/etc/passwd",
        "/etc/group",
        home + "/.face",
    };
}

Backend::Backend(QObject *parent)
    : Backend(new ProcessSystemRunner(nullptr), Paths::defaults(), true, parent, new PortalFilePicker(nullptr)) {
    m_runner->setParent(this);
    m_filePicker->setParent(this);
}

Backend::Backend(SystemRunner *runner, const Paths &paths, bool autoRefresh, QObject *parent, FilePicker *filePicker)
    : QObject(parent), m_runner(runner), m_filePicker(filePicker), m_paths(paths) {
    m_userName = qEnvironmentVariable("USER");
    if (m_userName.isEmpty())
        m_userName = QDir::home().dirName();
    m_hostName = QSysInfo::machineHostName();
    m_kernelVersion = QSysInfo::kernelVersion();

    m_statusTimer.setSingleShot(true);
    m_statusTimer.setInterval(4500);
    connect(&m_statusTimer, &QTimer::timeout, this, &Backend::dismissStatus);

    initWatchers();

    if (autoRefresh)
        QTimer::singleShot(0, this, &Backend::refreshAll);
}

void Backend::setAvatarProvider(AvatarImageProvider *provider) {
    m_avatarProvider = provider;
    if (!m_avatarProvider)
        return;
    for (const QVariant &entry : m_userAccounts) {
        const QVariantMap u = entry.toMap();
        m_avatarProvider->setAvatarPath(u.value("username").toString(), u.value("avatarPath").toString());
    }
    if (m_hasUserAvatar && !m_userName.isEmpty())
        m_avatarProvider->setAvatarPath(m_userName, m_paths.userFaceFile);
}

void Backend::initWatchers() {
    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(150);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_watchDebounce.start(); });
    connect(&m_watchDebounce, &QTimer::timeout, this, [this] {
        rearmWatchers();
        readLocalToggles();
        readIdleTimers();
        refreshAppearance();
        refreshShell();
        refreshNotifications();
        refreshPower();
    });
    rearmWatchers();
}

void Backend::rearmWatchers() {
    const QStringList existing = m_watcher.files() + m_watcher.directories();
    if (!existing.isEmpty())
        m_watcher.removePaths(existing);

    const QStringList candidates = {
        m_paths.shellJson,
        QFileInfo(m_paths.shellJson).absolutePath(),
        m_paths.togglesDir,
        m_paths.togglesDir + "/hypr",
        m_paths.themeCurrentDir,
    };
    for (const QString &path : candidates) {
        if (!path.isEmpty() && QFileInfo::exists(path))
            m_watcher.addPath(path);
    }
}

void Backend::dismissStatus() {
    m_statusTimer.stop();
    if (m_statusKey.isEmpty() && m_statusDetail.isEmpty())
        return;
    m_statusKey.clear();
    m_statusDetail.clear();
    m_statusIsError = false;
    emit statusChanged();
}

void Backend::setStatus(const QString &key, const QString &detail, bool isError) {
    m_statusKey = key;
    m_statusDetail = detail.trimmed();
    m_statusIsError = isError;
    emit statusChanged();
    if (!isError)
        m_statusTimer.start();
    else
        m_statusTimer.stop();
}

void Backend::runQuery(const QString &program, const QStringList &args, SystemRunner::Callback callback,
                       int timeoutMs) {
    if (!m_runner)
        return;
    m_runner->run(program, args, std::move(callback), timeoutMs, false);
}

void Backend::runAction(const QString &program, const QStringList &args, const QString &successKey,
                        const QString &refreshTarget, int timeoutMs) {
    if (!m_runner)
        return;
    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    m_runner->run(
        program, args,
        [this, program, successKey, refreshTarget](const SystemRunner::Result &result) {
            m_pendingOps = std::max(0, m_pendingOps - 1);
            if (m_pendingOps == 0)
                emit busyChanged();

            if (!result.started) {
                setStatus("missingTool", program, true);
            } else if (result.timedOut) {
                setStatus("commandTimedOut", program, true);
            } else if (result.exitCode != 0) {
                const QString detail = firstNonEmptyLine(result.stderrText.isEmpty() ? result.stdoutText : result.stderrText);
                setStatus("actionFailed", detail.isEmpty() ? program : detail, true);
            } else if (!successKey.isEmpty()) {
                setStatus(successKey, {}, false);
            }

            if (!refreshTarget.isEmpty())
                refreshSection(refreshTarget);
        },
        timeoutMs, true);
}

void Backend::runSequence(const QList<CommandStep> &steps, const QString &successKey,
                          const QString &refreshTarget, int timeoutMs) {
    if (!m_runner || steps.isEmpty())
        return;

    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    auto execStep = std::make_shared<std::function<void(int)>>();
    *execStep = [this, steps, successKey, refreshTarget, timeoutMs, execStep](int index) {
        if (index >= steps.size()) {
            m_pendingOps = std::max(0, m_pendingOps - 1);
            if (m_pendingOps == 0)
                emit busyChanged();
            if (!successKey.isEmpty())
                setStatus(successKey, {}, false);
            if (!refreshTarget.isEmpty())
                refreshSection(refreshTarget);
            return;
        }

        const CommandStep step = steps[index];
        m_runner->run(
            step.program, step.args,
            [this, step, index, refreshTarget, execStep](const SystemRunner::Result &result) {
                if (!result.ok() && !step.ignoreFailure) {
                    m_pendingOps = std::max(0, m_pendingOps - 1);
                    if (m_pendingOps == 0)
                        emit busyChanged();
                    if (!result.started)
                        setStatus("missingTool", step.program, true);
                    else if (result.timedOut)
                        setStatus("commandTimedOut", step.program, true);
                    else {
                        const QString detail = firstNonEmptyLine(
                            result.stderrText.isEmpty() ? result.stdoutText : result.stderrText);
                        setStatus("actionFailed", detail.isEmpty() ? step.program : detail, true);
                    }
                    if (!refreshTarget.isEmpty())
                        refreshSection(refreshTarget);
                    return;
                }
                (*execStep)(index + 1);
            },
            timeoutMs, true);
    };

    (*execStep)(0);
}

void Backend::refreshAll() {
    readLocalToggles();
    readBatteryInfo();
    readIdleTimers();
    readProcStats();
    refreshNetwork(false);
    refreshBluetooth();
    refreshSound();
    refreshDisplay();
    refreshAppearance();
    refreshShell();
    refreshNotifications();
    refreshPower();
    refreshInput();
    refreshLanguage();
    refreshDefaults();
    refreshApps();
    refreshPlugins();
    refreshUsers();
    refreshAbout();
}

void Backend::refreshSection(const QString &sectionId) {
    if (sectionId == "network")
        refreshNetwork(false);
    else if (sectionId == "bluetooth")
        refreshBluetooth();
    else if (sectionId == "sound")
        refreshSound();
    else if (sectionId == "display")
        refreshDisplay();
    else if (sectionId == "appearance")
        refreshAppearance();
    else if (sectionId == "shell")
        refreshShell();
    else if (sectionId == "notifications")
        refreshNotifications();
    else if (sectionId == "power")
        refreshPower();
    else if (sectionId == "input")
        refreshInput();
    else if (sectionId == "language")
        refreshLanguage();
    else if (sectionId == "defaults" || sectionId == "apps") {
        refreshDefaults();
        refreshApps();
        refreshPlugins();
    } else if (sectionId == "users")
        refreshUsers();
    else if (sectionId == "about")
        refreshAbout();
    else
        refreshAll();
}

// --- Static parsers ---

QStringList Backend::splitNmcliLine(const QString &line) {
    QStringList fields;
    QString current;
    bool escaped = false;
    for (const QChar c : line) {
        if (escaped) {
            current += c;
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == ':') {
            fields << current;
            current.clear();
        } else {
            current += c;
        }
    }
    fields << current;
    return fields;
}

QVariantList Backend::parseNetworkDevices(const QString &output) {
    QVariantList list;
    for (const QString &raw : output.split('\n')) {
        if (raw.trimmed().isEmpty())
            continue;
        const QStringList parts = splitNmcliLine(raw);
        if (parts.size() < 4)
            continue;
        const QString type = parts[1];
        if (type == "loopback" || type == "wifi-p2p")
            continue;
        QVariantMap item;
        item["device"] = parts[0];
        item["type"] = type;
        item["state"] = parts[2];
        item["connection"] = parts[3];
        list << item;
    }
    return list;
}

QVariantList Backend::parseWifiList(const QString &output) {
    QHash<QString, QVariantMap> bySsid;
    for (const QString &raw : output.split('\n')) {
        if (raw.trimmed().isEmpty())
            continue;
        const QStringList parts = splitNmcliLine(raw);
        if (parts.size() < 4)
            continue;
        const QString ssid = parts[1].trimmed();
        if (ssid.isEmpty())
            continue;
        const bool inUse = parts[0].trimmed() == "*";
        const int signal = parts[2].toInt();
        const QString security = parts[3].trimmed();

        const auto existing = bySsid.find(ssid);
        if (existing != bySsid.end()) {
            const bool prevInUse = existing->value("inUse").toBool();
            const int prevSignal = existing->value("signal").toInt();
            if (inUse || (!prevInUse && signal > prevSignal)) {
                (*existing)["inUse"] = prevInUse || inUse;
                (*existing)["signal"] = std::max(prevSignal, signal);
                if (!security.isEmpty())
                    (*existing)["security"] = security;
            }
        } else {
            QVariantMap entry;
            entry["ssid"] = ssid;
            entry["signal"] = signal;
            entry["security"] = security.isEmpty() ? QStringLiteral("Open") : security;
            entry["secured"] = !security.isEmpty() && security != "--";
            entry["inUse"] = inUse;
            bySsid.insert(ssid, entry);
        }
    }

    QVariantList list;
    for (auto it = bySsid.constBegin(); it != bySsid.constEnd(); ++it)
        list << it.value();
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["inUse"].toBool() != mb["inUse"].toBool())
            return ma["inUse"].toBool();
        return ma["signal"].toInt() > mb["signal"].toInt();
    });
    return list;
}

bool Backend::parseWpctlVolume(const QString &output, int *percent, bool *muted) {
    // Format: "Volume: 0.80" or "Volume: 1.00 [MUTED]"
    static const QRegularExpression re("Volume:\\s*([0-9]+(?:\\.[0-9]+)?)");
    const auto match = re.match(output);
    if (!match.hasMatch())
        return false;
    if (percent)
        *percent = std::clamp(static_cast<int>(std::lround(match.captured(1).toDouble() * 100.0)), 0, 150);
    if (muted)
        *muted = output.contains("[MUTED]");
    return true;
}

QVariantList Backend::parseAudioDevices(const QString &jsonOutput, const QString &defaultName, bool skipMonitors) {
    QVariantList list;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonOutput.toUtf8());
    if (!doc.isArray())
        return list;

    for (const QJsonValue &val : doc.array()) {
        const QJsonObject obj = val.toObject();
        const QString name = obj.value("name").toString();
        if (name.isEmpty())
            continue;
        if (skipMonitors && (name.endsWith(".monitor") || obj.value("monitor_source").toString() == name))
            continue;
        if (skipMonitors && obj.value("properties").toObject().value("device.class").toString() == "monitor")
            continue;

        QString description = obj.value("description").toString();
        if (description.isEmpty())
            description = name;
        QVariantMap item;
        item["name"] = name;
        item["description"] = description;
        item["isDefault"] = (name == defaultName);
        list << item;
    }
    return list;
}

QVariantList Backend::parseMonitors(const QString &jsonOutput) {
    QVariantList list;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonOutput.toUtf8());
    if (!doc.isArray())
        return list;

    for (const QJsonValue &val : doc.array()) {
        const QJsonObject obj = val.toObject();
        const QString name = obj.value("name").toString();
        const QString mirrorOf = obj.value("mirrorOf").toString();
        QVariantMap mon;
        mon["id"] = obj.value("id").toInt();
        mon["name"] = name;
        mon["description"] = obj.value("description").toString();
        mon["make"] = obj.value("make").toString();
        mon["model"] = obj.value("model").toString();
        mon["width"] = obj.value("width").toInt();
        mon["height"] = obj.value("height").toInt();
        mon["refreshRate"] = static_cast<int>(std::lround(obj.value("refreshRate").toDouble()));
        mon["scale"] = obj.value("scale").toDouble(1.0);
        mon["rotation"] = rotationFromTransform(obj.value("transform").toInt());
        mon["focused"] = obj.value("focused").toBool();
        mon["vrr"] = obj.value("vrr").toBool();
        mon["disabled"] = obj.value("disabled").toBool();
        mon["mirrorOf"] = mirrorOf;
        mon["mirrored"] = !mirrorOf.isEmpty() && mirrorOf != "none";
        mon["isInternal"] = isInternalConnector(name);
        list << mon;
    }

    // Order the built-in display first when present, then by Hyprland id so
    // Primary (Display 1) and Secondary (Display 2+) stay stable even when one
    // display is disabled.
    std::stable_sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["isInternal"].toBool() != mb["isInternal"].toBool())
            return ma["isInternal"].toBool();
        return ma["id"].toInt() < mb["id"].toInt();
    });

    for (int i = 0; i < list.size(); ++i) {
        QVariantMap mon = list[i].toMap();
        mon["displayNumber"] = i + 1;
        mon["isPrimary"] = (i == 0);
        mon["role"] = (i == 0) ? QStringLiteral("primary") : QStringLiteral("secondary");
        list[i] = mon;
    }

    return list;
}

QString Backend::inferDisplayMode(const QVariantList &monitors) {
    if (monitors.size() < 2)
        return QStringLiteral("primary");

    const bool primaryActive = !monitors[0].toMap().value("disabled").toBool();
    bool anySecondaryActive = false;
    bool anyMirrored = false;
    for (int i = 0; i < monitors.size(); ++i) {
        const QVariantMap mon = monitors[i].toMap();
        if (mon.value("mirrored").toBool())
            anyMirrored = true;
        if (i >= 1 && !mon.value("disabled").toBool())
            anySecondaryActive = true;
    }

    if (anyMirrored)
        return QStringLiteral("duplicate");
    if (primaryActive && anySecondaryActive)
        return QStringLiteral("extend");
    if (primaryActive && !anySecondaryActive)
        return QStringLiteral("primary");
    if (!primaryActive && anySecondaryActive)
        return QStringLiteral("secondary");
    return QStringLiteral("extend");
}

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
        // fill / cover
        const QImage scaled = src.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const QPoint offset((targetSize.width() - scaled.width()) / 2, (targetSize.height() - scaled.height()) / 2);
        painter.drawImage(offset, scaled);
    }

    painter.end();
    return canvas;
}

QImage Backend::composeSquareAvatar(const QImage &src, int size) {
    if (src.isNull() || size <= 0)
        return {};
    const int side = std::min(src.width(), src.height());
    const QRect crop((src.width() - side) / 2, (src.height() - side) / 2, side, side);
    return src.copy(crop).scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

QVariantMap Backend::parseDesktopFile(const QString &filePath, const QString &source) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};

    bool inDesktopEntry = false;
    QString type;
    QString name;
    QString comment;
    QString exec;
    bool noDisplay = false;
    bool hidden = false;
    bool terminal = false;

    const QString content = QString::fromUtf8(file.readAll());
    for (const QString &rawLine : content.split('\n')) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        if (line.startsWith('[')) {
            inDesktopEntry = (line == "[Desktop Entry]");
            continue;
        }
        if (!inDesktopEntry)
            continue;
        const int eq = line.indexOf('=');
        if (eq <= 0)
            continue;
        const QString key = line.left(eq).trimmed();
        const QString val = line.mid(eq + 1).trimmed();
        if (key == "Type")
            type = val;
        else if (key == "Name")
            name = val;
        else if (key == "Comment")
            comment = val;
        else if (key == "Exec")
            exec = val;
        else if (key == "NoDisplay")
            noDisplay = (val.compare("true", Qt::CaseInsensitive) == 0);
        else if (key == "Hidden")
            hidden = (val.compare("true", Qt::CaseInsensitive) == 0);
        else if (key == "Terminal")
            terminal = (val.compare("true", Qt::CaseInsensitive) == 0);
    }

    if (type != "Application" || noDisplay || hidden || name.isEmpty())
        return {};

    QString kind = "app";
    if (exec.contains("omarchy-launch-webapp") || exec.contains("--app=http"))
        kind = "webapp";
    else if (exec.contains("omarchy-launch-tui") || terminal)
        kind = "tui";

    QVariantMap entry;
    entry["id"] = QFileInfo(filePath).completeBaseName();
    entry["name"] = name;
    entry["comment"] = comment;
    entry["exec"] = exec;
    entry["source"] = source;
    entry["kind"] = kind;
    entry["filePath"] = filePath;
    return entry;
}

QVariantList Backend::parsePluginsJson(const QString &jsonOutput) {
    QVariantList list;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonOutput.toUtf8());
    if (!doc.isArray())
        return list;

    for (const QJsonValue &val : doc.array()) {
        const QJsonObject obj = val.toObject();
        const QString id = obj.value("id").toString();
        if (id.isEmpty())
            continue;
        QStringList kinds;
        for (const QJsonValue &k : obj.value("kinds").toArray()) {
            const QString s = k.toString();
            if (!s.isEmpty())
                kinds << s;
        }
        QVariantMap item;
        item["id"] = id;
        item["name"] = obj.value("name").toString().isEmpty() ? id : obj.value("name").toString();
        item["kinds"] = kinds;
        item["kindsText"] = kinds.join(" • ");
        item["enabled"] = obj.value("enabled").toBool();
        item["active"] = obj.value("active").toBool();
        item["canDisable"] = obj.value("canDisable").toBool(true);
        item["firstParty"] = obj.value("firstParty").toBool(false);
        item["clonedFrom"] = obj.value("clonedFrom").toString();
        list << item;
    }

    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["firstParty"].toBool() != mb["firstParty"].toBool())
            return !ma["firstParty"].toBool();
        return ma["name"].toString().compare(mb["name"].toString(), Qt::CaseInsensitive) < 0;
    });
    return list;
}

QVariantList Backend::parseUsersFromPasswd(const QString &passwdContent, const QString &groupContent,
                                           const QString &currentUser, int avatarRev) {
    QSet<QString> adminUsers;
    for (const QString &line : groupContent.split('\n')) {
        const QStringList cols = line.split(':');
        if (cols.size() >= 4 && (cols[0] == "wheel" || cols[0] == "sudo")) {
            for (const QString &member : cols[3].split(',', Qt::SkipEmptyParts))
                adminUsers.insert(member.trimmed());
        }
    }

    QVariantList users;
    for (const QString &raw : passwdContent.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const QStringList cols = line.split(':');
        if (cols.size() < 7)
            continue;
        bool uidOk = false;
        const int uid = cols[2].toInt(&uidOk);
        if (!uidOk || uid < 1000 || uid >= 65534)
            continue;
        const QString username = cols[0];
        if (username == "nobody")
            continue;
        const QString fullName = cols[4].section(',', 0, 0).trimmed();
        const QString homeDir = cols[5];
        const QString shell = cols[6];
        const QString facePath = homeDir + "/.face";
        const bool hasFace = QFileInfo::exists(facePath) && QFileInfo(facePath).isReadable();

        QVariantMap u;
        u["username"] = username;
        u["fullName"] = fullName.isEmpty() ? username : fullName;
        u["uid"] = uid;
        u["homeDir"] = homeDir;
        u["shell"] = shell;
        u["isAdmin"] = adminUsers.contains(username);
        u["isCurrent"] = (username == currentUser);
        u["hasAvatar"] = hasFace;
        u["avatarPath"] = hasFace ? facePath : QString();
        u["avatarUrl"] = hasFace
                             ? QUrl(QStringLiteral("image://avatar/%1?v=%2").arg(username).arg(avatarRev))
                             : QUrl();
        users << u;
    }

    std::sort(users.begin(), users.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["isCurrent"].toBool() != mb["isCurrent"].toBool())
            return ma["isCurrent"].toBool();
        return ma["username"].toString().compare(mb["username"].toString(), Qt::CaseInsensitive) < 0;
    });
    return users;
}

QString Backend::extractThemeRepoUrl(const QString &input) {
    QString text = input.trimmed();
    if (text.isEmpty() || text.contains('\n') || text.contains('\r'))
        return {};

    // Accept pasted Omarchy install commands like `omarchy theme install <url>`
    // or `omarchy-theme-install <url>` by extracting the URL argument safely.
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

    // Allow concise GitHub `owner/repo` shorthand.
    static const QRegularExpression githubShorthand("^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$");
    if (githubShorthand.match(text).hasMatch())
        return QStringLiteral("https://github.com/") + text;

    return {};
}

// --- Local files ---

void Backend::readLocalToggles() {
    const QDir dir(m_paths.togglesDir);
    const bool screensaver = !dir.exists("screensaver-off");
    const bool barVis = !dir.exists("bar-off");
    const bool crashCap = !dir.exists("crash-capture-off");
    const bool susp = !dir.exists("suspend-off");
    const bool fullDesk = dir.exists("fullscreen-desktop");
    const bool touchpad = !QFileInfo::exists(m_paths.togglesDir + "/hypr/touchpad-disabled-name");
    const bool touchscreen = !QFileInfo::exists(m_paths.togglesDir + "/hypr/touchscreen-disabled-name");

    if (screensaver != m_screensaverEnabled || crashCap != m_crashCaptureEnabled) {
        m_screensaverEnabled = screensaver;
        m_crashCaptureEnabled = crashCap;
        emit notificationsChanged();
    }
    if (barVis != m_barVisible || fullDesk != m_fullscreenDesktop) {
        m_barVisible = barVis;
        m_fullscreenDesktop = fullDesk;
        emit shellChanged();
    }
    if (susp != m_suspendEnabled) {
        m_suspendEnabled = susp;
        emit powerChanged();
    }
    if (touchpad != m_touchpadEnabled || touchscreen != m_touchscreenEnabled) {
        m_touchpadEnabled = touchpad;
        m_touchscreenEnabled = touchscreen;
        emit inputChanged();
    }
}

void Backend::readBatteryInfo() {
    const QDir dir(m_paths.powerSupplyDir);
    bool foundBattery = false;
    int percent = 0;
    QString status;
    bool acOnline = false;

    for (const QFileInfo &entry : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString type = readTrimmedFile(entry.filePath() + "/type");
        if (type == "Battery" && !foundBattery) {
            foundBattery = true;
            percent = readTrimmedFile(entry.filePath() + "/capacity").toInt();
            status = readTrimmedFile(entry.filePath() + "/status");
        } else if (type == "Mains") {
            if (readTrimmedFile(entry.filePath() + "/online") == "1")
                acOnline = true;
        }
    }

    if (foundBattery != m_hasBattery || percent != m_batteryPercent
        || status != m_batteryStatus || acOnline != m_onAcPower) {
        m_hasBattery = foundBattery;
        m_batteryPercent = percent;
        m_batteryStatus = status;
        m_onAcPower = acOnline;
        emit powerChanged();
    }
}

void Backend::readIdleTimers() {
    int screensaverSec = 300;
    int lockSec = 600;
    QFile file(m_paths.shellJson);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        const QJsonObject idle = root.value("idle").toObject();
        if (idle.contains("screensaver"))
            screensaverSec = idle.value("screensaver").toInt(300);
        if (idle.contains("lock"))
            lockSec = idle.value("lock").toInt(600);
    }
    if (screensaverSec != m_idleScreensaverSeconds || lockSec != m_idleLockSeconds) {
        m_idleScreensaverSeconds = screensaverSec;
        m_idleLockSeconds = lockSec;
        emit powerChanged();
    }
}

void Backend::readProcStats() {
    // Memory from /proc/meminfo (readAll is required because procfs files report size 0).
    qint64 memTotalKb = 0;
    qint64 memAvailKb = 0;
    if (QFile file(m_paths.procMeminfo); file.open(QIODevice::ReadOnly)) {
        const QString content = QString::fromUtf8(file.readAll());
        for (const QString &line : content.split('\n')) {
            if (line.startsWith("MemTotal:"))
                memTotalKb = line.split(QRegularExpression("\\s+")).value(1).toLongLong();
            else if (line.startsWith("MemAvailable:"))
                memAvailKb = line.split(QRegularExpression("\\s+")).value(1).toLongLong();
        }
    }
    constexpr double kbPerGb = 1024.0 * 1024.0;
    m_memoryTotalGb = memTotalKb / kbPerGb;
    m_memoryUsedGb = std::max<qint64>(0, memTotalKb - memAvailKb) / kbPerGb;

    // Uptime from /proc/uptime
    const QString uptimeRaw = readTrimmedFile(m_paths.procUptime);
    m_uptimeSeconds = static_cast<qint64>(uptimeRaw.section(' ', 0, 0).toDouble());

    // CPU model & core count from /proc/cpuinfo
    if (QFile file(m_paths.procCpuinfo); file.open(QIODevice::ReadOnly)) {
        int cores = 0;
        QString model;
        const QString content = QString::fromUtf8(file.readAll());
        for (const QString &line : content.split('\n')) {
            if (line.startsWith("processor"))
                ++cores;
            else if (model.isEmpty() && line.startsWith("model name"))
                model = line.section(':', 1).trimmed();
        }
        if (cores > 0)
            m_cpuCores = cores;
        if (!model.isEmpty())
            m_cpuModel = model;
    }

    // Root filesystem usage
    const QStorageInfo root = QStorageInfo::root();
    if (root.isValid() && root.bytesTotal() > 0) {
        constexpr double bytesPerGb = 1000.0 * 1000.0 * 1000.0;
        m_diskTotalGb = root.bytesTotal() / bytesPerGb;
        m_diskUsedGb = (root.bytesTotal() - root.bytesAvailable()) / bytesPerGb;
    }
    emit aboutChanged();
}

// --- Section Refreshes ---

void Backend::refreshNetwork(bool rescanWifi) {
    m_wifiAvailable = m_runner && m_runner->hasExecutable("nmcli");
    if (!m_wifiAvailable) {
        emit networkChanged();
        return;
    }

    runQuery("nmcli", {"radio", "wifi"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_wifiEnabled = res.stdoutText.trimmed() == "enabled";
            emit networkChanged();
        }
    });

    runQuery("nmcli", {"-t", "-f", "DEVICE,TYPE,STATE,CONNECTION", "dev", "status"},
             [this](const SystemRunner::Result &res) {
                 if (res.ok()) {
                     m_networkDevices = parseNetworkDevices(res.stdoutText);
                     QStringList active;
                     for (const QVariant &v : m_networkDevices) {
                         const QVariantMap m = v.toMap();
                         if (m["state"].toString() == "connected" && !m["connection"].toString().isEmpty())
                             active << m["connection"].toString();
                     }
                     m_activeNetworkSummary = active.join(" • ");
                     emit networkChanged();
                 }
             });

    if (rescanWifi) {
        m_scanningWifi = true;
        emit networkChanged();
    }
    runQuery("nmcli",
             {"-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "dev", "wifi", "list", "--rescan",
              rescanWifi ? "yes" : "no"},
             [this](const SystemRunner::Result &res) {
                 m_scanningWifi = false;
                 if (res.ok())
                     m_wifiNetworks = parseWifiList(res.stdoutText);
                 emit networkChanged();
             },
             rescanWifi ? 25000 : 10000);
}

void Backend::refreshBluetooth() {
    m_bluetoothAvailable = m_runner && m_runner->hasExecutable("bluetoothctl");
    if (!m_bluetoothAvailable) {
        emit bluetoothChanged();
        return;
    }

    runQuery("bluetoothctl", {"show"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        for (const QString &line : res.stdoutText.split('\n')) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith("Name:"))
                m_bluetoothControllerName = trimmed.section(':', 1).trimmed();
            else if (trimmed.startsWith("Powered:"))
                m_bluetoothPowered = trimmed.section(':', 1).trimmed() == "yes";
            else if (trimmed.startsWith("Discoverable:"))
                m_bluetoothDiscoverable = trimmed.section(':', 1).trimmed() == "yes";
        }
        emit bluetoothChanged();
    });

    runQuery("bluetoothctl", {"devices", "Paired"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        m_pairedBt.clear();
        for (const QString &line : res.stdoutText.split('\n')) {
            if (!line.startsWith("Device "))
                continue;
            const QString rest = line.mid(7).trimmed();
            const QString addr = rest.section(' ', 0, 0);
            const QString name = rest.section(' ', 1).trimmed();
            if (!addr.isEmpty())
                m_pairedBt.insert(addr, name.isEmpty() ? addr : name);
        }
        rebuildBluetoothDevices();
    });

    runQuery("bluetoothctl", {"devices", "Connected"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        m_connectedBt.clear();
        for (const QString &line : res.stdoutText.split('\n')) {
            if (!line.startsWith("Device "))
                continue;
            const QString addr = line.mid(7).trimmed().section(' ', 0, 0);
            if (!addr.isEmpty())
                m_connectedBt.insert(addr);
        }
        rebuildBluetoothDevices();
    });
}

void Backend::rebuildBluetoothDevices() {
    QVariantList list;
    for (auto it = m_pairedBt.constBegin(); it != m_pairedBt.constEnd(); ++it) {
        QVariantMap dev;
        dev["address"] = it.key();
        dev["name"] = it.value().toString();
        dev["connected"] = m_connectedBt.contains(it.key());
        dev["paired"] = true;
        list << dev;
    }
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        if (ma["connected"].toBool() != mb["connected"].toBool())
            return ma["connected"].toBool();
        return ma["name"].toString().compare(mb["name"].toString(), Qt::CaseInsensitive) < 0;
    });
    m_bluetoothDevices = list;
    emit bluetoothChanged();
}

void Backend::refreshSound() {
    m_audioAvailable = m_runner && (m_runner->hasExecutable("wpctl") || m_runner->hasExecutable("pactl"));
    if (!m_audioAvailable) {
        emit soundChanged();
        return;
    }

    runQuery("wpctl", {"get-volume", "@DEFAULT_AUDIO_SINK@"}, [this](const SystemRunner::Result &res) {
        if (res.ok() && parseWpctlVolume(res.stdoutText, &m_outputVolume, &m_outputMuted))
            emit soundChanged();
    });

    runQuery("wpctl", {"get-volume", "@DEFAULT_AUDIO_SOURCE@"}, [this](const SystemRunner::Result &res) {
        if (res.ok() && parseWpctlVolume(res.stdoutText, &m_inputVolume, &m_inputMuted))
            emit soundChanged();
    });

    runQuery("pactl", {"get-default-sink"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultSink = res.stdoutText.trimmed();
            if (!m_rawSinksJson.isEmpty())
                m_audioOutputs = parseAudioDevices(m_rawSinksJson, m_defaultSink, false);
            emit soundChanged();
        }
    });

    runQuery("pactl", {"get-default-source"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultSource = res.stdoutText.trimmed();
            if (!m_rawSourcesJson.isEmpty())
                m_audioInputs = parseAudioDevices(m_rawSourcesJson, m_defaultSource, true);
            emit soundChanged();
        }
    });

    runQuery("pactl", {"-f", "json", "list", "sinks"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_rawSinksJson = res.stdoutText;
            m_audioOutputs = parseAudioDevices(m_rawSinksJson, m_defaultSink, false);
            emit soundChanged();
        }
    });

    runQuery("pactl", {"-f", "json", "list", "sources"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_rawSourcesJson = res.stdoutText;
            m_audioInputs = parseAudioDevices(m_rawSourcesJson, m_defaultSource, true);
            emit soundChanged();
        }
    });
}

void Backend::refreshDisplay() {
    runQuery("hyprctl", {"monitors", "all", "-j"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_monitors = parseMonitors(res.stdoutText);
            m_displayMode = inferDisplayMode(m_monitors);
            emit displayChanged();
        }
    });

    runQuery("brightnessctl", {"-m", "info"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            // Format: intel_backlight,backlight,96000,100%,96000
            const QStringList parts = firstNonEmptyLine(res.stdoutText).split(',');
            if (parts.size() >= 4) {
                QString pct = parts[3];
                pct.remove('%');
                bool ok = false;
                const int val = pct.toInt(&ok);
                if (ok) {
                    m_brightnessAvailable = true;
                    m_brightness = std::clamp(val, 1, 100);
                    emit displayChanged();
                    return;
                }
            }
        }
        m_brightnessAvailable = false;
        emit displayChanged();
    });

    runQuery("omarchy", {"display", "text", "size"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        static const QRegularExpression re("text size:\\s*(\\d+)");
        const auto match = re.match(res.stdoutText);
        if (match.hasMatch()) {
            m_textSize = std::clamp(match.captured(1).toInt(), 9, 20);
            emit displayChanged();
        }
    });

    runQuery("omarchy", {"toggle", "nightlight", "--status"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        const QJsonObject obj = QJsonDocument::fromJson(res.stdoutText.toUtf8()).object();
        m_nightLightEnabled = obj.value("enabled").toBool();
        emit displayChanged();
    });
}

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

    // Collect available wallpapers for the active theme (user overrides + theme stock).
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

void Backend::refreshShell() {
    readLocalToggles();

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

void Backend::refreshNotifications() {
    readLocalToggles();
    runQuery("omarchy-shell", {"notifications", "isDnd"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_doNotDisturb = firstNonEmptyLine(res.stdoutText) == "on";
            emit notificationsChanged();
        }
    });
}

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

void Backend::refreshInput() {
    readLocalToggles();
    runQuery("omarchy", {"device", "keyboard", "toprow"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_keyboardTopRow = val;
                emit inputChanged();
            }
        }
    });

    auto queryOption = [this](const QString &opt, std::function<void(const QJsonObject &)> handler) {
        runQuery("hyprctl", {"-j", "getoption", opt}, [handler = std::move(handler)](const SystemRunner::Result &res) {
            if (!res.ok())
                return;
            const QJsonObject obj = QJsonDocument::fromJson(res.stdoutText.toUtf8()).object();
            if (!obj.isEmpty())
                handler(obj);
        });
    };

    queryOption("input:sensitivity", [this](const QJsonObject &obj) {
        if (obj.contains("float")) {
            m_pointerSensitivity = std::clamp(obj.value("float").toDouble(0.0), -1.0, 1.0);
            emit inputChanged();
        }
    });
    queryOption("input:accel_profile", [this](const QJsonObject &obj) {
        const QString s = obj.value("str").toString().trimmed();
        m_accelProfile = (s == "flat") ? QStringLiteral("flat") : QStringLiteral("adaptive");
        emit inputChanged();
    });
    queryOption("input:scroll_factor", [this](const QJsonObject &obj) {
        if (obj.contains("float")) {
            m_mouseScrollFactor = std::clamp(obj.value("float").toDouble(1.0), 0.2, 3.0);
            emit inputChanged();
        }
    });
    queryOption("input:natural_scroll", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_mouseNaturalScroll = obj.value("bool").toBool();
            emit inputChanged();
        }
    });
    queryOption("input:left_handed", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_mouseLeftHanded = obj.value("bool").toBool();
            emit inputChanged();
        }
    });
    queryOption("input:touchpad:scroll_factor", [this](const QJsonObject &obj) {
        if (obj.contains("float")) {
            m_touchpadScrollFactor = std::clamp(obj.value("float").toDouble(0.4), 0.1, 2.0);
            emit inputChanged();
        }
    });
    queryOption("input:touchpad:natural_scroll", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_touchpadNaturalScroll = obj.value("bool").toBool();
            emit inputChanged();
        }
    });
    queryOption("input:touchpad:tap-to-click", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_touchpadTapToClick = obj.value("bool").toBool(true);
            emit inputChanged();
        }
    });
    queryOption("input:touchpad:disable_while_typing", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_touchpadDisableWhileTyping = obj.value("bool").toBool(true);
            emit inputChanged();
        }
    });
}

void Backend::saveInputLuaOverride() {
    if (m_paths.togglesDir.isEmpty())
        return;
    const QString luaPath = m_paths.togglesDir + "/hypr/settings-input.lua";
    QDir().mkpath(QFileInfo(luaPath).absolutePath());

    const QString profile = (m_accelProfile == "flat") ? QStringLiteral("flat") : QStringLiteral("adaptive");
    const QString lua = QStringLiteral(
        "-- Managed by Omarchy Settings (mouse & touchpad preferences).\n"
        "hl.config({\n"
        "  input = {\n"
        "    sensitivity = %1,\n"
        "    accel_profile = \"%2\",\n"
        "    scroll_factor = %3,\n"
        "    natural_scroll = %4,\n"
        "    left_handed = %5,\n"
        "    touchpad = {\n"
        "      scroll_factor = %6,\n"
        "      natural_scroll = %7,\n"
        "      [\"tap-to-click\"] = %8,\n"
        "      disable_while_typing = %9,\n"
        "    },\n"
        "  },\n"
        "})\n")
                            .arg(QString::number(m_pointerSensitivity, 'f', 2), profile,
                                 QString::number(m_mouseScrollFactor, 'f', 2),
                                 m_mouseNaturalScroll ? "true" : "false", m_mouseLeftHanded ? "true" : "false",
                                 QString::number(m_touchpadScrollFactor, 'f', 2),
                                 m_touchpadNaturalScroll ? "true" : "false",
                                 m_touchpadTapToClick ? "true" : "false",
                                 m_touchpadDisableWhileTyping ? "true" : "false");

    QSaveFile out(luaPath);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        setStatus("actionFailed", out.errorString(), true);
        return;
    }
    out.write(lua.toUtf8());
    if (!out.commit())
        setStatus("actionFailed", out.errorString(), true);
}

void Backend::applyHyprInputOption(const QString &option, const QString &value) {
    saveInputLuaOverride();
    runAction("hyprctl", {"keyword", option, value}, "", "");
}

void Backend::refreshLanguage() {
    runQuery("omarchy", {"language"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_currentLanguage = val;
                emit languageChanged();
            }
        }
    });

    runQuery("omarchy", {"language", "list"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        QVariantList list;
        for (const QString &line : res.stdoutText.split('\n')) {
            const QStringList cols = line.split('\t');
            if (cols.size() >= 3) {
                QVariantMap entry;
                entry["nativeName"] = cols[0].trimmed();
                entry["code"] = cols[1].trimmed();
                entry["englishName"] = cols[2].trimmed();
                list << entry;
            }
        }
        if (!list.isEmpty()) {
            m_availableLanguages = list;
            emit languageChanged();
        }
    });

    runQuery("omarchy", {"region", "formats"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (!val.isEmpty()) {
                m_regionFormat = val;
                emit languageChanged();
            }
        }
    });

    runQuery("timedatectl", {"show", "-p", "Timezone", "-p", "NTP"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        for (const QString &line : res.stdoutText.split('\n')) {
            if (line.startsWith("Timezone="))
                m_timezone = line.section('=', 1).trimmed();
            else if (line.startsWith("NTP="))
                m_ntpEnabled = line.section('=', 1).trimmed() == "yes";
        }
        emit languageChanged();
    });
}

void Backend::refreshDefaults() {
    runQuery("omarchy", {"default", "browser"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultBrowser = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "terminal"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultTerminal = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "editor"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultEditor = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "dictation"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultDictation = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
    runQuery("omarchy", {"default", "agent"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_defaultAgent = firstNonEmptyLine(res.stdoutText);
            emit defaultsChanged();
        }
    });
}

void Backend::refreshApps() {
    QHash<QString, QVariantMap> byId;
    const QList<QPair<QString, QString>> dirs = {
        {m_paths.systemAppsDir, QStringLiteral("system")},
        {m_paths.userAppsDir, QStringLiteral("user")},
    };
    for (const auto &pair : dirs) {
        const QDir dir(pair.first);
        if (!dir.exists())
            continue;
        for (const QFileInfo &fi : dir.entryInfoList({"*.desktop"}, QDir::Files | QDir::Readable)) {
            const QVariantMap entry = parseDesktopFile(fi.absoluteFilePath(), pair.second);
            if (!entry.isEmpty())
                byId.insert(entry.value("id").toString(), entry);
        }
    }

    QVariantList list;
    list.reserve(byId.size());
    for (auto it = byId.constBegin(); it != byId.constEnd(); ++it)
        list << it.value();

    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("name").toString().compare(b.toMap().value("name").toString(), Qt::CaseInsensitive) < 0;
    });

    m_installedApps = list;
    emit appsChanged();
}

void Backend::refreshPlugins() {
    runQuery("omarchy", {"plugin", "list", "--json"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_shellPlugins = parsePluginsJson(res.stdoutText);
            emit pluginsChanged();
        }
    });
}

void Backend::refreshUsers() {
    QString passwdContent;
    if (QFile f(m_paths.etcPasswd); f.open(QIODevice::ReadOnly))
        passwdContent = QString::fromUtf8(f.readAll());
    QString groupContent;
    if (QFile f(m_paths.etcGroup); f.open(QIODevice::ReadOnly))
        groupContent = QString::fromUtf8(f.readAll());

    QVariantList users = parseUsersFromPasswd(passwdContent, groupContent, m_userName, m_avatarRevision);

    // Ensure the configured userFaceFile override (used in tests and current user)
    // is reflected cleanly on the current user entry.
    const bool faceExists = !m_paths.userFaceFile.isEmpty() && QFileInfo::exists(m_paths.userFaceFile);
    m_hasUserAvatar = faceExists;
    m_userAvatarUrl = faceExists
                          ? QUrl(QStringLiteral("image://avatar/%1?v=%2").arg(m_userName).arg(m_avatarRevision))
                          : QUrl();
    m_userFullName = m_userName;
    m_userHomeDir = QDir::homePath();
    m_userShell = QStringLiteral("/usr/bin/bash");
    m_userIsAdmin = false;

    for (int i = 0; i < users.size(); ++i) {
        QVariantMap u = users[i].toMap();
        const QString uname = u.value("username").toString();
        if (u.value("isCurrent").toBool()) {
            m_userFullName = u.value("fullName").toString();
            m_userHomeDir = u.value("homeDir").toString();
            m_userShell = u.value("shell").toString();
            m_userIsAdmin = u.value("isAdmin").toBool();
            u["hasAvatar"] = faceExists;
            u["avatarPath"] = faceExists ? m_paths.userFaceFile : QString();
            u["avatarUrl"] = m_userAvatarUrl;
            users[i] = u;
        }
        if (m_avatarProvider)
            m_avatarProvider->setAvatarPath(uname, u.value("avatarPath").toString());
    }
    if (m_avatarProvider && !m_userName.isEmpty())
        m_avatarProvider->setAvatarPath(m_userName, faceExists ? m_paths.userFaceFile : QString());

    m_userAccounts = users;
    emit usersChanged();
}

void Backend::refreshAbout() {
    readProcStats();

    runQuery("omarchy", {"version"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_omarchyVersion = firstNonEmptyLine(res.stdoutText);
            emit aboutChanged();
        }
    });

    runQuery("omarchy", {"channel", "current"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_updateChannel = firstNonEmptyLine(res.stdoutText);
            emit aboutChanged();
        }
    });

    runQuery("hostnamectl", {"--json=short"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        const QJsonObject obj = QJsonDocument::fromJson(res.stdoutText.toUtf8()).object();
        if (!obj.value("Hostname").toString().isEmpty())
            m_hostName = obj.value("Hostname").toString();
        if (!obj.value("OperatingSystemPrettyName").toString().isEmpty())
            m_osName = obj.value("OperatingSystemPrettyName").toString();
        if (!obj.value("KernelRelease").toString().isEmpty())
            m_kernelVersion = obj.value("KernelRelease").toString();
        m_hardwareVendor = obj.value("HardwareVendor").toString();
        m_hardwareModel = obj.value("HardwareModel").toString();
        emit aboutChanged();
    });

    runQuery("lspci", {}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        QStringList gpus;
        for (const QString &line : res.stdoutText.split('\n')) {
            if (line.contains("VGA compatible controller:") || line.contains("3D controller:")) {
                const int idx = line.indexOf("controller:");
                QString desc = idx >= 0 ? line.mid(idx + 11).trimmed() : line.trimmed();
                desc.remove(QRegularExpression("\\s*\\(rev [^)]+\\)$"));
                if (!desc.isEmpty())
                    gpus << desc;
            }
        }
        if (!gpus.isEmpty()) {
            m_gpuModel = gpus.join(" + ");
            emit aboutChanged();
        }
    });
}

// --- Actions ---

void Backend::setWifiEnabled(bool enabled) {
    m_wifiEnabled = enabled;
    emit networkChanged();
    runAction("nmcli", {"radio", "wifi", enabled ? "on" : "off"},
              enabled ? "wifiOn" : "wifiOff", "network");
}

void Backend::scanWifi() {
    refreshNetwork(true);
}

void Backend::connectWifi(const QString &ssid, const QString &password) {
    if (ssid.trimmed().isEmpty())
        return;
    QStringList args{"dev", "wifi", "connect", ssid};
    if (!password.isEmpty())
        args << "password" << password;
    runAction("nmcli", args, "wifiConnected", "network", 25000);
}

void Backend::disconnectDevice(const QString &device) {
    if (device.trimmed().isEmpty())
        return;
    runAction("nmcli", {"dev", "disconnect", device}, "networkDisconnected", "network");
}

void Backend::setDnsMode(const QString &mode) {
    m_dnsMode = mode;
    emit networkChanged();
    runAction("omarchy", {"dns", mode}, "saved", "network");
}

void Backend::setWifiBand(const QString &band) {
    m_wifiBand = band;
    emit networkChanged();
    runAction("omarchy", {"network", "band", band}, "saved", "network");
}

void Backend::restartService(const QString &service) {
    runAction("omarchy", {"restart", service}, "restarted", "");
}

void Backend::setBluetoothPowered(bool enabled) {
    m_bluetoothPowered = enabled;
    emit bluetoothChanged();
    runAction("omarchy", {"bluetooth", "power", enabled ? "on" : "off"},
              enabled ? "bluetoothOn" : "bluetoothOff", "bluetooth");
}

void Backend::setBluetoothDiscoverable(bool enabled) {
    m_bluetoothDiscoverable = enabled;
    emit bluetoothChanged();
    runAction("bluetoothctl", {"discoverable", enabled ? "on" : "off"}, "saved", "bluetooth");
}

void Backend::connectBluetoothDevice(const QString &address) {
    runAction("bluetoothctl", {"connect", address}, "bluetoothConnected", "bluetooth", 20000);
}

void Backend::disconnectBluetoothDevice(const QString &address) {
    runAction("bluetoothctl", {"disconnect", address}, "bluetoothDisconnected", "bluetooth");
}

void Backend::setOutputVolume(int percent) {
    const int clamped = std::clamp(percent, 0, 100);
    m_outputVolume = clamped;
    emit soundChanged();
    runAction("wpctl", {"set-volume", "@DEFAULT_AUDIO_SINK@", QString::number(clamped) + "%"}, "", "sound");
}

void Backend::setOutputMuted(bool muted) {
    m_outputMuted = muted;
    emit soundChanged();
    runAction("wpctl", {"set-mute", "@DEFAULT_AUDIO_SINK@", muted ? "1" : "0"}, "", "sound");
}

void Backend::setInputVolume(int percent) {
    const int clamped = std::clamp(percent, 0, 100);
    m_inputVolume = clamped;
    emit soundChanged();
    runAction("wpctl", {"set-volume", "@DEFAULT_AUDIO_SOURCE@", QString::number(clamped) + "%"}, "", "sound");
}

void Backend::setInputMuted(bool muted) {
    m_inputMuted = muted;
    emit soundChanged();
    runAction("wpctl", {"set-mute", "@DEFAULT_AUDIO_SOURCE@", muted ? "1" : "0"}, "", "sound");
}

void Backend::setDefaultOutput(const QString &name) {
    m_defaultSink = name;
    m_audioOutputs = parseAudioDevices(m_rawSinksJson, m_defaultSink, false);
    emit soundChanged();
    runAction("pactl", {"set-default-sink", name}, "saved", "sound");
}

void Backend::setDefaultInput(const QString &name) {
    m_defaultSource = name;
    m_audioInputs = parseAudioDevices(m_rawSourcesJson, m_defaultSource, true);
    emit soundChanged();
    runAction("pactl", {"set-default-source", name}, "saved", "sound");
}

void Backend::switchAudioOutput() {
    runAction("omarchy", {"audio", "output", "switch"}, "saved", "sound");
}

void Backend::setBrightness(int percent) {
    const int clamped = std::clamp(percent, 5, 100);
    m_brightness = clamped;
    emit displayChanged();
    runAction("brightnessctl", {"set", QString::number(clamped) + "%"}, "", "display");
}

void Backend::setTextSize(int size) {
    const int clamped = std::clamp(size, 9, 20);
    m_textSize = clamped;
    emit displayChanged();
    runAction("omarchy", {"display", "text", "size", QString::number(clamped)}, "saved", "display");
}

void Backend::resetTextSize() {
    m_textSize = 12;
    emit displayChanged();
    runAction("omarchy", {"display", "text", "size", "reset"}, "saved", "display");
}

void Backend::setNightLightEnabled(bool enabled) {
    if (enabled == m_nightLightEnabled)
        return;
    m_nightLightEnabled = enabled;
    emit displayChanged();
    runAction("omarchy", {"toggle", "nightlight"}, "saved", "display");
}

void Backend::setMonitorScale(const QString &monitor, double scale) {
    runAction("omarchy",
              {"hyprland", "monitor", "scaling", "--monitor", monitor, QString::number(scale, 'f', 2)},
              "saved", "display");
}

void Backend::setMonitorRotation(const QString &monitor, int degrees) {
    runAction("omarchy",
              {"hyprland", "monitor", "rotate", "--monitor", monitor, QString::number(degrees)},
              "saved", "display");
}

void Backend::setDisplayMode(const QString &mode) {
    if (m_monitors.size() < 2)
        return;
    if (mode != "primary" && mode != "duplicate" && mode != "extend" && mode != "secondary")
        return;

    const QVariantMap primary = m_monitors[0].toMap();
    const QString primaryName = primary.value("name").toString();
    const bool primaryInternal = primary.value("isInternal").toBool();
    QStringList secondaries;
    QStringList disabledSecondaries;
    for (int i = 1; i < m_monitors.size(); ++i) {
        const QVariantMap sec = m_monitors[i].toMap();
        const QString name = sec.value("name").toString();
        secondaries << name;
        if (sec.value("disabled").toBool())
            disabledSecondaries << name;
    }

    m_displayMode = mode;
    emit displayChanged();

    QList<CommandStep> steps;
    if (mode == "extend") {
        if (primaryInternal) {
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "off"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "on"}, true};
            for (const QString &sec : disabledSecondaries)
                steps << CommandStep{"hyprctl", {"keyword", "monitor", sec + ",preferred,auto,1"}, false};
        } else {
            steps << CommandStep{"hyprctl", {"keyword", "monitor", primaryName + ",preferred,auto,1"}, false};
            for (const QString &sec : secondaries)
                steps << CommandStep{"hyprctl", {"keyword", "monitor", sec + ",preferred,auto,1"}, false};
        }
    } else if (mode == "duplicate") {
        if (primaryInternal) {
            // Ensure disabled secondary displays are active first so Omarchy's
            // mirror script discovers them via `hyprctl monitors -j`.
            for (const QString &sec : disabledSecondaries)
                steps << CommandStep{"hyprctl", {"keyword", "monitor", sec + ",preferred,auto,1"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "on"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "on"}, false};
        } else {
            steps << CommandStep{"hyprctl", {"keyword", "monitor", primaryName + ",preferred,auto,1"}, false};
            for (const QString &sec : secondaries)
                steps << CommandStep{"hyprctl", {"keyword", "monitor", sec + ",preferred,auto,1,mirror," + primaryName}, false};
        }
    } else if (mode == "primary") {
        if (primaryInternal) {
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "off"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "on"}, true};
        } else {
            steps << CommandStep{"hyprctl", {"keyword", "monitor", primaryName + ",preferred,auto,1"}, false};
        }
        for (const QString &sec : secondaries)
            steps << CommandStep{"hyprctl", {"keyword", "monitor", sec + ",disable"}, false};
    } else if (mode == "secondary") {
        // Re-enable disabled secondary displays before turning off the primary
        // so we never leave the user without an active screen.
        for (const QString &sec : disabledSecondaries)
            steps << CommandStep{"hyprctl", {"keyword", "monitor", sec + ",preferred,auto,1"}, false};
        if (primaryInternal) {
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "off"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "off"}, false};
        } else {
            steps << CommandStep{"hyprctl", {"keyword", "monitor", primaryName + ",disable"}, false};
        }
    }

    runSequence(steps, "saved", "display");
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

    // Fill mode (and video backgrounds) hand the original file straight to Omarchy.
    if (scalingMode == "fill" || m_currentWallpaperIsVideo || m_paths.scaledWallpaperOutput.isEmpty()) {
        runAction("omarchy", {"theme", "bg", "set", resolved}, "wallpaperChanged", "");
        return;
    }

    // For Fit / Stretch / Center / Tile, compose onto the primary display size
    // off the GUI thread so Omarchy's cover renderer displays the exact scaling
    // without touching the user's original image.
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
    runAction("omarchy", {"hyprland", "corners", mode}, "saved", "appearance");
}

void Backend::setWindowTransparency(const QString &mode) {
    m_windowTransparency = mode;
    emit appearanceChanged();
    runAction("omarchy", {"hyprland", "window", "transparency", mode}, "saved", "appearance");
}

void Backend::setAnimationsEnabled(bool enabled) {
    m_animationsEnabled = enabled;
    emit appearanceChanged();
    runAction("omarchy", {"toggle", "animations", enabled ? "on" : "off"}, "saved", "appearance");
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

void Backend::setBarVisible(bool visible) {
    m_barVisible = visible;
    emit shellChanged();
    // `omarchy toggle bar on` hides the bar; `off` shows it.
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
    // Save atomically without truncating the existing config on failure.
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

void Backend::setTouchpadEnabled(bool enabled) {
    m_touchpadEnabled = enabled;
    emit inputChanged();
    runAction("omarchy", {"device", "touchpad", enabled ? "on" : "off"}, "saved", "input");
}

void Backend::setTouchscreenEnabled(bool enabled) {
    m_touchscreenEnabled = enabled;
    emit inputChanged();
    runAction("omarchy", {"device", "touchscreen", enabled ? "on" : "off"}, "saved", "input");
}

void Backend::setKeyboardTopRow(const QString &mode) {
    m_keyboardTopRow = mode;
    emit inputChanged();
    runAction("omarchy", {"device", "keyboard", "toprow", mode}, "saved", "input");
}

void Backend::setPointerSensitivity(double sensitivity) {
    m_pointerSensitivity = std::clamp(std::round(sensitivity * 20.0) / 20.0, -1.0, 1.0);
    emit inputChanged();
    applyHyprInputOption("input:sensitivity", QString::number(m_pointerSensitivity, 'f', 2));
}

void Backend::setAccelProfile(const QString &profile) {
    const QString clean = (profile == "flat") ? QStringLiteral("flat") : QStringLiteral("adaptive");
    m_accelProfile = clean;
    emit inputChanged();
    applyHyprInputOption("input:accel_profile", clean);
}

void Backend::setMouseScrollFactor(double factor) {
    m_mouseScrollFactor = std::clamp(std::round(factor * 10.0) / 10.0, 0.2, 3.0);
    emit inputChanged();
    applyHyprInputOption("input:scroll_factor", QString::number(m_mouseScrollFactor, 'f', 2));
}

void Backend::setMouseNaturalScroll(bool enabled) {
    m_mouseNaturalScroll = enabled;
    emit inputChanged();
    applyHyprInputOption("input:natural_scroll", enabled ? "true" : "false");
}

void Backend::setMouseLeftHanded(bool enabled) {
    m_mouseLeftHanded = enabled;
    emit inputChanged();
    applyHyprInputOption("input:left_handed", enabled ? "true" : "false");
}

void Backend::setTouchpadScrollFactor(double factor) {
    m_touchpadScrollFactor = std::clamp(std::round(factor * 10.0) / 10.0, 0.1, 2.0);
    emit inputChanged();
    applyHyprInputOption("input:touchpad:scroll_factor", QString::number(m_touchpadScrollFactor, 'f', 2));
}

void Backend::setTouchpadNaturalScroll(bool enabled) {
    m_touchpadNaturalScroll = enabled;
    emit inputChanged();
    applyHyprInputOption("input:touchpad:natural_scroll", enabled ? "true" : "false");
}

void Backend::setTouchpadTapToClick(bool enabled) {
    m_touchpadTapToClick = enabled;
    emit inputChanged();
    applyHyprInputOption("input:touchpad:tap-to-click", enabled ? "true" : "false");
}

void Backend::setTouchpadDisableWhileTyping(bool enabled) {
    m_touchpadDisableWhileTyping = enabled;
    emit inputChanged();
    applyHyprInputOption("input:touchpad:disable_while_typing", enabled ? "true" : "false");
}

void Backend::resetPointerSettings() {
    m_pointerSensitivity = 0.0;
    m_accelProfile = "adaptive";
    m_mouseScrollFactor = 1.0;
    m_mouseNaturalScroll = false;
    m_mouseLeftHanded = false;
    m_touchpadScrollFactor = 0.4;
    m_touchpadNaturalScroll = false;
    m_touchpadTapToClick = true;
    m_touchpadDisableWhileTyping = true;
    emit inputChanged();

    if (!m_paths.togglesDir.isEmpty())
        QFile::remove(m_paths.togglesDir + "/hypr/settings-input.lua");

    QList<CommandStep> steps = {
        {"hyprctl", {"keyword", "input:sensitivity", "0.00"}, false},
        {"hyprctl", {"keyword", "input:accel_profile", "adaptive"}, false},
        {"hyprctl", {"keyword", "input:scroll_factor", "1.00"}, false},
        {"hyprctl", {"keyword", "input:natural_scroll", "false"}, false},
        {"hyprctl", {"keyword", "input:left_handed", "false"}, false},
        {"hyprctl", {"keyword", "input:touchpad:scroll_factor", "0.40"}, false},
        {"hyprctl", {"keyword", "input:touchpad:natural_scroll", "false"}, false},
        {"hyprctl", {"keyword", "input:touchpad:tap-to-click", "true"}, false},
        {"hyprctl", {"keyword", "input:touchpad:disable_while_typing", "true"}, false},
    };
    runSequence(steps, "saved", "input");
}

void Backend::setLanguage(const QString &code) {
    if (code.isEmpty())
        return;
    m_currentLanguage = code;
    emit languageChanged();
    runAction("omarchy", {"language", code}, "saved", "language");
}

void Backend::setRegionFormat(const QString &code) {
    if (code.isEmpty())
        return;
    m_regionFormat = code;
    emit languageChanged();
    runAction("omarchy", {"region", "formats", code}, "saved", "language");
}

void Backend::setDefaultBrowser(const QString &browser) {
    m_defaultBrowser = browser;
    emit defaultsChanged();
    runAction("omarchy", {"default", "browser", browser}, "saved", "defaults", 30000);
}

void Backend::setDefaultTerminal(const QString &terminal) {
    m_defaultTerminal = terminal;
    emit defaultsChanged();
    runAction("omarchy", {"default", "terminal", terminal}, "saved", "defaults");
}

void Backend::setDefaultEditor(const QString &editor) {
    m_defaultEditor = editor;
    emit defaultsChanged();
    runAction("omarchy", {"default", "editor", editor}, "saved", "defaults");
}

void Backend::setDefaultDictation(const QString &dictation) {
    m_defaultDictation = dictation;
    emit defaultsChanged();
    runAction("omarchy", {"default", "dictation", dictation}, "saved", "defaults");
}

void Backend::setDefaultAgent(const QString &agent) {
    m_defaultAgent = agent;
    emit defaultsChanged();
    runAction("omarchy", {"default", "agent", agent}, "saved", "defaults");
}

void Backend::launchApp(const QString &desktopId) {
    if (!m_runner || desktopId.trimmed().isEmpty())
        return;
    bool launched = false;
    if (m_runner->hasExecutable("gtk-launch"))
        launched = m_runner->launchDetached("gtk-launch", {desktopId});
    else if (m_runner->hasExecutable("gio"))
        launched = m_runner->launchDetached("gio", {"launch", m_paths.systemAppsDir + "/" + desktopId + ".desktop"});

    if (launched)
        setStatus("appLaunched", {}, false);
    else
        setStatus("missingTool", "gtk-launch", true);
}

void Backend::removeUserApp(const QString &desktopId, const QString &kind, const QString &name) {
    if (kind == "webapp" && !name.isEmpty()) {
        runAction("omarchy", {"webapp", "remove", name}, "appRemoved", "apps");
        return;
    }
    if (kind == "tui" && !name.isEmpty()) {
        runAction("omarchy", {"tui", "remove", name}, "appRemoved", "apps");
        return;
    }
    if (desktopId.isEmpty() || desktopId.contains('/') || desktopId.contains(".."))
        return;
    const QString path = m_paths.userAppsDir + "/" + desktopId + ".desktop";
    if (QFile::remove(path)) {
        setStatus("appRemoved", {}, false);
        refreshApps();
    } else {
        setStatus("actionFailed", path, true);
    }
}

void Backend::setPluginEnabled(const QString &pluginId, bool enabled) {
    if (pluginId.isEmpty())
        return;
    for (int i = 0; i < m_shellPlugins.size(); ++i) {
        QVariantMap p = m_shellPlugins[i].toMap();
        if (p.value("id").toString() == pluginId) {
            p["enabled"] = enabled;
            m_shellPlugins[i] = p;
            emit pluginsChanged();
            break;
        }
    }
    runAction("omarchy", {"plugin", enabled ? "enable" : "disable", pluginId}, "saved", "apps");
}

void Backend::installPluginFromGit(const QString &gitUrl) {
    const QString url = gitUrl.trimmed();
    if (!url.startsWith("https://") && !url.startsWith("http://")
        && !url.startsWith("git@") && !url.startsWith("ssh://")) {
        setStatus("invalidPluginUrl", {}, true);
        return;
    }
    runAction("omarchy", {"plugin", "add", url, "--enable", "--yes"}, "pluginInstalled", "apps", 60000);
}

void Backend::updatePlugin(const QString &pluginId) {
    QStringList args{"plugin", "update"};
    if (!pluginId.trimmed().isEmpty())
        args << pluginId.trimmed();
    args << "--yes";
    runAction("omarchy", args, "pluginsUpdated", "apps", 60000);
}

void Backend::removePlugin(const QString &pluginId) {
    if (pluginId.trimmed().isEmpty())
        return;
    runAction("omarchy", {"plugin", "remove", pluginId.trimmed(), "--yes"}, "pluginRemoved", "apps", 30000);
}

void Backend::clonePlugin(const QString &pluginId) {
    if (pluginId.trimmed().isEmpty())
        return;
    runAction("omarchy", {"plugin", "clone", pluginId.trimmed()}, "pluginCloned", "apps", 30000);
}

void Backend::reloadPlugins() {
    runAction("omarchy-shell", {"shell", "reloadPlugins"}, "restarted", "apps");
}

void Backend::runPrivilegedWithInput(const QString &polkitCmd, const QString &reason, const QStringList &pkexecArgs,
                                     const QByteArray &stdinData, const QString &successKey,
                                     const QString &refreshTarget) {
    if (!m_runner)
        return;

    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    auto runPkexec = [this, pkexecArgs, stdinData, successKey, refreshTarget]() {
        m_runner->runWithInput(
            "pkexec", pkexecArgs, stdinData,
            [this, successKey, refreshTarget](const SystemRunner::Result &result) {
                m_pendingOps = std::max(0, m_pendingOps - 1);
                if (m_pendingOps == 0)
                    emit busyChanged();

                if (!result.started) {
                    setStatus("missingTool", "pkexec", true);
                } else if (result.timedOut) {
                    setStatus("commandTimedOut", "pkexec", true);
                } else if (result.exitCode == 126 || result.exitCode == 127) {
                    // User dismissed the polkit authentication prompt.
                    setStatus("authCancelled", {}, false);
                } else if (result.exitCode != 0) {
                    const QString detail = firstNonEmptyLine(
                        result.stderrText.isEmpty() ? result.stdoutText : result.stderrText);
                    setStatus("actionFailed", detail.isEmpty() ? QStringLiteral("pkexec") : detail, true);
                } else if (!successKey.isEmpty()) {
                    setStatus(successKey, {}, false);
                }

                if (!refreshTarget.isEmpty())
                    refreshSection(refreshTarget);
            },
            45000, true);
    };

    // Provide Omarchy's polkit dialog a clear single-line reason before invoking pkexec.
    if (m_runner->hasExecutable("omarchy-shell") && !polkitCmd.isEmpty() && !reason.isEmpty()) {
        m_runner->run("omarchy-shell", {"-q", "omarchy.polkit", "expect", polkitCmd, reason},
                      [runPkexec](const SystemRunner::Result &) { runPkexec(); }, 3000, false);
    } else {
        runPkexec();
    }
}

void Backend::chooseUserAvatar(const QString &title) {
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
            setUserAvatar(path);
    });
}

void Backend::setUserAvatar(const QString &imagePath) {
    if (imagePath.isEmpty() || m_paths.userFaceFile.isEmpty())
        return;

    const QString targetPath = m_paths.userFaceFile;
    const bool wasBusy = m_pendingOps > 0;
    ++m_pendingOps;
    if (!wasBusy)
        emit busyChanged();

    QPointer<Backend> guard(this);
    auto locker = std::make_shared<QEventLoopLocker>();
    QThread *worker = QThread::create([guard, locker, imagePath, targetPath]() {
        QString error;
        const QImage src(imagePath);
        if (src.isNull()) {
            error = QStringLiteral("Could not read image");
        } else {
            const QImage avatar = composeSquareAvatar(src, 512);
            QDir().mkpath(QFileInfo(targetPath).absolutePath());
            QSaveFile out(targetPath);
            out.setDirectWriteFallback(false);
            if (!out.open(QIODevice::WriteOnly) || !avatar.save(&out, "PNG") || !out.commit())
                error = out.errorString();
        }
        if (guard) {
            QMetaObject::invokeMethod(
                guard,
                [guard, error]() {
                    if (!guard)
                        return;
                    guard->m_pendingOps = std::max(0, guard->m_pendingOps - 1);
                    if (guard->m_pendingOps == 0)
                        emit guard->busyChanged();
                    if (!error.isEmpty()) {
                        guard->setStatus("actionFailed", error, true);
                        return;
                    }
                    ++guard->m_avatarRevision;
                    guard->refreshUsers();
                    guard->setStatus("avatarUpdated", {}, false);
                },
                Qt::QueuedConnection);
        }
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void Backend::removeUserAvatar() {
    if (m_paths.userFaceFile.isEmpty())
        return;
    if (QFileInfo::exists(m_paths.userFaceFile) && !QFile::remove(m_paths.userFaceFile)) {
        setStatus("actionFailed", m_paths.userFaceFile, true);
        return;
    }
    ++m_avatarRevision;
    refreshUsers();
    setStatus("avatarRemoved", {}, false);
}

void Backend::updateUserFullName(const QString &username, const QString &fullName) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch())
        return;
    QString clean = fullName.trimmed();
    clean.remove(':').remove('\n').remove('\r');
    const QStringList args{"usermod", "-c", clean, username};
    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to update the display name for %1").arg(username),
                           args, {}, "saved", "users");
}

void Backend::changeUserPassword(const QString &username, const QString &newPassword) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch() || newPassword.isEmpty()
        || newPassword.contains('\n') || newPassword.contains('\r')) {
        setStatus("invalidPassword", {}, true);
        return;
    }
    const QByteArray payload = (username + ":" + newPassword + "\n").toUtf8();
    runPrivilegedWithInput("chpasswd",
                           QStringLiteral("Settings needs permission to change the password for %1").arg(username),
                           {"chpasswd"}, payload, "passwordChanged", "");
}

void Backend::createUserAccount(const QString &username, const QString &fullName, bool isAdmin,
                                const QString &password) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    const QString user = username.trimmed();
    if (!validUser.match(user).hasMatch()) {
        setStatus("invalidUsername", {}, true);
        return;
    }
    QString cleanName = fullName.trimmed();
    cleanName.remove(':').remove('\n').remove('\r');

    QStringList args{"useradd", "-m"};
    if (!cleanName.isEmpty())
        args << "-c" << cleanName;
    if (isAdmin)
        args << "-G" << "wheel";
    args << user;

    if (!password.isEmpty() && !password.contains('\n') && !password.contains('\r')) {
        // Create account, then set initial password over stdin pipe if creation succeeds.
        const bool wasBusy = m_pendingOps > 0;
        ++m_pendingOps;
        if (!wasBusy)
            emit busyChanged();

        auto createStep = [this, args, user, password]() {
            m_runner->run(
                "pkexec", args,
                [this, user, password](const SystemRunner::Result &res) {
                    m_pendingOps = std::max(0, m_pendingOps - 1);
                    if (m_pendingOps == 0)
                        emit busyChanged();
                    if (!res.ok()) {
                        if (res.exitCode == 126 || res.exitCode == 127)
                            setStatus("authCancelled", {}, false);
                        else {
                            const QString detail = firstNonEmptyLine(res.stderrText.isEmpty() ? res.stdoutText : res.stderrText);
                            setStatus("actionFailed", detail.isEmpty() ? QStringLiteral("useradd") : detail, true);
                        }
                        return;
                    }
                    refreshUsers();
                    const QByteArray payload = (user + ":" + password + "\n").toUtf8();
                    runPrivilegedWithInput(
                        "chpasswd",
                        QStringLiteral("Settings needs permission to set the initial password for %1").arg(user),
                        {"chpasswd"}, payload, "userCreated", "users");
                },
                45000, true);
        };

        if (m_runner && m_runner->hasExecutable("omarchy-shell")) {
            m_runner->run("omarchy-shell",
                          {"-q", "omarchy.polkit", "expect", args.join(' '),
                           QStringLiteral("Settings needs permission to create user account %1").arg(user)},
                          [createStep](const SystemRunner::Result &) { createStep(); }, 3000, false);
        } else if (m_runner) {
            createStep();
        }
        return;
    }

    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to create user account %1").arg(user),
                           args, {}, "userCreated", "users");
}

void Backend::setUserAdmin(const QString &username, bool isAdmin) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch())
        return;
    if (!isAdmin) {
        int adminCount = 0;
        for (const QVariant &v : m_userAccounts)
            if (v.toMap().value("isAdmin").toBool())
                ++adminCount;
        if (adminCount <= 1 && username == m_userName) {
            setStatus("lastAdminGuard", {}, true);
            return;
        }
    }
    const QStringList args = isAdmin ? QStringList{"usermod", "-aG", "wheel", username}
                                     : QStringList{"gpasswd", "-d", username, "wheel"};
    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to change administrator role for %1").arg(username),
                           args, {}, "saved", "users");
}

void Backend::deleteUserAccount(const QString &username, bool deleteHome) {
    static const QRegularExpression validUser("^[a-z_][a-z0-9_-]*$");
    if (!validUser.match(username).hasMatch() || username == m_userName) {
        setStatus("cannotDeleteCurrentUser", {}, true);
        return;
    }
    QStringList args{"userdel"};
    if (deleteHome)
        args << "-r";
    args << username;
    runPrivilegedWithInput(args.join(' '),
                           QStringLiteral("Settings needs permission to remove user account %1").arg(username),
                           args, {}, "userRemoved", "users");
}

void Backend::launchSecuritySetup(const QString &kind) {
    if (!m_runner)
        return;
    QString cmd;
    if (kind == "fingerprint")
        cmd = "omarchy-setup-security-fingerprint";
    else if (kind == "fido2")
        cmd = "omarchy-setup-security-fido2";
    else if (kind == "drive")
        cmd = "omarchy-drive-password";
    else if (kind == "passwd")
        cmd = "passwd";
    else
        return;

    bool launched = false;
    if (m_runner->hasExecutable("omarchy-launch-floating-terminal-with-presentation"))
        launched = m_runner->launchDetached("omarchy-launch-floating-terminal-with-presentation", {cmd});
    else if (m_runner->hasExecutable("xdg-terminal-exec"))
        launched = m_runner->launchDetached("xdg-terminal-exec", {"-e", cmd});

    if (launched)
        setStatus("securityLaunched", {}, false);
    else
        setStatus("missingTool", cmd, true);
}

void Backend::systemAction(const QString &action) {
    if (action != "lock" && action != "logout" && action != "reboot" && action != "shutdown")
        return;
    runAction("omarchy", {"system", action}, "", "");
}

void Backend::checkForUpdates() {
    if (!m_runner || m_updateState == "checking")
        return;

    m_updateState = "checking";
    m_updateError.clear();
    emit aboutChanged();

    struct CheckState {
        bool omarchyDone = false;
        bool pkgsDone = false;
        bool omarchyFailed = false;
        bool pkgsFailed = false;
        QString omarchyLine;
        QString errorDetail;
        QStringList packages;
    };
    auto state = std::make_shared<CheckState>();

    auto finalize = [this, state]() {
        if (!state->omarchyDone || !state->pkgsDone)
            return;

        QStringList combined = state->packages;
        if (!state->omarchyLine.isEmpty() && !combined.contains(state->omarchyLine))
            combined.prepend(state->omarchyLine);

        m_omarchyUpdateInfo = state->omarchyLine;
        m_availableUpdates = combined;
        m_pendingPackageUpdates = combined.size();
        m_lastUpdateCheckMs = QDateTime::currentMSecsSinceEpoch();

        if (!combined.isEmpty()) {
            m_updateState = "available";
            m_updateError.clear();
        } else if (state->omarchyFailed && state->pkgsFailed) {
            m_updateState = "error";
            m_updateError = state->errorDetail.isEmpty() ? QStringLiteral("checkupdates") : state->errorDetail;
        } else {
            m_updateState = "upToDate";
            m_updateError.clear();
        }
        emit aboutChanged();
    };

    runQuery(
        "omarchy", {"update", "available"},
        [state, finalize](const SystemRunner::Result &res) {
            state->omarchyDone = true;
            if (!res.started || res.timedOut) {
                state->omarchyFailed = true;
                state->errorDetail = QStringLiteral("omarchy");
            } else if (res.exitCode == 0) {
                state->omarchyLine = firstNonEmptyLine(res.stdoutText);
            } else if (res.exitCode == 2) {
                state->omarchyFailed = true;
                state->errorDetail = firstNonEmptyLine(res.stderrText.isEmpty() ? res.stdoutText : res.stderrText);
            }
            // Exit code 1 means Omarchy is up to date.
            finalize();
        },
        30000);

    if (m_runner->hasExecutable("checkupdates")) {
        runQuery(
            "checkupdates", {"--nocolor"},
            [state, finalize](const SystemRunner::Result &res) {
                state->pkgsDone = true;
                if (!res.started || res.timedOut) {
                    state->pkgsFailed = true;
                    if (state->errorDetail.isEmpty())
                        state->errorDetail = QStringLiteral("checkupdates");
                } else if (res.exitCode == 0) {
                    state->packages = nonEmptyLines(res.stdoutText);
                } else if (res.exitCode != 2) {
                    // checkupdates exits 2 when no updates are available.
                    state->pkgsFailed = true;
                    if (state->errorDetail.isEmpty())
                        state->errorDetail = firstNonEmptyLine(res.stderrText);
                }
                finalize();
            },
            30000);
    } else {
        state->pkgsDone = true;
        state->pkgsFailed = true;
        finalize();
    }
}

void Backend::runSystemUpdate() {
    if (!m_runner)
        return;

    bool launched = false;
    if (m_runner->hasExecutable("omarchy-launch-floating-terminal-with-presentation")) {
        launched = m_runner->launchDetached("omarchy-launch-floating-terminal-with-presentation",
                                            {"omarchy-update"});
    } else if (m_runner->hasExecutable("xdg-terminal-exec")) {
        launched = m_runner->launchDetached("xdg-terminal-exec", {"-e", "omarchy", "update"});
    }

    if (launched)
        setStatus("updateLaunched", {}, false);
    else
        setStatus("missingTool", "omarchy-update", true);
}
