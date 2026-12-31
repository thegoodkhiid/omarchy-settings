#include "backend.h"
#include "backend_internal.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

using namespace backend_detail;

// --- Static parsers ---

QVariantList Backend::parseKeybindingsOutput(const QString &output) {
    QVariantList list;
    for (const QString &raw : output.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        int sep = line.indexOf(QStringLiteral("→"));
        int sepLen = 1;
        if (sep < 0) {
            sep = line.indexOf(QStringLiteral("->"));
            sepLen = 2;
        }
        if (sep <= 0)
            continue;
        QVariantMap item;
        item["keys"] = line.left(sep).trimmed();
        item["description"] = line.mid(sep + sepLen).trimmed();
        list << item;
    }
    return list;
}

QVariantList Backend::parseCustomBindingsLua(const QString &content) {
    QVariantList list;
    static const QRegularExpression re(
        R"re(^\s*o\.bind\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\))re");
    const QStringList lines = content.split('\n');
    auto unescape = [](QString s) {
        s.replace("\\\"", "\"").replace("\\\\", "\\");
        return s;
    };
    for (int i = 0; i < lines.size(); ++i) {
        const auto m = re.match(lines[i]);
        if (!m.hasMatch())
            continue;
        QVariantMap item;
        item["lineIndex"] = i;
        item["keys"] = unescape(m.captured(1));
        item["description"] = unescape(m.captured(2));
        item["command"] = unescape(m.captured(3));
        list << item;
    }
    return list;
}

// --- Input & Devices ---

void Backend::readCustomKeybindings() {
    QString content;
    if (!m_paths.hyprBindingsLua.isEmpty()) {
        if (QFile f(m_paths.hyprBindingsLua); f.open(QIODevice::ReadOnly))
            content = QString::fromUtf8(f.readAll());
    }
    m_customKeybindings = parseCustomBindingsLua(content);
    emit inputChanged();
}

void Backend::refreshInput() {
    readLocalToggles();
    readCustomKeybindings();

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
    queryOption("input:kb_layout", [this](const QJsonObject &obj) {
        const QString s = obj.value("str").toString().trimmed();
        if (!s.isEmpty() && s != "[[EMPTY]]") {
            m_kbLayout = s;
            emit inputChanged();
        }
    });
    queryOption("input:kb_variant", [this](const QJsonObject &obj) {
        const QString s = obj.value("str").toString().trimmed();
        m_kbVariant = (s == "[[EMPTY]]") ? QString() : s;
        emit inputChanged();
    });
    queryOption("input:repeat_rate", [this](const QJsonObject &obj) {
        if (obj.contains("int")) {
            m_repeatRate = std::clamp(obj.value("int").toInt(40), 10, 100);
            emit inputChanged();
        }
    });
    queryOption("input:repeat_delay", [this](const QJsonObject &obj) {
        if (obj.contains("int")) {
            m_repeatDelay = std::clamp(obj.value("int").toInt(250), 100, 1000);
            emit inputChanged();
        }
    });

    runQuery("omarchy", {"menu", "keybindings", "--print"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_keybindings = parseKeybindingsOutput(res.stdoutText);
            emit inputChanged();
        }
    });
}

void Backend::savePointerLuaOverride() {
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
        "      tap_to_click = %8,\n"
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

    markSelfWrite();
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

void Backend::saveKeyboardLuaOverride() {
    if (m_paths.togglesDir.isEmpty())
        return;
    const QString luaPath = m_paths.togglesDir + "/hypr/settings-keyboard.lua";
    QDir().mkpath(QFileInfo(luaPath).absolutePath());

    QString cleanLayout = m_kbLayout.trimmed();
    cleanLayout.remove('"').remove('\\').remove('\n');
    if (cleanLayout.isEmpty())
        cleanLayout = QStringLiteral("us");
    QString cleanVariant = m_kbVariant.trimmed();
    cleanVariant.remove('"').remove('\\').remove('\n');

    const QString lua = QStringLiteral(
        "-- Managed by Omarchy Settings (keyboard layout & repeat preferences).\n"
        "hl.config({\n"
        "  input = {\n"
        "    kb_layout = \"%1\",\n"
        "    kb_variant = \"%2\",\n"
        "    repeat_rate = %3,\n"
        "    repeat_delay = %4,\n"
        "  },\n"
        "})\n")
                            .arg(cleanLayout, cleanVariant, QString::number(m_repeatRate),
                                 QString::number(m_repeatDelay));

    markSelfWrite();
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

void Backend::applyHyprPointerOption(const QString &luaExpr) {
    savePointerLuaOverride();
    runAction("hyprctl", {"eval", luaExpr}, "", "");
}

void Backend::applyHyprKeyboardOption(const QString &luaExpr) {
    saveKeyboardLuaOverride();
    runAction("hyprctl", {"eval", luaExpr}, "", "");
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
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { sensitivity = %1 } })").arg(QString::number(m_pointerSensitivity, 'f', 2)));
}

void Backend::setAccelProfile(const QString &profile) {
    const QString clean = (profile == "flat") ? QStringLiteral("flat") : QStringLiteral("adaptive");
    m_accelProfile = clean;
    emit inputChanged();
    applyHyprPointerOption(QStringLiteral("hl.config({ input = { accel_profile = \"%1\" } })").arg(clean));
}

void Backend::setMouseScrollFactor(double factor) {
    m_mouseScrollFactor = std::clamp(std::round(factor * 10.0) / 10.0, 0.2, 3.0);
    emit inputChanged();
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { scroll_factor = %1 } })").arg(QString::number(m_mouseScrollFactor, 'f', 2)));
}

void Backend::setMouseNaturalScroll(bool enabled) {
    m_mouseNaturalScroll = enabled;
    emit inputChanged();
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { natural_scroll = %1 } })").arg(enabled ? "true" : "false"));
}

void Backend::setMouseLeftHanded(bool enabled) {
    m_mouseLeftHanded = enabled;
    emit inputChanged();
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { left_handed = %1 } })").arg(enabled ? "true" : "false"));
}

void Backend::setTouchpadScrollFactor(double factor) {
    m_touchpadScrollFactor = std::clamp(std::round(factor * 10.0) / 10.0, 0.1, 2.0);
    emit inputChanged();
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { touchpad = { scroll_factor = %1 } } })")
            .arg(QString::number(m_touchpadScrollFactor, 'f', 2)));
}

void Backend::setTouchpadNaturalScroll(bool enabled) {
    m_touchpadNaturalScroll = enabled;
    emit inputChanged();
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { touchpad = { natural_scroll = %1 } } })").arg(enabled ? "true" : "false"));
}

void Backend::setTouchpadTapToClick(bool enabled) {
    m_touchpadTapToClick = enabled;
    emit inputChanged();
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { touchpad = { tap_to_click = %1 } } })").arg(enabled ? "true" : "false"));
}

void Backend::setTouchpadDisableWhileTyping(bool enabled) {
    m_touchpadDisableWhileTyping = enabled;
    emit inputChanged();
    applyHyprPointerOption(
        QStringLiteral("hl.config({ input = { touchpad = { disable_while_typing = %1 } } })")
            .arg(enabled ? "true" : "false"));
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

    if (!m_paths.togglesDir.isEmpty()) {
        markSelfWrite();
        QFile::remove(m_paths.togglesDir + "/hypr/settings-input.lua");
    }

    const QString resetLua = QStringLiteral(
        "hl.config({ input = { sensitivity = 0.00, accel_profile = \"adaptive\", scroll_factor = 1.00, "
        "natural_scroll = false, left_handed = false, touchpad = { scroll_factor = 0.40, "
        "natural_scroll = false, tap_to_click = true, disable_while_typing = true } } })");
    runAction("hyprctl", {"eval", resetLua}, "saved", "input");
}

void Backend::setKeyboardLayout(const QString &layout, const QString &variant) {
    QString cleanLayout = layout.trimmed();
    cleanLayout.remove('"').remove('\\').remove('\n').remove('\r');
    if (cleanLayout.isEmpty())
        return;
    QString cleanVariant = variant.trimmed();
    cleanVariant.remove('"').remove('\\').remove('\n').remove('\r');

    m_kbLayout = cleanLayout;
    m_kbVariant = cleanVariant;
    emit inputChanged();
    saveKeyboardLuaOverride();

    const QString lua = QStringLiteral("hl.config({ input = { kb_layout = \"%1\", kb_variant = \"%2\" } })")
                            .arg(m_kbLayout, m_kbVariant);
    runAction("hyprctl", {"eval", lua}, "saved", "input");
}

void Backend::setRepeatRate(int rate) {
    m_repeatRate = std::clamp(rate, 10, 100);
    emit inputChanged();
    applyHyprKeyboardOption(QStringLiteral("hl.config({ input = { repeat_rate = %1 } })").arg(m_repeatRate));
}

void Backend::setRepeatDelay(int delay) {
    m_repeatDelay = std::clamp(delay, 100, 1000);
    emit inputChanged();
    applyHyprKeyboardOption(QStringLiteral("hl.config({ input = { repeat_delay = %1 } })").arg(m_repeatDelay));
}

void Backend::addCustomKeybinding(const QString &keys, const QString &description, const QString &command) {
    auto escapeLua = [](QString s) {
        s = s.trimmed();
        s.replace('\\', "\\\\").replace('"', "\\\"").remove('\n').remove('\r');
        return s;
    };
    const QString k = escapeLua(keys);
    const QString d = escapeLua(description);
    const QString c = escapeLua(command);
    if (k.isEmpty() || d.isEmpty() || c.isEmpty()) {
        setStatus("invalidBinding", {}, true);
        return;
    }

    QString content;
    if (QFile existing(m_paths.hyprBindingsLua); existing.open(QIODevice::ReadOnly))
        content = QString::fromUtf8(existing.readAll());
    if (!content.isEmpty() && !content.endsWith('\n'))
        content += '\n';
    content += QStringLiteral("o.bind(\"%1\", \"%2\", \"%3\")\n").arg(k, d, c);

    QDir().mkpath(QFileInfo(m_paths.hyprBindingsLua).absolutePath());
    QSaveFile out(m_paths.hyprBindingsLua);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        setStatus("actionFailed", out.errorString(), true);
        return;
    }
    out.write(content.toUtf8());
    if (!out.commit()) {
        setStatus("actionFailed", out.errorString(), true);
        return;
    }

    readCustomKeybindings();
    runAction("hyprctl", {"reload"}, "bindingAdded", "input");
}

void Backend::removeCustomKeybinding(int lineIndex) {
    if (m_paths.hyprBindingsLua.isEmpty() || lineIndex < 0)
        return;
    QFile existing(m_paths.hyprBindingsLua);
    if (!existing.open(QIODevice::ReadOnly))
        return;
    QStringList lines = QString::fromUtf8(existing.readAll()).split('\n');
    existing.close();
    if (lineIndex >= lines.size())
        return;

    lines.removeAt(lineIndex);
    QSaveFile out(m_paths.hyprBindingsLua);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        setStatus("actionFailed", out.errorString(), true);
        return;
    }
    out.write(lines.join('\n').toUtf8());
    if (!out.commit()) {
        setStatus("actionFailed", out.errorString(), true);
        return;
    }

    readCustomKeybindings();
    runAction("hyprctl", {"reload"}, "bindingRemoved", "input");
}

// --- Windows & Effects ---

void Backend::refreshWindows() {
    runQuery("omarchy", {"hyprland", "workspace", "layout", "default"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            const QString val = firstNonEmptyLine(res.stdoutText);
            if (val == "dwindle" || val == "scrolling" || val == "floating") {
                m_workspaceLayout = val;
                emit windowsChanged();
            }
        }
    });

    auto queryOpt = [this](const QString &opt, std::function<void(const QJsonObject &)> handler) {
        runQuery("hyprctl", {"-j", "getoption", opt}, [handler = std::move(handler)](const SystemRunner::Result &res) {
            if (!res.ok())
                return;
            const QJsonObject obj = QJsonDocument::fromJson(res.stdoutText.toUtf8()).object();
            if (!obj.isEmpty())
                handler(obj);
        });
    };

    auto cssOrInt = [](const QJsonObject &obj, int fallback) {
        if (obj.contains("int"))
            return obj.value("int").toInt(fallback);
        if (obj.contains("css")) {
            bool ok = false;
            const int v = obj.value("css").toString().section(' ', 0, 0).toInt(&ok);
            if (ok)
                return v;
        }
        return fallback;
    };

    queryOpt("general:gaps_in", [this, cssOrInt](const QJsonObject &obj) {
        m_gapsIn = std::clamp(cssOrInt(obj, 5), 0, 30);
        emit windowsChanged();
    });
    queryOpt("general:gaps_out", [this, cssOrInt](const QJsonObject &obj) {
        m_gapsOut = std::clamp(cssOrInt(obj, 10), 0, 40);
        emit windowsChanged();
    });
    queryOpt("general:border_size", [this](const QJsonObject &obj) {
        if (obj.contains("int")) {
            m_borderSize = std::clamp(obj.value("int").toInt(2), 0, 8);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:rounding", [this](const QJsonObject &obj) {
        if (obj.contains("int")) {
            m_windowRounding = std::clamp(obj.value("int").toInt(6), 0, 24);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:active_opacity", [this](const QJsonObject &obj) {
        if (obj.contains("float")) {
            m_activeOpacity = std::clamp(obj.value("float").toDouble(1.0), 0.5, 1.0);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:inactive_opacity", [this](const QJsonObject &obj) {
        if (obj.contains("float")) {
            m_inactiveOpacity = std::clamp(obj.value("float").toDouble(1.0), 0.5, 1.0);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:dim_inactive", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_dimInactive = obj.value("bool").toBool();
            emit windowsChanged();
        }
    });
    queryOpt("decoration:blur:enabled", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_blurEnabled = obj.value("bool").toBool(true);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:blur:size", [this](const QJsonObject &obj) {
        if (obj.contains("int")) {
            m_blurSize = std::clamp(obj.value("int").toInt(8), 1, 20);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:blur:passes", [this](const QJsonObject &obj) {
        if (obj.contains("int")) {
            m_blurPasses = std::clamp(obj.value("int").toInt(1), 1, 6);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:shadow:enabled", [this](const QJsonObject &obj) {
        if (obj.contains("bool")) {
            m_shadowEnabled = obj.value("bool").toBool(true);
            emit windowsChanged();
        }
    });
    queryOpt("decoration:shadow:range", [this](const QJsonObject &obj) {
        if (obj.contains("int")) {
            m_shadowRange = std::clamp(obj.value("int").toInt(16), 0, 40);
            emit windowsChanged();
        }
    });
}

void Backend::saveWindowsLuaOverride() {
    if (m_paths.togglesDir.isEmpty())
        return;
    const QString luaPath = m_paths.togglesDir + "/hypr/settings-windows.lua";
    QDir().mkpath(QFileInfo(luaPath).absolutePath());

    const QString lua = QStringLiteral(
        "-- Managed by Omarchy Settings (windows & visual effects).\n"
        "hl.config({\n"
        "  general = {\n"
        "    gaps_in = %1,\n"
        "    gaps_out = %2,\n"
        "    border_size = %3,\n"
        "  },\n"
        "  decoration = {\n"
        "    rounding = %4,\n"
        "    active_opacity = %5,\n"
        "    inactive_opacity = %6,\n"
        "    dim_inactive = %7,\n"
        "    blur = {\n"
        "      enabled = %8,\n"
        "      size = %9,\n"
        "      passes = %10,\n"
        "    },\n"
        "    shadow = {\n"
        "      enabled = %11,\n"
        "      range = %12,\n"
        "    },\n"
        "  },\n"
        "})\n")
                            .arg(m_gapsIn)
                            .arg(m_gapsOut)
                            .arg(m_borderSize)
                            .arg(m_windowRounding)
                            .arg(QString::number(m_activeOpacity, 'f', 2))
                            .arg(QString::number(m_inactiveOpacity, 'f', 2))
                            .arg(m_dimInactive ? "true" : "false")
                            .arg(m_blurEnabled ? "true" : "false")
                            .arg(m_blurSize)
                            .arg(m_blurPasses)
                            .arg(m_shadowEnabled ? "true" : "false")
                            .arg(m_shadowRange);

    markSelfWrite();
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

void Backend::applyHyprWindowsOption(const QString &luaExpr) {
    saveWindowsLuaOverride();
    runAction("hyprctl", {"eval", luaExpr}, "", "");
}

void Backend::setWorkspaceLayout(const QString &layout) {
    if (layout != "dwindle" && layout != "scrolling" && layout != "floating")
        return;
    m_workspaceLayout = layout;
    emit windowsChanged();
    runAction("omarchy", {"hyprland", "workspace", "layout", "default", layout}, "saved", "windows");
}

void Backend::setGapsIn(int px) {
    m_gapsIn = std::clamp(px, 0, 30);
    emit windowsChanged();
    applyHyprWindowsOption(QStringLiteral("hl.config({ general = { gaps_in = %1 } })").arg(m_gapsIn));
}

void Backend::setGapsOut(int px) {
    m_gapsOut = std::clamp(px, 0, 40);
    emit windowsChanged();
    applyHyprWindowsOption(QStringLiteral("hl.config({ general = { gaps_out = %1 } })").arg(m_gapsOut));
}

void Backend::setBorderSize(int px) {
    m_borderSize = std::clamp(px, 0, 8);
    emit windowsChanged();
    applyHyprWindowsOption(QStringLiteral("hl.config({ general = { border_size = %1 } })").arg(m_borderSize));
}

void Backend::setWindowRounding(int px) {
    m_windowRounding = std::clamp(px, 0, 24);
    emit windowsChanged();
    applyHyprWindowsOption(QStringLiteral("hl.config({ decoration = { rounding = %1 } })").arg(m_windowRounding));
}

void Backend::setActiveOpacity(double opacity) {
    m_activeOpacity = std::clamp(std::round(opacity * 20.0) / 20.0, 0.5, 1.0);
    emit windowsChanged();
    applyHyprWindowsOption(
        QStringLiteral("hl.config({ decoration = { active_opacity = %1 } })")
            .arg(QString::number(m_activeOpacity, 'f', 2)));
}

void Backend::setInactiveOpacity(double opacity) {
    m_inactiveOpacity = std::clamp(std::round(opacity * 20.0) / 20.0, 0.5, 1.0);
    emit windowsChanged();
    applyHyprWindowsOption(
        QStringLiteral("hl.config({ decoration = { inactive_opacity = %1 } })")
            .arg(QString::number(m_inactiveOpacity, 'f', 2)));
}

void Backend::setDimInactive(bool enabled) {
    m_dimInactive = enabled;
    emit windowsChanged();
    applyHyprWindowsOption(
        QStringLiteral("hl.config({ decoration = { dim_inactive = %1 } })").arg(enabled ? "true" : "false"));
}

void Backend::setBlurEnabled(bool enabled) {
    m_blurEnabled = enabled;
    emit windowsChanged();
    applyHyprWindowsOption(
        QStringLiteral("hl.config({ decoration = { blur = { enabled = %1 } } })").arg(enabled ? "true" : "false"));
}

void Backend::setBlurSize(int size) {
    m_blurSize = std::clamp(size, 1, 20);
    emit windowsChanged();
    applyHyprWindowsOption(QStringLiteral("hl.config({ decoration = { blur = { size = %1 } } })").arg(m_blurSize));
}

void Backend::setBlurPasses(int passes) {
    m_blurPasses = std::clamp(passes, 1, 6);
    emit windowsChanged();
    applyHyprWindowsOption(QStringLiteral("hl.config({ decoration = { blur = { passes = %1 } } })").arg(m_blurPasses));
}

void Backend::setShadowEnabled(bool enabled) {
    m_shadowEnabled = enabled;
    emit windowsChanged();
    applyHyprWindowsOption(
        QStringLiteral("hl.config({ decoration = { shadow = { enabled = %1 } } })").arg(enabled ? "true" : "false"));
}

void Backend::setShadowRange(int range) {
    m_shadowRange = std::clamp(range, 0, 40);
    emit windowsChanged();
    applyHyprWindowsOption(
        QStringLiteral("hl.config({ decoration = { shadow = { range = %1 } } })").arg(m_shadowRange));
}

void Backend::resetWindowsSettings() {
    if (!m_paths.togglesDir.isEmpty()) {
        markSelfWrite();
        QFile::remove(m_paths.togglesDir + "/hypr/settings-windows.lua");
    }
    runAction("hyprctl", {"reload"}, "saved", "windows");
}
