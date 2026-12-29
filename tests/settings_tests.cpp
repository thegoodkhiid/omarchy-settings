#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "systemrunner.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

// Deterministic in-memory SystemRunner for unit and UI tests.
class FakeSystemRunner : public SystemRunner {
public:
    QSet<QString> executables{"nmcli", "bluetoothctl", "wpctl", "pactl", "hyprctl",
                              "brightnessctl", "powerprofilesctl", "omarchy", "omarchy-shell",
                              "omarchy-hyprland-animations-off", "timedatectl", "hostnamectl", "lspci",
                              "checkupdates", "omarchy-launch-floating-terminal-with-presentation"};
    QHash<QString, Result> responses;
    QStringList calls;
    QStringList detachedCalls;

    static QString keyFor(const QString &program, const QStringList &args) {
        return args.isEmpty() ? program : (program + " " + args.join(' '));
    }

    void stub(const QString &program, const QStringList &args, const QString &stdoutText, int exitCode = 0,
              const QString &stderrText = {}, bool started = true) {
        Result r;
        r.started = started;
        r.exitCode = exitCode;
        r.stdoutText = stdoutText;
        r.stderrText = stderrText;
        responses.insert(keyFor(program, args), r);
    }

    void run(const QString &program, const QStringList &args, Callback callback, int, bool) override {
        const QString key = keyFor(program, args);
        calls << key;
        Result r;
        if (responses.contains(key)) {
            r = responses.value(key);
        } else if (executables.contains(program)) {
            r.started = true;
            r.exitCode = 0;
        } else {
            r.started = false;
            r.exitCode = -1;
        }
        if (callback)
            callback(r);
    }

    bool hasExecutable(const QString &program) const override { return executables.contains(program); }

    bool launchDetached(const QString &program, const QStringList &args) override {
        if (!executables.contains(program))
            return false;
        detachedCalls << keyFor(program, args);
        return true;
    }
};

Backend::Paths tempPaths(const QTemporaryDir &dir) {
    Backend::Paths p;
    p.shellJson = dir.filePath("config/omarchy/shell.json");
    p.togglesDir = dir.filePath("state/omarchy/toggles");
    p.powerSupplyDir = dir.filePath("sys/power_supply");
    p.procMeminfo = dir.filePath("proc/meminfo");
    p.procUptime = dir.filePath("proc/uptime");
    p.procCpuinfo = dir.filePath("proc/cpuinfo");
    p.themeCurrentDir = dir.filePath("state/omarchy/current");
    return p;
}

void seedFakeSystem(FakeSystemRunner &runner, const Backend::Paths &paths) {
    write(paths.shellJson, R"({"bar":{"background":"glassy"},"idle":{"screensaver":300,"lock":900}})");
    write(paths.powerSupplyDir + "/BAT1/type", "Battery\n");
    write(paths.powerSupplyDir + "/BAT1/capacity", "84\n");
    write(paths.powerSupplyDir + "/BAT1/status", "Charging\n");
    write(paths.powerSupplyDir + "/ADP1/type", "Mains\n");
    write(paths.powerSupplyDir + "/ADP1/online", "1\n");
    write(paths.procMeminfo, "MemTotal:       16777216 kB\nMemAvailable:    8388608 kB\n");
    write(paths.procUptime, "7320.50 1000.00\n");
    write(paths.procCpuinfo, "processor\t: 0\nmodel name\t: Demo Core CPU\nprocessor\t: 1\n");

    runner.stub("nmcli", {"radio", "wifi"}, "enabled\n");
    runner.stub("nmcli", {"-t", "-f", "DEVICE,TYPE,STATE,CONNECTION", "dev", "status"},
                "wlo1:wifi:connected:Studio\\:5G\nlo:loopback:connected:lo\n");
    runner.stub("nmcli", {"-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "dev", "wifi", "list", "--rescan", "no"},
                "*:Studio\\:5G:78:WPA2\n :GuestNet:45:\n");

    runner.stub("bluetoothctl", {"show"}, "\tName: workstation\n\tPowered: yes\n\tDiscoverable: no\n");
    runner.stub("bluetoothctl", {"devices", "Paired"}, "Device AA:BB:CC:DD:EE:01 Studio Headphones\n");
    runner.stub("bluetoothctl", {"devices", "Connected"}, "Device AA:BB:CC:DD:EE:01 Studio Headphones\n");

    runner.stub("wpctl", {"get-volume", "@DEFAULT_AUDIO_SINK@"}, "Volume: 0.72\n");
    runner.stub("wpctl", {"get-volume", "@DEFAULT_AUDIO_SOURCE@"}, "Volume: 0.50 [MUTED]\n");
    runner.stub("pactl", {"get-default-sink"}, "alsa_speaker\n");
    runner.stub("pactl", {"get-default-source"}, "alsa_mic\n");
    runner.stub("pactl", {"-f", "json", "list", "sinks"},
                R"([{"name":"alsa_speaker","description":"Built-in Speakers"}])");
    runner.stub("pactl", {"-f", "json", "list", "sources"},
                R"([{"name":"alsa_speaker.monitor","description":"Monitor"},{"name":"alsa_mic","description":"Built-in Microphone"}])");

    runner.stub("hyprctl", {"monitors", "all", "-j"},
                R"([{"id":0,"name":"eDP-1","description":"Built-in Panel","width":2560,"height":1600,"refreshRate":120.0,"scale":1.5,"transform":0,"focused":true,"vrr":false,"disabled":false,"mirrorOf":"none"},{"id":1,"name":"HDMI-A-1","description":"Studio Display","width":2560,"height":1440,"refreshRate":144.0,"scale":1.0,"transform":0,"focused":false,"vrr":false,"disabled":false,"mirrorOf":"none"}])");
    runner.stub("brightnessctl", {"-m", "info"}, "intel_backlight,backlight,750,75%,1000\n");
    runner.stub("omarchy", {"display", "text", "size"}, "text size: 13 px\n");
    runner.stub("omarchy", {"toggle", "nightlight", "--status"}, R"({"enabled":true,"temperature":4000})");

    runner.stub("omarchy", {"theme", "current"}, "Tokyo Night\n");
    runner.stub("omarchy", {"theme", "list"}, "Tokyo Night\nCatppuccin\nCatppuccin Latte\n");
    runner.stub("omarchy", {"hyprland", "corners"}, "rounded\n");
    runner.stub("omarchy", {"hyprland", "window", "transparency"}, "glassy\n");
    runner.stub("omarchy-hyprland-animations-off", {}, "", 1);
    runner.stub("omarchy", {"font", "current"}, "JetBrainsMono Nerd Font\n");
    runner.stub("omarchy", {"font", "list"}, "JetBrainsMono Nerd Font\nAptos Mono\n");
    runner.stub("omarchy", {"icons", "current"}, "Original\n");
    runner.stub("omarchy", {"icons", "list"}, "Original\nArcade\n");

    runner.stub("omarchy", {"bar", "position"}, "top\n");
    runner.stub("omarchy", {"bar", "background"}, "glassy\n");
    runner.stub("omarchy", {"dock", "position"}, "bottom\n");
    runner.stub("omarchy", {"dock", "visibility"}, "first-app\n");

    runner.stub("omarchy-shell", {"notifications", "isDnd"}, "off\n");
    runner.stub("powerprofilesctl", {"list"}, "* balanced:\n  performance:\n  power-saver:\n");
    runner.stub("omarchy", {"toggle", "idle", "status"}, R"({"enabled":false})");
    runner.stub("omarchy", {"device", "keyboard", "toprow"}, "mediakeys\n");

    runner.stub("omarchy", {"language"}, "en\n");
    runner.stub("omarchy", {"language", "list"}, "English\ten\tEnglish\nDansk\tda\tDanish\n");
    runner.stub("omarchy", {"region", "formats"}, "default\n");
    runner.stub("timedatectl", {"show", "-p", "Timezone", "-p", "NTP"}, "Timezone=UTC\nNTP=yes\n");

    runner.stub("omarchy", {"default", "browser"}, "chrome\n");
    runner.stub("omarchy", {"default", "terminal"}, "foot\n");
    runner.stub("omarchy", {"default", "editor"}, "plain\n");
    runner.stub("omarchy", {"default", "dictation"}, "superwhisper\n");
    runner.stub("omarchy", {"default", "agent"}, "agy\n");

    runner.stub("omarchy", {"version"}, "4.6.3\n");
    runner.stub("omarchy", {"channel", "current"}, "stable\n");
    runner.stub("hostnamectl", {"--json=short"},
                R"({"Hostname":"omarchy-box","OperatingSystemPrettyName":"Omarchy","KernelRelease":"6.14.0","HardwareVendor":"Acme","HardwareModel":"Workstation 16"})");
    runner.stub("lspci", {}, "00:02.0 VGA compatible controller: Demo GPU (rev 01)\n");
}

} // namespace

class SettingsTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void parsesNmcliEscapedLinesAndNetworks() {
        const QStringList fields = Backend::splitNmcliLine(R"(wlo1:wifi:connected:Office\:5G\\Lab)");
        QCOMPARE(fields, (QStringList{"wlo1", "wifi", "connected", R"(Office:5G\Lab)"}));

        const QVariantList nets = Backend::parseWifiList(
            " :WeakNet:30:WPA2\n*:Home\\:5G:65:WPA2\n :StrongOpen:90:\n :WeakNet:55:WPA2\n");
        QCOMPARE(nets.size(), 3);
        // Active connection sorts first, then strongest signal; duplicate SSIDs dedupe.
        QCOMPARE(nets[0].toMap().value("ssid").toString(), QString("Home:5G"));
        QCOMPARE(nets[0].toMap().value("inUse").toBool(), true);
        QCOMPARE(nets[1].toMap().value("ssid").toString(), QString("StrongOpen"));
        QCOMPARE(nets[1].toMap().value("secured").toBool(), false);
        QCOMPARE(nets[2].toMap().value("ssid").toString(), QString("WeakNet"));
        QCOMPARE(nets[2].toMap().value("signal").toInt(), 55);
    }

    void parsesWpctlVolumeAndAudioDevices() {
        int pct = 0;
        bool muted = false;
        QVERIFY(Backend::parseWpctlVolume("Volume: 0.80\n", &pct, &muted));
        QCOMPARE(pct, 80);
        QCOMPARE(muted, false);
        QVERIFY(Backend::parseWpctlVolume("Volume: 0.45 [MUTED]\n", &pct, &muted));
        QCOMPARE(pct, 45);
        QCOMPARE(muted, true);

        const QString json = R"([
            {"name":"alsa_mic","description":"Internal Mic"},
            {"name":"alsa_speaker.monitor","description":"Monitor of Speaker"}
        ])";
        const QVariantList inputs = Backend::parseAudioDevices(json, "alsa_mic", true);
        QCOMPARE(inputs.size(), 1);
        QCOMPARE(inputs[0].toMap().value("name").toString(), QString("alsa_mic"));
        QCOMPARE(inputs[0].toMap().value("isDefault").toBool(), true);
    }

    void parsesMonitorsJsonAndDisplayModes() {
        const QString extendedJson = R"([
            {"id":1,"name":"HDMI-A-1","description":"Pro Display","width":3840,"height":2160,"refreshRate":143.98,"scale":1.5,"transform":1,"focused":true,"vrr":true,"disabled":false,"mirrorOf":"none"},
            {"id":0,"name":"eDP-2","description":"Laptop Panel","width":1920,"height":1200,"refreshRate":165.0,"scale":1.0,"transform":0,"focused":false,"vrr":false,"disabled":false,"mirrorOf":"none"}
        ])";
        const QVariantList mons = Backend::parseMonitors(extendedJson);
        QCOMPARE(mons.size(), 2);
        // Built-in display is ordered first as Primary (Display 1), external as Secondary (Display 2).
        QCOMPARE(mons[0].toMap().value("name").toString(), QString("eDP-2"));
        QCOMPARE(mons[0].toMap().value("isPrimary").toBool(), true);
        QCOMPARE(mons[0].toMap().value("displayNumber").toInt(), 1);
        QCOMPARE(mons[1].toMap().value("name").toString(), QString("HDMI-A-1"));
        QCOMPARE(mons[1].toMap().value("isPrimary").toBool(), false);
        QCOMPARE(mons[1].toMap().value("displayNumber").toInt(), 2);
        QCOMPARE(mons[1].toMap().value("refreshRate").toInt(), 144);
        QCOMPARE(mons[1].toMap().value("rotation").toInt(), 90);
        QCOMPARE(Backend::inferDisplayMode(mons), QString("extend"));

        // Mirrored state
        const QString mirroredJson = R"([
            {"id":0,"name":"eDP-2","width":1920,"height":1200,"refreshRate":165,"scale":1,"transform":0,"disabled":false,"mirrorOf":"none"},
            {"id":1,"name":"HDMI-A-1","width":1920,"height":1200,"refreshRate":60,"scale":1,"transform":0,"disabled":false,"mirrorOf":"eDP-2"}
        ])";
        const QVariantList mirrored = Backend::parseMonitors(mirroredJson);
        QCOMPARE(mirrored[1].toMap().value("mirrored").toBool(), true);
        QCOMPARE(Backend::inferDisplayMode(mirrored), QString("duplicate"));

        // Single (primary only)
        const QString singleJson = R"([
            {"id":0,"name":"eDP-2","width":1920,"height":1200,"refreshRate":165,"scale":1,"transform":0,"disabled":false,"mirrorOf":"none"},
            {"id":1,"name":"HDMI-A-1","width":2560,"height":1440,"refreshRate":144,"scale":1,"transform":0,"disabled":true,"mirrorOf":"none"}
        ])";
        QCOMPARE(Backend::inferDisplayMode(Backend::parseMonitors(singleJson)), QString("primary"));

        // Second display only
        const QString secondOnlyJson = R"([
            {"id":0,"name":"eDP-2","width":1920,"height":1200,"refreshRate":165,"scale":1,"transform":0,"disabled":true,"mirrorOf":"none"},
            {"id":1,"name":"HDMI-A-1","width":2560,"height":1440,"refreshRate":144,"scale":1,"transform":0,"disabled":false,"mirrorOf":"none"}
        ])";
        QCOMPARE(Backend::inferDisplayMode(Backend::parseMonitors(secondOnlyJson)), QString("secondary"));
    }

    void backendSwitchesDisplayModesCleanly() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();
        QCOMPARE(backend.displayMode(), QString("extend"));

        runner.calls.clear();
        backend.setDisplayMode("duplicate");
        QVERIFY(runner.calls.contains("omarchy hyprland monitor internal mirror on"));

        runner.calls.clear();
        backend.setDisplayMode("primary");
        QVERIFY(runner.calls.contains("omarchy hyprland monitor internal mirror off"));
        QVERIFY(runner.calls.contains("hyprctl keyword monitor HDMI-A-1,disable"));

        runner.calls.clear();
        backend.setDisplayMode("secondary");
        QVERIFY(runner.calls.contains("omarchy hyprland monitor internal off"));

        runner.calls.clear();
        backend.setDisplayMode("extend");
        QVERIFY(runner.calls.contains("omarchy hyprland monitor internal mirror off"));
        QVERIFY(runner.calls.contains("omarchy hyprland monitor internal on"));
    }

    void backendChecksAndLaunchesUpdates() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();
        QCOMPARE(backend.updateChannel(), QString("stable"));
        QCOMPARE(backend.updateState(), QString("idle"));

        // Up-to-date check
        runner.stub("omarchy", {"update", "available"}, "Omarchy is up to date\n", 1);
        runner.stub("checkupdates", {"--nocolor"}, "", 2);
        backend.checkForUpdates();
        QCOMPARE(backend.updateState(), QString("upToDate"));
        QCOMPARE(backend.pendingPackageUpdates(), 0);
        QVERIFY(backend.lastUpdateCheckMs() > 0);

        // Available updates (with Omarchy + system packages, deduplicated)
        runner.stub("omarchy", {"update", "available"}, "omarchy 4.6.3-1 -> 4.6.4-1\n", 0);
        runner.stub("checkupdates", {"--nocolor"},
                    "omarchy 4.6.3-1 -> 4.6.4-1\nlinux 7.3.11-2 -> 7.3.12-1\nmesa 25.1.0-1 -> 25.1.1-1\n", 0);
        backend.checkForUpdates();
        QCOMPARE(backend.updateState(), QString("available"));
        QCOMPARE(backend.omarchyUpdateInfo(), QString("omarchy 4.6.3-1 -> 4.6.4-1"));
        QCOMPARE(backend.pendingPackageUpdates(), 3);
        QCOMPARE(backend.availableUpdates().size(), 3);

        // Launch Omarchy update in floating terminal
        backend.runSystemUpdate();
        QVERIFY(runner.detachedCalls.contains("omarchy-launch-floating-terminal-with-presentation omarchy-update"));
        QCOMPARE(backend.statusKey(), QString("updateLaunched"));
        QCOMPARE(backend.statusIsError(), false);

        // Offline / failure case
        runner.stub("omarchy", {"update", "available"}, "", 2, "Could not check for Omarchy updates");
        runner.stub("checkupdates", {"--nocolor"}, "", 1, "cannot reach mirror");
        backend.checkForUpdates();
        QCOMPARE(backend.updateState(), QString("error"));
        QVERIFY(!backend.updateError().isEmpty());
    }

    void backendRefreshesAllDomainsFromRunnerAndFiles() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();

        QCOMPARE(backend.wifiAvailable(), true);
        QCOMPARE(backend.wifiEnabled(), true);
        QCOMPARE(backend.activeNetworkSummary(), QString("Studio:5G"));
        QCOMPARE(backend.wifiNetworks().size(), 2);

        QCOMPARE(backend.bluetoothAvailable(), true);
        QCOMPARE(backend.bluetoothPowered(), true);
        QCOMPARE(backend.bluetoothDevices().size(), 1);

        QCOMPARE(backend.outputVolume(), 72);
        QCOMPARE(backend.outputMuted(), false);
        QCOMPARE(backend.inputVolume(), 50);
        QCOMPARE(backend.inputMuted(), true);
        QCOMPARE(backend.audioOutputs().size(), 1);
        QCOMPARE(backend.audioInputs().size(), 1);

        QCOMPARE(backend.monitors().size(), 2);
        QCOMPARE(backend.displayMode(), QString("extend"));
        QCOMPARE(backend.brightnessAvailable(), true);
        QCOMPARE(backend.brightness(), 75);
        QCOMPARE(backend.textSize(), 13);
        QCOMPARE(backend.nightLightEnabled(), true);

        QCOMPARE(backend.currentTheme(), QString("Tokyo Night"));
        QCOMPARE(backend.availableThemes().size(), 3);
        QCOMPARE(backend.windowCorners(), QString("rounded"));
        QCOMPARE(backend.windowTransparency(), QString("glassy"));
        QCOMPARE(backend.animationsEnabled(), true);

        QCOMPARE(backend.barVisible(), true);
        QCOMPARE(backend.barPosition(), QString("top"));
        QCOMPARE(backend.dockVisibility(), QString("first-app"));

        QCOMPARE(backend.hasBattery(), true);
        QCOMPARE(backend.batteryPercent(), 84);
        QCOMPARE(backend.onAcPower(), true);
        QCOMPARE(backend.powerProfile(), QString("balanced"));
        QCOMPARE(backend.idleScreensaverSeconds(), 300);
        QCOMPARE(backend.idleLockSeconds(), 900);

        QCOMPARE(backend.currentLanguage(), QString("en"));
        QCOMPARE(backend.availableLanguages().size(), 2);
        QCOMPARE(backend.timezone(), QString("UTC"));
        QCOMPARE(backend.ntpEnabled(), true);

        QCOMPARE(backend.defaultBrowser(), QString("chrome"));
        QCOMPARE(backend.defaultTerminal(), QString("foot"));
        QCOMPARE(backend.hostName(), QString("omarchy-box"));
        QCOMPARE(backend.omarchyVersion(), QString("4.6.3"));
        QCOMPARE(backend.cpuModel(), QString("Demo Core CPU"));
        QCOMPARE(backend.cpuCores(), 2);
        QCOMPARE(backend.gpuModel(), QString("Demo GPU"));
    }

    void backendMutationsInvokeCommandsAndReportErrors() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();
        runner.calls.clear();

        backend.setWifiEnabled(false);
        QVERIFY(runner.calls.contains("nmcli radio wifi off"));
        QCOMPARE(backend.statusKey(), QString("wifiOff"));
        QCOMPARE(backend.statusIsError(), false);

        backend.setBarVisible(false);
        // `omarchy toggle bar on` hides the bar.
        QVERIFY(runner.calls.contains("omarchy toggle bar on"));

        backend.setOutputVolume(40);
        QVERIFY(runner.calls.contains("wpctl set-volume @DEFAULT_AUDIO_SINK@ 40%"));

        // Errors are surfaced cleanly rather than silently swallowed.
        runner.stub("omarchy", {"theme", "set", "Missing"}, "", 1, "theme not found");
        backend.setTheme("Missing");
        QCOMPARE(backend.statusIsError(), true);
        QCOMPARE(backend.statusKey(), QString("actionFailed"));
        QCOMPARE(backend.statusDetail(), QString("theme not found"));

        backend.dismissStatus();
        QCOMPARE(backend.statusKey(), QString());
    }

    void backendWritesIdleTimersAtomicallyPreservingOtherShellConfig() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        write(paths.shellJson, R"({"bar":{"position":"bottom"},"idle":{"screensaver":300,"lock":600}})");

        Backend backend(&runner, paths, false);
        backend.setIdleTimers(120, 1800);

        QCOMPARE(backend.idleScreensaverSeconds(), 120);
        QCOMPARE(backend.idleLockSeconds(), 1800);

        QFile f(paths.shellJson);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        QCOMPARE(root.value("bar").toObject().value("position").toString(), QString("bottom"));
        QCOMPARE(root.value("idle").toObject().value("screensaver").toInt(), 120);
        QCOMPARE(root.value("idle").toObject().value("lock").toInt(), 1800);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Settings").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsNavigatesSearchesAndToggles() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);
        Backend backend(&runner, paths, false);
        backend.refreshAll();

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *pageTitle = item(window->contentItem(), "pageTitle");
        QVERIFY(pageTitle);
        QCOMPARE(pageTitle->property("text").toString(), QString("Wi-Fi & Network"));

        // Down moves to Bluetooth, Up returns to Wi-Fi & Network.
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(pageTitle->property("text").toString(), QString("Bluetooth"));
        QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(pageTitle->property("text").toString(), QString("Wi-Fi & Network"));

        // Search focuses the input and filters categories without triggering single-key shortcuts.
        QTest::keyClick(window, '/');
        auto *search = item(window->contentItem(), "searchInput");
        QVERIFY(search);
        QVERIFY(search->hasActiveFocus());
        for (const char ch : QByteArray("battery"))
            QTest::keyClick(window, ch);
        QCOMPARE(pageTitle->property("text").toString(), QString("Power & Battery"));

        // Escape clears search and restores full navigation.
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(search->property("text").toString(), QString());

        // Help overlay opens on ? and closes on Escape.
        auto *help = window->findChild<QObject *>("help");
        QVERIFY(help);
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(SettingsTests)
#include "settings_tests.moc"
