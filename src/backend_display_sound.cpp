#include "backend.h"
#include "backend_internal.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

using namespace backend_detail;

namespace {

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

} // namespace

// --- Static parsers ---

bool Backend::parseWpctlVolume(const QString &output, int *percent, bool *muted) {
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
        const int curWidth = obj.value("width").toInt();
        const int curHeight = obj.value("height").toInt();
        const int curRate = static_cast<int>(std::lround(obj.value("refreshRate").toDouble()));
        const QJsonObject hw = obj.value("hardwareDetails").toObject();

        QVariantList modes;
        QSet<QString> seenModes;
        static const QRegularExpression modeRe("^(\\d+)x(\\d+)@([0-9.]+)Hz$");
        for (const QJsonValue &mv : obj.value("availableModes").toArray()) {
            const auto match = modeRe.match(mv.toString().trimmed());
            if (!match.hasMatch())
                continue;
            const int mw = match.captured(1).toInt();
            const int mh = match.captured(2).toInt();
            const int mr = static_cast<int>(std::lround(match.captured(3).toDouble()));
            const QString modeKey = QStringLiteral("%1x%2@%3").arg(mw).arg(mh).arg(mr);
            if (seenModes.contains(modeKey))
                continue;
            seenModes.insert(modeKey);
            QVariantMap entry;
            entry["mode"] = modeKey;
            entry["width"] = mw;
            entry["height"] = mh;
            entry["rate"] = mr;
            entry["label"] = QStringLiteral("%1 × %2 @ %3 Hz").arg(mw).arg(mh).arg(mr);
            modes << entry;
        }
        std::sort(modes.begin(), modes.end(), [](const QVariant &a, const QVariant &b) {
            const QVariantMap ma = a.toMap();
            const QVariantMap mb = b.toMap();
            const qint64 areaA = qint64(ma["width"].toInt()) * ma["height"].toInt();
            const qint64 areaB = qint64(mb["width"].toInt()) * mb["height"].toInt();
            if (areaA != areaB)
                return areaA > areaB;
            return ma["rate"].toInt() > mb["rate"].toInt();
        });
        const QString currentModeKey = QStringLiteral("%1x%2@%3").arg(curWidth).arg(curHeight).arg(curRate);

        QVariantMap mon;
        mon["id"] = obj.value("id").toInt();
        mon["name"] = name;
        mon["description"] = obj.value("description").toString();
        mon["make"] = obj.value("make").toString();
        mon["model"] = obj.value("model").toString();
        mon["width"] = curWidth;
        mon["height"] = curHeight;
        mon["refreshRate"] = curRate;
        mon["currentMode"] = currentModeKey;
        mon["availableModes"] = modes;
        mon["scale"] = obj.value("scale").toDouble(1.0);
        mon["rotation"] = rotationFromTransform(obj.value("transform").toInt());
        mon["focused"] = obj.value("focused").toBool();
        mon["vrr"] = obj.value("vrr").toBool();
        mon["vrrCapable"] = hw.value("vrrCapable").toBool();
        mon["hdrCapable"] = hw.value("hdr").toBool();
        mon["disabled"] = obj.value("disabled").toBool();
        mon["mirrorOf"] = mirrorOf;
        mon["mirrored"] = !mirrorOf.isEmpty() && mirrorOf != "none";
        mon["isInternal"] = isInternalConnector(name);
        list << mon;
    }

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

// --- Sound ---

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

void Backend::setOutputVolume(int percent) {
    const int clamped = std::clamp(percent, 0, 100);
    m_outputVolume = clamped;
    emit soundChanged();
    runAction("wpctl", {"set-volume", "@DEFAULT_AUDIO_SINK@", QString::number(clamped) + "%"}, "", "");
}

void Backend::setOutputMuted(bool muted) {
    m_outputMuted = muted;
    emit soundChanged();
    runAction("wpctl", {"set-mute", "@DEFAULT_AUDIO_SINK@", muted ? "1" : "0"}, "", "");
}

void Backend::setInputVolume(int percent) {
    const int clamped = std::clamp(percent, 0, 100);
    m_inputVolume = clamped;
    emit soundChanged();
    runAction("wpctl", {"set-volume", "@DEFAULT_AUDIO_SOURCE@", QString::number(clamped) + "%"}, "", "");
}

void Backend::setInputMuted(bool muted) {
    m_inputMuted = muted;
    emit soundChanged();
    runAction("wpctl", {"set-mute", "@DEFAULT_AUDIO_SOURCE@", muted ? "1" : "0"}, "", "");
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

// --- Display ---

void Backend::readNightLightConfig() {
    if (m_paths.shellJson.isEmpty())
        return;
    QFile file(m_paths.shellJson);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonObject nl = root.value("nightlight").toObject();
    if (nl.contains("temperature")) {
        const int clamped = std::clamp(nl.value("temperature").toInt(4000), 2000, 5500);
        if (clamped != m_nightLightTemperature) {
            m_nightLightTemperature = clamped;
            emit displayChanged();
        }
    }
}

void Backend::saveNightLightConfig(int kelvin) {
    updateShellJson([kelvin](QJsonObject &root) {
        QJsonObject nl = root.value("nightlight").toObject();
        nl["temperature"] = kelvin;
        root["nightlight"] = nl;
    });
}

void Backend::refreshDisplay() {
    readNightLightConfig();

    runQuery("hyprctl", {"monitors", "all", "-j"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_monitors = parseMonitors(res.stdoutText);
            m_displayMode = inferDisplayMode(m_monitors);
            emit displayChanged();
        }
    });

    runQuery("brightnessctl", {"-m", "info"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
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
        if (m_nightLightEnabled && obj.value("temperature").isDouble()) {
            const int temp = obj.value("temperature").toInt(0);
            if (temp >= 2000 && temp <= 5500)
                m_nightLightTemperature = temp;
        }
        emit displayChanged();
    });

    runQuery("hyprctl", {"-j", "getoption", "misc:vrr"}, [this](const SystemRunner::Result &res) {
        if (!res.ok())
            return;
        const QJsonObject obj = QJsonDocument::fromJson(res.stdoutText.toUtf8()).object();
        if (obj.contains("int")) {
            m_vrrMode = std::clamp(obj.value("int").toInt(0), 0, 2);
            emit displayChanged();
        }
    });
}

void Backend::setBrightness(int percent) {
    const int clamped = std::clamp(percent, 5, 100);
    m_brightness = clamped;
    emit displayChanged();
    runAction("brightnessctl", {"set", QString::number(clamped) + "%"}, "", "");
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

    if (enabled) {
        // Launch hyprsunset with detached /dev/null stdio so it never inherits
        // QProcess's stdout/stderr pipe and gets killed by SIGPIPE when the
        // helper exits (omarchy-toggle-nightlight leaves stdio open).
        static const QString enableScript = QStringLiteral(
            "temp=\"$1\"\n"
            "started=0\n"
            "if ! pgrep -u \"$USER\" -x hyprsunset >/dev/null 2>&1; then\n"
            "  started=1\n"
            "  if command -v uwsm-app >/dev/null 2>&1; then\n"
            "    setsid uwsm-app -- hyprsunset </dev/null >/dev/null 2>&1 &\n"
            "  else\n"
            "    setsid hyprsunset </dev/null >/dev/null 2>&1 &\n"
            "  fi\n"
            "fi\n"
            "applied=0\n"
            "for _ in $(seq 1 25); do\n"
            "  if hyprctl hyprsunset temperature \"$temp\" >/dev/null 2>&1; then\n"
            "    applied=1\n"
            "    break\n"
            "  fi\n"
            "  sleep 0.15\n"
            "done\n"
            "if [ \"$applied\" != \"1\" ]; then\n"
            "  echo 'Could not connect to hyprsunset' >&2\n"
            "  exit 1\n"
            "fi\n"
            "if [ \"$started\" = \"1\" ]; then\n"
            "  sleep 0.3\n"
            "  hyprctl hyprsunset temperature \"$temp\" >/dev/null 2>&1 || true\n"
            "fi\n"
            "omarchy-shell -q nightlight refresh >/dev/null 2>&1 || true\n");
        runAction("bash", {"-c", enableScript, "_", QString::number(m_nightLightTemperature)}, "saved", "display");
    } else {
        static const QString disableScript = QStringLiteral(
            "if pgrep -u \"$USER\" -x hyprsunset >/dev/null 2>&1; then\n"
            "  hyprctl hyprsunset temperature 6500 >/dev/null 2>&1 || true\n"
            "  hyprctl hyprsunset identity >/dev/null 2>&1 || true\n"
            "fi\n"
            "omarchy-shell -q nightlight refresh >/dev/null 2>&1 || true\n");
        runAction("bash", {"-c", disableScript}, "saved", "display");
    }
}

void Backend::setNightLightTemperature(int kelvin) {
    const int clamped = std::clamp(static_cast<int>(std::lround(kelvin / 100.0) * 100), 2000, 5500);
    m_nightLightTemperature = clamped;
    emit displayChanged();
    saveNightLightConfig(clamped);

    if (m_nightLightEnabled) {
        static const QString tempScript = QStringLiteral(
            "temp=\"$1\"\n"
            "if ! pgrep -u \"$USER\" -x hyprsunset >/dev/null 2>&1; then\n"
            "  if command -v uwsm-app >/dev/null 2>&1; then\n"
            "    setsid uwsm-app -- hyprsunset </dev/null >/dev/null 2>&1 &\n"
            "  else\n"
            "    setsid hyprsunset </dev/null >/dev/null 2>&1 &\n"
            "  fi\n"
            "  for _ in $(seq 1 20); do\n"
            "    hyprctl hyprsunset temperature \"$temp\" >/dev/null 2>&1 && break\n"
            "    sleep 0.15\n"
            "  done\n"
            "else\n"
            "  hyprctl hyprsunset temperature \"$temp\" >/dev/null 2>&1\n"
            "fi\n"
            "omarchy-shell -q nightlight refresh >/dev/null 2>&1 || true\n");
        runAction("bash", {"-c", tempScript, "_", QString::number(clamped)}, "", "");
    }
}

void Backend::setMonitorScale(const QString &monitor, double scale) {
    runAction("omarchy",
              {"hyprland", "monitor", "scaling", "--monitor", monitor, QString::number(scale, 'f', 2)},
              "saved", "display");
}

void Backend::startDisplayRevertCountdown(const QString &kind, const QString &prevDisplayMode,
                                          const QString &monitor, const QString &prevMode, int prevRotation) {
    m_revertKind = kind;
    m_revertDisplayMode = prevDisplayMode;
    m_revertMonitor = monitor;
    m_revertMonitorMode = prevMode;
    m_revertMonitorRotation = prevRotation;
    m_displayRevertSeconds = 15;
    m_displayRevertTimer.start();
    emit displayRevertChanged();
}

void Backend::confirmDisplayChanges() {
    m_displayRevertTimer.stop();
    if (m_displayRevertSeconds == 0 && m_revertKind.isEmpty())
        return;
    m_displayRevertSeconds = 0;
    m_revertKind.clear();
    emit displayRevertChanged();
}

void Backend::revertDisplayChanges() {
    m_displayRevertTimer.stop();
    const QString kind = m_revertKind;
    const QString prevDisplayMode = m_revertDisplayMode;
    const QString mon = m_revertMonitor;
    const QString prevMode = m_revertMonitorMode;
    const int prevRot = m_revertMonitorRotation;

    m_displayRevertSeconds = 0;
    m_revertKind.clear();
    emit displayRevertChanged();

    if (kind == "mode" && !mon.isEmpty() && !prevMode.isEmpty()) {
        runAction("omarchy", {"hyprland", "monitor", "resolution", "--monitor", mon, prevMode},
                  "displayReverted", "display");
    } else if (kind == "rotation" && !mon.isEmpty()) {
        runAction("omarchy", {"hyprland", "monitor", "rotate", "--monitor", mon, QString::number(prevRot)},
                  "displayReverted", "display");
    } else if (kind == "displayMode" && !prevDisplayMode.isEmpty()) {
        const QString savedKind = m_revertKind;
        setDisplayMode(prevDisplayMode);
        // Reverting should not start another revert countdown.
        confirmDisplayChanges();
        Q_UNUSED(savedKind);
        setStatus("displayReverted", {}, false);
    }
}

void Backend::setMonitorRotation(const QString &monitor, int degrees) {
    int prevRotation = 0;
    for (const QVariant &v : m_monitors) {
        const QVariantMap m = v.toMap();
        if (m.value("name").toString() == monitor) {
            prevRotation = m.value("rotation").toInt();
            break;
        }
    }
    if (prevRotation != degrees)
        startDisplayRevertCountdown(QStringLiteral("rotation"), {}, monitor, {}, prevRotation);
    runAction("omarchy",
              {"hyprland", "monitor", "rotate", "--monitor", monitor, QString::number(degrees)},
              "saved", "display");
}

void Backend::setMonitorMode(const QString &monitor, const QString &mode) {
    if (monitor.trimmed().isEmpty() || mode.trimmed().isEmpty())
        return;
    QString prevMode;
    for (const QVariant &v : m_monitors) {
        const QVariantMap m = v.toMap();
        if (m.value("name").toString() == monitor) {
            prevMode = m.value("currentMode").toString();
            break;
        }
    }
    if (!prevMode.isEmpty() && prevMode != mode)
        startDisplayRevertCountdown(QStringLiteral("mode"), {}, monitor, prevMode, 0);
    runAction("omarchy",
              {"hyprland", "monitor", "resolution", "--monitor", monitor, mode},
              "saved", "display");
}

void Backend::setVrrMode(int mode) {
    m_vrrMode = std::clamp(mode, 0, 2);
    emit displayChanged();
    runAction("hyprctl",
              {"eval", QStringLiteral("hl.config({ misc = { vrr = %1 } })").arg(m_vrrMode)},
              "saved", "display");
}

void Backend::setDisplayMode(const QString &mode) {
    if (m_monitors.size() < 2)
        return;
    if (mode != "primary" && mode != "duplicate" && mode != "extend" && mode != "secondary")
        return;

    static const QRegularExpression safeOutputRe(QStringLiteral("^[A-Za-z0-9._-]+$"));
    auto monitorEnableExpr = [](const QString &output) {
        return QStringLiteral("hl.monitor({ output = \"%1\", disabled = false, mode = \"preferred\", position = \"auto\", scale = 1 })")
            .arg(output);
    };
    auto monitorMirrorExpr = [](const QString &output, const QString &mirrorOf) {
        return QStringLiteral("hl.monitor({ output = \"%1\", disabled = false, mode = \"preferred\", position = \"auto\", scale = 1, mirror = \"%2\" })")
            .arg(output, mirrorOf);
    };
    auto monitorDisableExpr = [](const QString &output) {
        return QStringLiteral("hl.monitor({ output = \"%1\", disabled = true })").arg(output);
    };

    const QString prevMode = m_displayMode;
    const QVariantMap primary = m_monitors[0].toMap();
    const QString primaryName = primary.value("name").toString();
    if (!safeOutputRe.match(primaryName).hasMatch()) {
        setStatus("actionFailed", QStringLiteral("Invalid display output name"), true);
        return;
    }
    const bool primaryInternal = primary.value("isInternal").toBool();
    QStringList secondaries;
    QStringList disabledSecondaries;
    for (int i = 1; i < m_monitors.size(); ++i) {
        const QVariantMap sec = m_monitors[i].toMap();
        const QString name = sec.value("name").toString();
        if (!safeOutputRe.match(name).hasMatch()) {
            setStatus("actionFailed", QStringLiteral("Invalid display output name"), true);
            return;
        }
        secondaries << name;
        if (sec.value("disabled").toBool())
            disabledSecondaries << name;
    }

    m_displayMode = mode;
    emit displayChanged();
    if (!prevMode.isEmpty() && prevMode != mode)
        startDisplayRevertCountdown(QStringLiteral("displayMode"), prevMode, {}, {}, 0);

    QList<CommandStep> steps;
    if (mode == "extend") {
        if (primaryInternal) {
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "off"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "on"}, true};
            for (const QString &sec : disabledSecondaries)
                steps << CommandStep{"hyprctl", {"eval", monitorEnableExpr(sec)}, false};
        } else {
            steps << CommandStep{"hyprctl", {"eval", monitorEnableExpr(primaryName)}, false};
            for (const QString &sec : secondaries)
                steps << CommandStep{"hyprctl", {"eval", monitorEnableExpr(sec)}, false};
        }
    } else if (mode == "duplicate") {
        if (primaryInternal) {
            for (const QString &sec : disabledSecondaries)
                steps << CommandStep{"hyprctl", {"eval", monitorEnableExpr(sec)}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "on"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "on"}, false};
        } else {
            steps << CommandStep{"hyprctl", {"eval", monitorEnableExpr(primaryName)}, false};
            for (const QString &sec : secondaries)
                steps << CommandStep{"hyprctl", {"eval", monitorMirrorExpr(sec, primaryName)}, false};
        }
    } else if (mode == "primary") {
        if (primaryInternal) {
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "off"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "on"}, true};
        } else {
            steps << CommandStep{"hyprctl", {"eval", monitorEnableExpr(primaryName)}, false};
        }
        for (const QString &sec : secondaries)
            steps << CommandStep{"hyprctl", {"eval", monitorDisableExpr(sec)}, false};
    } else if (mode == "secondary") {
        for (const QString &sec : disabledSecondaries)
            steps << CommandStep{"hyprctl", {"eval", monitorEnableExpr(sec)}, false};
        if (primaryInternal) {
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "mirror", "off"}, true};
            steps << CommandStep{"omarchy", {"hyprland", "monitor", "internal", "off"}, false};
        } else {
            steps << CommandStep{"hyprctl", {"eval", monitorDisableExpr(primaryName)}, false};
        }
    }

    runSequence(steps, "saved", "display");
}
