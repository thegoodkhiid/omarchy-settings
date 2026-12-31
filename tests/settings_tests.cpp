#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "avatarprovider.h"
#include "backend.h"
#include "filepicker.h"
#include "qrprovider.h"
#include "speedtest.h"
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
    QSet<QString> executables{"nmcli", "bluetoothctl", "wpctl", "pactl", "hyprctl", "bash",
                              "brightnessctl", "powerprofilesctl", "omarchy", "omarchy-shell",
                              "omarchy-hyprland-animations-off", "timedatectl", "hostnamectl", "lspci",
                              "checkupdates", "omarchy-launch-floating-terminal-with-presentation",
                              "gtk-launch", "pkexec", "lsblk", "ps", "kill", "udisksctl", "efibootmgr"};
    QHash<QString, Result> responses;
    QStringList calls;
    QList<QPair<QString, QByteArray>> stdinCalls;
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
        runWithInput(program, args, {}, std::move(callback), 0, false);
    }

    void runWithInput(const QString &program, const QStringList &args, const QByteArray &stdinData,
                      Callback callback, int, bool) override {
        const QString key = keyFor(program, args);
        calls << key;
        if (!stdinData.isEmpty())
            stdinCalls << qMakePair(key, stdinData);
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

class FakeFilePicker : public FilePicker {
public:
    QString nextPath;
    QString nextError;
    QString lastTitle;

    void openImage(const QString &title, Callback callback) override {
        lastTitle = title;
        if (callback)
            callback(nextPath, nextError);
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
    p.userBackgroundsDir = dir.filePath("config/omarchy/backgrounds");
    p.wallpaperStateJson = dir.filePath("state/omarchy/settings-wallpaper.json");
    p.scaledWallpaperOutput = dir.filePath("state/omarchy/settings-wallpaper-scaled.png");
    p.userAppsDir = dir.filePath("local/share/applications");
    p.systemAppsDir = dir.filePath("usr/share/applications");
    p.etcPasswd = dir.filePath("etc/passwd");
    p.etcGroup = dir.filePath("etc/group");
    p.userFaceFile = dir.filePath("home/face.png");
    p.hyprBindingsLua = dir.filePath("config/hypr/bindings.lua");
    p.procLoadavg = dir.filePath("proc/loadavg");
    p.userThemesDir = dir.filePath("config/omarchy/themes");
    p.stockThemesDir = dir.filePath("usr/share/omarchy/themes");
    return p;
}

void seedFakeSystem(FakeSystemRunner &runner, const Backend::Paths &paths) {
    write(paths.shellJson, R"({"bar":{"background":"glassy"},"idle":{"screensaver":300,"lock":900}})");
    write(paths.powerSupplyDir + "/BAT1/type", "Battery\n");
    write(paths.powerSupplyDir + "/BAT1/capacity", "84\n");
    write(paths.powerSupplyDir + "/BAT1/status", "Charging\n");
    write(paths.powerSupplyDir + "/ADP1/type", "Mains\n");
    write(paths.powerSupplyDir + "/ADP1/online", "1\n");
    write(paths.procMeminfo, "MemTotal:       16777216 kB\nMemAvailable:    8388608 kB\nSwapTotal:       4194304 kB\nSwapFree:        3145728 kB\n");
    write(paths.procLoadavg, "1.25 0.90 0.72 2/500 1234\n");
    write(paths.procUptime, "7320.50 1000.00\n");
    write(paths.procCpuinfo, "processor\t: 0\nmodel name\t: Demo Core CPU\nprocessor\t: 1\n");

    runner.stub("nmcli", {"radio", "wifi"}, "enabled\n");
    runner.stub("nmcli", {"-t", "-f", "DEVICE,TYPE,STATE,CONNECTION", "dev", "status"},
                "wlo1:wifi:connected:Studio\\:5G\nlo:loopback:connected:lo\n");
    runner.stub("nmcli", {"-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "dev", "wifi", "list", "--rescan", "no"},
                "*:Studio\\:5G:78:WPA2\n :GuestNet:45:\n");
    runner.stub("nmcli", {"-t", "-f", "GENERAL.DEVICE,GENERAL.HWADDR,IP4.ADDRESS", "dev", "show"},
                "GENERAL.DEVICE:wlo1\nGENERAL.HWADDR:AA\\:BB\\:CC\\:DD\\:EE\\:FF\nIP4.ADDRESS[1]:192.168.1.42/24\n");
    runner.stub("nmcli", {"-t", "-f", "NAME,TYPE", "con", "show"},
                "Studio\\:5G:802-11-wireless\nHomeSaved:802-11-wireless\nlo:loopback\n");
    runner.stub("omarchy", {"dns"}, "Cloudflare\n");
    runner.stub("omarchy", {"network", "band"}, "band\t5\navailable\t2.4 5\nselected\t5\n");

    runner.stub("bluetoothctl", {"show"}, "\tName: workstation\n\tPowered: yes\n\tDiscoverable: no\n");
    runner.stub("bluetoothctl", {"devices", "Paired"}, "Device AA:BB:CC:DD:EE:01 Studio Headphones\n");
    runner.stub("bluetoothctl", {"devices", "Connected"}, "Device AA:BB:CC:DD:EE:01 Studio Headphones\n");
    runner.stub("bluetoothctl", {"devices"},
                "Device AA:BB:CC:DD:EE:01 Studio Headphones\nDevice AA:BB:CC:DD:EE:02 MX Master 3S\n");

    runner.stub("wpctl", {"get-volume", "@DEFAULT_AUDIO_SINK@"}, "Volume: 0.72\n");
    runner.stub("wpctl", {"get-volume", "@DEFAULT_AUDIO_SOURCE@"}, "Volume: 0.50 [MUTED]\n");
    runner.stub("pactl", {"get-default-sink"}, "alsa_speaker\n");
    runner.stub("pactl", {"get-default-source"}, "alsa_mic\n");
    runner.stub("pactl", {"-f", "json", "list", "sinks"},
                R"([{"name":"alsa_speaker","description":"Built-in Speakers"}])");
    runner.stub("pactl", {"-f", "json", "list", "sources"},
                R"([{"name":"alsa_speaker.monitor","description":"Monitor"},{"name":"alsa_mic","description":"Built-in Microphone"}])");

    runner.stub("hyprctl", {"monitors", "all", "-j"},
                R"([{"id":0,"name":"eDP-1","description":"Built-in Panel","width":2560,"height":1600,"refreshRate":120.0,"scale":1.5,"transform":0,"focused":true,"vrr":false,"disabled":false,"mirrorOf":"none","availableModes":["2560x1600@120.00Hz","2560x1600@60.00Hz"]},{"id":1,"name":"HDMI-A-1","description":"Studio Display","width":2560,"height":1440,"refreshRate":144.0,"scale":1.0,"transform":0,"focused":false,"vrr":false,"disabled":false,"mirrorOf":"none","availableModes":["2560x1440@144.00Hz","2560x1440@60.00Hz"],"hardwareDetails":{"vrrCapable":true,"hdr":true}}])");
    runner.stub("hyprctl", {"-j", "getoption", "misc:vrr"}, R"({"int":2})");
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
    runner.stub("hyprctl", {"-j", "getoption", "input:sensitivity"}, R"({"float":0.25})");
    runner.stub("hyprctl", {"-j", "getoption", "input:accel_profile"}, R"({"str":"flat"})");
    runner.stub("hyprctl", {"-j", "getoption", "input:scroll_factor"}, R"({"float":1.4})");
    runner.stub("hyprctl", {"-j", "getoption", "input:natural_scroll"}, R"({"bool":false})");
    runner.stub("hyprctl", {"-j", "getoption", "input:left_handed"}, R"({"bool":false})");
    runner.stub("hyprctl", {"-j", "getoption", "input:touchpad:scroll_factor"}, R"({"float":0.6})");
    runner.stub("hyprctl", {"-j", "getoption", "input:touchpad:natural_scroll"}, R"({"bool":true})");
    runner.stub("hyprctl", {"-j", "getoption", "input:touchpad:tap-to-click"}, R"({"bool":true})");
    runner.stub("hyprctl", {"-j", "getoption", "input:touchpad:disable_while_typing"}, R"({"bool":false})");
    runner.stub("hyprctl", {"-j", "getoption", "input:kb_layout"}, R"({"str":"gb"})");
    runner.stub("hyprctl", {"-j", "getoption", "input:kb_variant"}, R"({"str":""})");
    runner.stub("hyprctl", {"-j", "getoption", "input:repeat_rate"}, R"({"int":45})");
    runner.stub("hyprctl", {"-j", "getoption", "input:repeat_delay"}, R"({"int":225})");
    runner.stub("omarchy", {"menu", "keybindings", "--print"},
                "SUPER + K → Keybindings\nSUPER + RETURN → Terminal\n");

    runner.stub("omarchy", {"hyprland", "workspace", "layout", "default"}, "scrolling\n");
    runner.stub("hyprctl", {"-j", "getoption", "general:gaps_in"}, R"({"css":"6 6 6 6"})");
    runner.stub("hyprctl", {"-j", "getoption", "general:gaps_out"}, R"({"css":"12 12 12 12"})");
    runner.stub("hyprctl", {"-j", "getoption", "general:border_size"}, R"({"int":3})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:rounding"}, R"({"int":8})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:active_opacity"}, R"({"float":0.95})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:inactive_opacity"}, R"({"float":0.85})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:dim_inactive"}, R"({"bool":true})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:blur:enabled"}, R"({"bool":true})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:blur:size"}, R"({"int":10})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:blur:passes"}, R"({"int":2})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:shadow:enabled"}, R"({"bool":true})");
    runner.stub("hyprctl", {"-j", "getoption", "decoration:shadow:range"}, R"({"int":20})");

    runner.stub("lsblk", {"-J", "-b", "-o", "NAME,SIZE,TYPE,FSTYPE,MOUNTPOINT,MODEL,RM,TRAN"},
                R"({"blockdevices":[{"name":"nvme0n1","size":500000000000,"type":"disk","model":"Demo NVMe","rm":false,"tran":"nvme","children":[{"name":"nvme0n1p1","size":500000000000,"type":"part","fstype":"btrfs","mountpoint":"/"}]},{"name":"sda","size":64000000000,"type":"disk","model":"USB Stick","rm":true,"tran":"usb","children":[{"name":"sda1","size":64000000000,"type":"part","fstype":"exfat","mountpoint":null}]}]})");
    runner.stub("ps", {"-eo", "pid,pcpu,pmem,comm", "--no-headers", "--sort=-pcpu"},
                "  101  12.4  2.1 Hyprland\n  202   4.2  5.8 firefox\n");
    runner.stub("ps", {"-eo", "pid,pcpu,pmem,comm", "--no-headers", "--sort=-pmem"},
                "  202   4.2  5.8 firefox\n  101  12.4  2.1 Hyprland\n");

    runner.stub("omarchy", {"language"}, "en\n");
    runner.stub("omarchy", {"language", "list"}, "English\ten\tEnglish\nDansk\tda\tDanish\n");
    runner.stub("omarchy", {"region", "formats"}, "default\n");
    runner.stub("omarchy", {"region", "formats", "list"},
                "en-US\tEnglish (United States)\t11/18/2026 02:30 PM\nen-GB\tEnglish (United Kingdom)\t18/11/26 14:30\n");
    runner.stub("timedatectl", {"show", "-p", "Timezone", "-p", "NTP"}, "Timezone=UTC\nNTP=yes\n");
    runner.stub("timedatectl", {"list-timezones"}, "UTC\nAmerica/New_York\nEurope/London\n");

    runner.stub("omarchy", {"default", "browser"}, "chrome\n");
    runner.stub("omarchy", {"default", "terminal"}, "foot\n");
    runner.stub("omarchy", {"default", "editor"}, "plain\n");
    runner.stub("omarchy", {"default", "dictation"}, "superwhisper\n");
    runner.stub("omarchy", {"default", "agent"}, "agy\n");
    runner.stub("omarchy", {"plugin", "list", "--json"},
                R"([{"id":"omarchy.clock","name":"Clock","kinds":["bar-widget"],"enabled":true,"active":true,"canDisable":true,"firstParty":true,"clonedFrom":""},{"id":"user.demo","name":"Demo Widget","kinds":["bar-widget","service"],"enabled":true,"active":false,"canDisable":true,"firstParty":false,"clonedFrom":""}])");

    write(paths.etcPasswd, "root:x:0:0:root:/root:/bin/bash\nalex:x:1000:1000:Alex Demo,,,:/home/alex:/usr/bin/bash\nguest:x:1001:1001:Guest User:/home/guest:/usr/bin/bash\n");
    write(paths.etcGroup, "wheel:x:998:alex\n");
    write(paths.systemAppsDir + "/firefox.desktop",
          "[Desktop Entry]\nType=Application\nName=Firefox\nComment=Web Browser\nExec=firefox %u\n");
    write(paths.userAppsDir + "/hey.desktop",
          "[Desktop Entry]\nType=Application\nName=HEY\nComment=Email\nExec=omarchy-launch-webapp https://app.hey.com\n");
    write(paths.systemAppsDir + "/hidden.desktop",
          "[Desktop Entry]\nType=Application\nName=Hidden\nNoDisplay=true\nExec=true\n");

    runner.stub("omarchy", {"version"}, "4.6.3\n");
    runner.stub("omarchy", {"channel", "current"}, "stable\n");
    runner.stub("efibootmgr", {},
                "BootCurrent: 0001\nBoot0000* Windows Boot Manager\tHD(1,GPT,abc)/\\EFI\\Microsoft\\Boot\\bootmgfw.efi\nBoot0001* Omarchy Boot\n");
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
        QVERIFY(runner.calls.contains(
            "hyprctl eval hl.monitor({ output = \"HDMI-A-1\", disabled = true })"));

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

        // Channel switch & firmware update launch in floating terminal
        backend.setUpdateChannel("rc");
        QVERIFY(runner.detachedCalls.contains(
            "omarchy-launch-floating-terminal-with-presentation omarchy-channel-set rc"));
        QCOMPARE(backend.statusKey(), QString("channelSwitchLaunched"));

        backend.updateFirmware();
        QVERIFY(runner.detachedCalls.contains(
            "omarchy-launch-floating-terminal-with-presentation omarchy-update-firmware"));

        // Windows Boot Manager detection, Reboot to Windows, and Reboot to BIOS
        QCOMPARE(backend.hasWindowsBootEntry(), true);
        QCOMPARE(backend.windowsBootNum(), QString("0000"));
        runner.calls.clear();
        backend.rebootToWindows();
        QVERIFY(runner.calls.contains("pkexec efibootmgr --bootnext 0000"));
        QVERIFY(runner.calls.contains("omarchy system reboot"));

        runner.calls.clear();
        backend.systemAction("firmware");
        QVERIFY(runner.calls.contains("omarchy system firmware"));

        // Offline / failure case
        runner.stub("omarchy", {"update", "available"}, "", 2, "Could not check for Omarchy updates");
        runner.stub("checkupdates", {"--nocolor"}, "", 1, "cannot reach mirror");
        backend.checkForUpdates();
        QCOMPARE(backend.updateState(), QString("error"));
        QVERIFY(!backend.updateError().isEmpty());
    }

    void wallpaperScalingPickerAndPreview() {
        // Pure composition helper produces expected pixels for Fit, Center, Stretch, Tile.
        QImage src(20, 20, QImage::Format_RGB32);
        src.fill(QColor("#ff0000"));
        const QColor bg("#101010");

        const QImage fit = Backend::composeScaledWallpaper(src, QSize(100, 40), "fit", bg);
        QCOMPARE(fit.size(), QSize(100, 40));
        QCOMPARE(fit.pixelColor(50, 20), QColor("#ff0000"));
        QCOMPARE(fit.pixelColor(2, 20), bg);

        const QImage center = Backend::composeScaledWallpaper(src, QSize(100, 40), "center", bg);
        QCOMPARE(center.pixelColor(50, 20), QColor("#ff0000"));
        QCOMPARE(center.pixelColor(10, 20), bg);

        const QImage stretch = Backend::composeScaledWallpaper(src, QSize(100, 40), "stretch", bg);
        QCOMPARE(stretch.pixelColor(2, 2), QColor("#ff0000"));

        const QImage tile = Backend::composeScaledWallpaper(src, QSize(100, 40), "tile", bg);
        QCOMPARE(tile.pixelColor(95, 35), QColor("#ff0000"));

        // Backend discovers theme wallpapers, opens picker, and scales off-thread cleanly.
        QTemporaryDir dir;
        FakeSystemRunner runner;
        FakeFilePicker picker;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        const QString bgDir = paths.themeCurrentDir + "/theme/backgrounds";
        QVERIFY(QDir().mkpath(bgDir));
        const QString img1 = bgDir + "/1-sample.png";
        const QString img2 = bgDir + "/2-other.png";
        QVERIFY(src.save(img1, "PNG"));
        QVERIFY(src.save(img2, "PNG"));
        QVERIFY(QFile::link(img1, paths.themeCurrentDir + "/background"));

        Backend backend(&runner, paths, false, nullptr, &picker);
        backend.refreshAll();
        QCOMPARE(backend.currentWallpaperName(), QString("1-sample.png"));
        QCOMPARE(backend.availableWallpapers().size(), 2);
        QCOMPARE(backend.wallpaperScaling(), QString("fill"));

        // Picking a new wallpaper via the portal file picker applies it.
        picker.nextPath = img2;
        runner.calls.clear();
        backend.chooseWallpaperFile("Choose Wallpaper");
        QCOMPARE(picker.lastTitle, QString("Choose Wallpaper"));
        QCOMPARE(backend.currentWallpaperName(), QString("2-other.png"));
        QVERIFY(runner.calls.contains("omarchy theme bg set " + QFileInfo(img2).canonicalFilePath()));

        // Switching scaling to Fit composes a scaled PNG off the GUI thread and applies it.
        runner.calls.clear();
        backend.setWallpaperScaling("fit");
        QTRY_VERIFY(runner.calls.contains("omarchy theme bg set " + paths.scaledWallpaperOutput));
        QVERIFY(QFileInfo::exists(paths.scaledWallpaperOutput));
        QCOMPARE(backend.wallpaperScaling(), QString("fit"));
    }

    void appsAndPluginsManagement() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();

        // Hidden desktop entry skipped; system app and user webapp discovered.
        QCOMPARE(backend.installedApps().size(), 2);
        QCOMPARE(backend.installedApps()[0].toMap().value("name").toString(), QString("Firefox"));
        QCOMPARE(backend.installedApps()[1].toMap().value("name").toString(), QString("HEY"));
        QCOMPARE(backend.installedApps()[1].toMap().value("kind").toString(), QString("webapp"));

        // Plugins parsed with third-party sorted before built-in.
        QCOMPARE(backend.shellPlugins().size(), 2);
        QCOMPARE(backend.shellPlugins()[0].toMap().value("id").toString(), QString("user.demo"));
        QCOMPARE(backend.shellPlugins()[0].toMap().value("firstParty").toBool(), false);
        QCOMPARE(backend.shellPlugins()[1].toMap().value("id").toString(), QString("omarchy.clock"));

        // Launch app, toggle plugin, install/update/remove/clone plugin.
        backend.launchApp("firefox");
        QVERIFY(runner.detachedCalls.contains("gtk-launch firefox"));

        runner.calls.clear();
        backend.setPluginEnabled("user.demo", false);
        QVERIFY(runner.calls.contains("omarchy plugin disable user.demo"));

        backend.installPluginFromGit("not-a-url");
        QCOMPARE(backend.statusKey(), QString("invalidPluginUrl"));
        QCOMPARE(backend.statusIsError(), true);

        runner.calls.clear();
        backend.installPluginFromGit("https://github.com/example/plugin");
        QVERIFY(runner.calls.contains("omarchy plugin add https://github.com/example/plugin --enable --yes"));

        backend.updatePlugin("user.demo");
        QVERIFY(runner.calls.contains("omarchy plugin update user.demo --yes"));

        backend.clonePlugin("omarchy.clock");
        QVERIFY(runner.calls.contains("omarchy plugin clone omarchy.clock"));

        backend.removePlugin("user.demo");
        QVERIFY(runner.calls.contains("omarchy plugin remove user.demo --yes"));

        backend.removeUserApp("hey", "webapp", "HEY");
        QVERIFY(runner.calls.contains("omarchy webapp remove HEY"));
    }

    void usersProfileAvatarAndPassword() {
        // Circular avatar masks corners transparent and keeps center opaque.
        QImage src(60, 40, QImage::Format_RGB32);
        src.fill(QColor("#3366cc"));
        const QImage circ = AvatarImageProvider::renderCircularAvatar(src, 64);
        QCOMPARE(circ.size(), QSize(64, 64));
        QCOMPARE(circ.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(circ.pixelColor(32, 32), QColor("#3366cc"));

        QTemporaryDir dir;
        FakeSystemRunner runner;
        FakeFilePicker picker;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        // Parse users with wheel admin role and UID filtering.
        const QVariantList parsed = Backend::parseUsersFromPasswd(
            "root:x:0:0:root:/root:/bin/bash\nalex:x:1000:1000:Alex Demo,,,:/home/alex:/usr/bin/bash\nguest:x:1001:1001:Guest:/home/guest:/usr/bin/bash\n",
            "wheel:x:998:alex\n", "alex", 1);
        QCOMPARE(parsed.size(), 2);
        QCOMPARE(parsed[0].toMap().value("username").toString(), QString("alex"));
        QCOMPARE(parsed[0].toMap().value("fullName").toString(), QString("Alex Demo"));
        QCOMPARE(parsed[0].toMap().value("isAdmin").toBool(), true);
        QCOMPARE(parsed[0].toMap().value("isCurrent").toBool(), true);
        QCOMPARE(parsed[1].toMap().value("isAdmin").toBool(), false);

        AvatarImageProvider avatarProvider;
        Backend backend(&runner, paths, false, nullptr, &picker);
        backend.setAvatarProvider(&avatarProvider);
        backend.refreshAll();

        // Update profile picture via portal picker -> saved atomically to userFaceFile.
        const QString photoPath = dir.filePath("photo.png");
        QVERIFY(src.save(photoPath, "PNG"));
        picker.nextPath = photoPath;
        backend.chooseUserAvatar("Choose Profile Picture");
        QTRY_COMPARE(backend.hasUserAvatar(), true);
        QVERIFY(QFileInfo::exists(paths.userFaceFile));
        QCOMPARE(backend.statusKey(), QString("avatarUpdated"));

        backend.removeUserAvatar();
        QCOMPARE(backend.hasUserAvatar(), false);
        QVERIFY(!QFileInfo::exists(paths.userFaceFile));

        // Password change passes credentials strictly via stdin pipe, never argv.
        runner.calls.clear();
        runner.stdinCalls.clear();
        backend.changeUserPassword("guest", "s3cret!");
        QVERIFY(runner.calls.contains("pkexec chpasswd"));
        QCOMPARE(runner.stdinCalls.size(), 1);
        QCOMPARE(runner.stdinCalls.first().second, QByteArray("guest:s3cret!\n"));
        QCOMPARE(backend.statusKey(), QString("passwordChanged"));

        // Creating a user invokes a single pkexec elevation for useradd + chpasswd with password on stdin.
        runner.calls.clear();
        runner.stdinCalls.clear();
        backend.createUserAccount("newuser", "New Person", true, "initpass");
        QVERIFY(runner.calls.contains("pkexec sh -c useradd \"$@\" && chpasswd _ -m -c New Person -G wheel newuser"));
        QCOMPARE(runner.stdinCalls.size(), 1);
        QCOMPARE(runner.stdinCalls.first().second, QByteArray("newuser:initpass\n"));

        // Safety guard: never delete the currently signed-in user.
        backend.deleteUserAccount(backend.userName(), true);
        QCOMPARE(backend.statusKey(), QString("cannotDeleteCurrentUser"));
        QCOMPARE(backend.statusIsError(), true);

        // Security terminal launcher works cleanly.
        backend.launchSecuritySetup("fingerprint");
        QVERIFY(runner.detachedCalls.contains(
            "omarchy-launch-floating-terminal-with-presentation omarchy-setup-security-fingerprint"));
    }

    void mouseAndTouchpadSettingsPersistAndApplyLive() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();

        QCOMPARE(backend.pointerSensitivity(), 0.25);
        QCOMPARE(backend.accelProfile(), QString("flat"));
        QCOMPARE(backend.mouseScrollFactor(), 1.4);
        QCOMPARE(backend.touchpadScrollFactor(), 0.6);
        QCOMPARE(backend.touchpadNaturalScroll(), true);
        QCOMPARE(backend.touchpadDisableWhileTyping(), false);

        runner.calls.clear();
        backend.setPointerSensitivity(0.5);
        QVERIFY(runner.calls.contains("hyprctl eval hl.config({ input = { sensitivity = 0.50 } })"));

        backend.setAccelProfile("adaptive");
        QVERIFY(runner.calls.contains("hyprctl eval hl.config({ input = { accel_profile = \"adaptive\" } })"));

        backend.setMouseScrollFactor(1.8);
        QVERIFY(runner.calls.contains("hyprctl eval hl.config({ input = { scroll_factor = 1.80 } })"));

        backend.setTouchpadScrollFactor(0.9);
        QVERIFY(runner.calls.contains(
            "hyprctl eval hl.config({ input = { touchpad = { scroll_factor = 0.90 } } })"));

        backend.setTouchpadTapToClick(false);
        QVERIFY(runner.calls.contains(
            "hyprctl eval hl.config({ input = { touchpad = { tap_to_click = false } } })"));

        // Persisted Lua toggle file survives Hyprland reloads without touching input.lua.
        const QString luaPath = paths.togglesDir + "/hypr/settings-input.lua";
        QFile f(luaPath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString lua = QString::fromUtf8(f.readAll());
        QVERIFY(lua.contains("sensitivity = 0.50"));
        QVERIFY(lua.contains("accel_profile = \"adaptive\""));
        QVERIFY(lua.contains("scroll_factor = 1.80"));
        QVERIFY(lua.contains("scroll_factor = 0.90"));
        QVERIFY(lua.contains("tap_to_click = false"));

        // Reset restores pointer defaults and removes settings-input.lua without wiping keyboard overrides.
        backend.setKeyboardLayout("us,dk", "intl");
        const QString kbLuaPath = paths.togglesDir + "/hypr/settings-keyboard.lua";
        QVERIFY(QFileInfo::exists(kbLuaPath));

        runner.stub("hyprctl", {"-j", "getoption", "input:sensitivity"}, R"({"float":0.0})");
        runner.stub("hyprctl", {"-j", "getoption", "input:scroll_factor"}, R"({"float":1.0})");
        runner.stub("hyprctl", {"-j", "getoption", "input:touchpad:scroll_factor"}, R"({"float":0.4})");
        runner.calls.clear();
        backend.resetPointerSettings();
        QVERIFY(!QFileInfo::exists(luaPath));
        QVERIFY(QFileInfo::exists(kbLuaPath));
        QFile kbf(kbLuaPath);
        QVERIFY(kbf.open(QIODevice::ReadOnly));
        const QString kbLua = QString::fromUtf8(kbf.readAll());
        QVERIFY(kbLua.contains("kb_layout = \"us,dk\""));
        QVERIFY(kbLua.contains("kb_variant = \"intl\""));
        QCOMPARE(backend.pointerSensitivity(), 0.0);
        QCOMPARE(backend.mouseScrollFactor(), 1.0);
        QCOMPARE(backend.touchpadScrollFactor(), 0.4);
        QVERIFY(runner.calls.contains(
            "hyprctl eval hl.config({ input = { sensitivity = 0.00, accel_profile = \"adaptive\", "
            "scroll_factor = 1.00, natural_scroll = false, left_handed = false, touchpad = { "
            "scroll_factor = 0.40, natural_scroll = false, tap_to_click = true, "
            "disable_while_typing = true } } })"));
    }

    void startupLazyLoadsAndNetworkReadsDnsAndBand() {
        QCOMPARE(Backend::parseWifiBandStatus("band\t5\navailable\t2.4 5\nselected\t5\n"), QString("5"));
        QCOMPARE(Backend::parseWifiBandStatus("band\t2.4\navailable\t2.4\nselected\tauto\n"), QString("auto"));
        QCOMPARE(Backend::parseWifiBandStatus("6\n"), QString("6"));
        QCOMPARE(Backend::parseWifiBandStatus(""), QString("auto"));

        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshStartup();

        // Startup loads sidebar identity + initial Network page, not heavy inactive pages.
        QCOMPARE(backend.omarchyVersion(), QString("4.6.3"));
        QCOMPARE(backend.dnsMode(), QString("Cloudflare"));
        QCOMPARE(backend.wifiBand(), QString("5"));
        QCOMPARE(backend.wifiNetworks().size(), 2);
        QVERIFY(!runner.calls.contains("bluetoothctl show"));
        QVERIFY(!runner.calls.contains("pactl -f json list sinks"));
        QVERIFY(!runner.calls.contains("hyprctl monitors all -j"));

        // ensureSectionLoaded loads a section once, then skips duplicate refreshes.
        runner.calls.clear();
        backend.ensureSectionLoaded("bluetooth");
        QVERIFY(runner.calls.contains("bluetoothctl show"));
        runner.calls.clear();
        backend.ensureSectionLoaded("bluetooth");
        QVERIFY(runner.calls.isEmpty());

        // Slider mutations do not trigger redundant full-section re-queries.
        runner.calls.clear();
        backend.setOutputVolume(55);
        QCOMPARE(runner.calls, (QStringList{"wpctl set-volume @DEFAULT_AUDIO_SINK@ 55%"}));

        runner.calls.clear();
        backend.setBrightness(60);
        QCOMPARE(runner.calls, (QStringList{"brightnessctl set 60%"}));

        // Changing window corners in Appearance also refreshes Windows when already loaded.
        backend.ensureSectionLoaded("windows");
        runner.calls.clear();
        backend.setWindowCorners("sharp");
        QVERIFY(runner.calls.contains("omarchy hyprland corners sharp"));
        QVERIFY(runner.calls.contains("hyprctl -j getoption decoration:rounding"));
    }

    void statusBarClockFormatsAndRegionTimezone() {
        QCOMPARE(Backend::isClockFormat12Hour("dddd HH:mm"), false);
        QCOMPARE(Backend::isClockFormat12Hour("dddd h:mm AP"), true);
        QCOMPARE(Backend::isClockFormat12Hour("d MMMM 'W'ww yyyy"), false);
        QCOMPARE(Backend::clockFormatHasSeconds("dddd HH:mm"), false);
        QCOMPARE(Backend::clockFormatHasSeconds("dddd HH:mm:ss"), true);
        QCOMPARE(Backend::clockFormatHasSeconds("'Sat' HH:mm"), false);

        QCOMPARE(Backend::convertClockFormat12Hour("dddd HH:mm", true), QString("dddd h:mm AP"));
        QCOMPARE(Backend::convertClockFormat12Hour("dddd HH:mm:ss", true), QString("dddd h:mm:ss AP"));
        QCOMPARE(Backend::convertClockFormat12Hour("dddd h:mm AP", false), QString("dddd HH:mm"));
        QCOMPARE(Backend::convertClockFormat12Hour("dddd h:mm:ss AP", false), QString("dddd HH:mm:ss"));
        QCOMPARE(Backend::convertClockFormatSeconds("dddd HH:mm", true), QString("dddd HH:mm:ss"));
        QCOMPARE(Backend::convertClockFormatSeconds("dddd h:mm AP", true), QString("dddd h:mm:ss AP"));
        QCOMPARE(Backend::convertClockFormatSeconds("dddd h:mm:ss AP", false), QString("dddd h:mm AP"));

        const QDateTime sample(QDate(2026, 1, 7), QTime(14, 5, 9));
        QVERIFY(Backend::formatClockPreview("'W'ww", sample).contains("W02"));

        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);
        write(paths.shellJson,
              R"({"bar":{"layout":{"centerEnd":[{"id":"promaa.clock","format":"dddd HH:mm","verticalFormat":"HH\n—\nmm"}]}},"idle":{"lock":600,"screensaver":300}})");

        Backend backend(&runner, paths, false);
        backend.refreshAll();
        QCOMPARE(backend.clockFormat(), QString("dddd HH:mm"));
        QCOMPARE(backend.clockUse12Hour(), false);
        QCOMPARE(backend.clockShowSeconds(), false);

        // Switching to 12-hour and enabling seconds updates shell.json atomically while preserving other keys.
        backend.setClockUse12Hour(true);
        QCOMPARE(backend.clockFormat(), QString("dddd h:mm AP"));
        QCOMPARE(backend.clockUse12Hour(), true);

        backend.setClockShowSeconds(true);
        QCOMPARE(backend.clockFormat(), QString("dddd h:mm:ss AP"));
        QCOMPARE(backend.clockShowSeconds(), true);

        QFile sf(paths.shellJson);
        QVERIFY(sf.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(sf.readAll()).object();
        QCOMPARE(root.value("idle").toObject().value("lock").toInt(), 600);
        const QJsonObject clockEntry = root.value("bar").toObject().value("layout").toObject()
                                           .value("centerEnd").toArray().first().toObject();
        QCOMPARE(clockEntry.value("id").toString(), QString("promaa.clock"));
        QCOMPARE(clockEntry.value("format").toString(), QString("dddd h:mm:ss AP"));

        // Interactive timezone, NTP, and regional formats.
        QCOMPARE(backend.availableRegionFormats().size(), 2);
        QCOMPARE(backend.availableTimezones().size(), 3);
        runner.calls.clear();
        backend.setTimezone("Europe/London");
        QVERIFY(runner.calls.contains("timedatectl set-timezone Europe/London"));
        backend.setNtpEnabled(false);
        QVERIFY(runner.calls.contains("timedatectl set-ntp false"));
        backend.setRegionFormat("en-GB");
        QVERIFY(runner.calls.contains("omarchy region formats en-GB"));
    }

    void networkDetailsBluetoothScanDisplayRevertAndCustomBindingDelete() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();

        // Network device IP/MAC details and saved profile direct connect / forget.
        QCOMPARE(backend.networkDevices().first().toMap().value("ip4").toString(), QString("192.168.1.42"));
        QCOMPARE(backend.networkDevices().first().toMap().value("mac").toString(), QString("AA:BB:CC:DD:EE:FF"));
        QVERIFY(backend.savedWifiProfiles().contains("HomeSaved"));
        runner.calls.clear();
        backend.connectWifi("HomeSaved", "");
        QVERIFY(runner.calls.contains("nmcli con up HomeSaved"));
        backend.forgetWifiNetwork("HomeSaved");
        QVERIFY(runner.calls.contains("nmcli con delete HomeSaved"));

        // Bluetooth discovered unpaired devices, scan, pair, forget.
        QCOMPARE(backend.discoveredBluetoothDevices().size(), 1);
        QCOMPARE(backend.discoveredBluetoothDevices()[0].toMap().value("name").toString(), QString("MX Master 3S"));
        runner.calls.clear();
        backend.pairBluetoothDevice("AA:BB:CC:DD:EE:02");
        QVERIFY(runner.calls.contains("bluetoothctl pair AA:BB:CC:DD:EE:02"));
        backend.removeBluetoothDevice("AA:BB:CC:DD:EE:01");
        QVERIFY(runner.calls.contains("bluetoothctl remove AA:BB:CC:DD:EE:01"));

        // Display safe-apply revert countdown starts on mode change and cleanly reverts or confirms.
        QCOMPARE(backend.displayRevertSeconds(), 0);
        backend.setMonitorMode("eDP-1", "2560x1600@60");
        QCOMPARE(backend.displayRevertSeconds(), 15);
        runner.calls.clear();
        backend.revertDisplayChanges();
        QCOMPARE(backend.displayRevertSeconds(), 0);
        QVERIFY(runner.calls.contains("omarchy hyprland monitor resolution --monitor eDP-1 2560x1600@120"));

        backend.setDisplayMode("duplicate");
        QCOMPARE(backend.displayRevertSeconds(), 15);
        backend.confirmDisplayChanges();
        QCOMPARE(backend.displayRevertSeconds(), 0);

        // Night Light intensity adjusts live when active and persists before activation.
        QCOMPARE(backend.nightLightEnabled(), true);
        QCOMPARE(backend.nightLightTemperature(), 4000);
        runner.calls.clear();
        backend.setNightLightTemperature(2800);
        QCOMPARE(backend.nightLightTemperature(), 2800);
        QVERIFY(std::any_of(runner.calls.begin(), runner.calls.end(), [](const QString &c) {
            return c.startsWith("bash -c ") && c.endsWith(" _ 2800");
        }));

        // Turning Night Light off then adjusting intensity saves without invoking hyprsunset yet,
        // and re-enabling applies the saved custom temperature with detached stdio.
        runner.stub("omarchy", {"toggle", "nightlight", "--status"}, R"({"enabled":false,"temperature":6500})");
        backend.setNightLightEnabled(false);
        QCOMPARE(backend.nightLightEnabled(), false);
        QCOMPARE(backend.nightLightTemperature(), 2800);
        runner.calls.clear();
        backend.setNightLightTemperature(3200);
        QCOMPARE(backend.nightLightTemperature(), 3200);
        QVERIFY(runner.calls.isEmpty());

        runner.stub("omarchy", {"toggle", "nightlight", "--status"}, R"({"enabled":true,"temperature":3200})");
        runner.calls.clear();
        backend.setNightLightEnabled(true);
        QVERIFY(std::any_of(runner.calls.begin(), runner.calls.end(), [](const QString &c) {
            return c.startsWith("bash -c ") && c.contains("</dev/null >/dev/null 2>&1") && c.endsWith(" _ 3200");
        }));

        // Custom keybinding add + remove rewrites bindings.lua cleanly.
        backend.addCustomKeybinding("SUPER + SHIFT + S", "Settings", "settings");
        QCOMPARE(backend.customKeybindings().size(), 1);
        const int lineIdx = backend.customKeybindings()[0].toMap().value("lineIndex").toInt();
        backend.removeCustomKeybinding(lineIdx);
        QCOMPARE(backend.customKeybindings().size(), 0);
    }

    void themeInstallParsesUrlsAndCommands() {
        QCOMPARE(Backend::extractThemeRepoUrl("https://github.com/omacom/omarchy-demo-theme"),
                 QString("https://github.com/omacom/omarchy-demo-theme"));
        QCOMPARE(Backend::extractThemeRepoUrl("git@github.com:omacom/omarchy-demo-theme.git"),
                 QString("git@github.com:omacom/omarchy-demo-theme.git"));
        QCOMPARE(Backend::extractThemeRepoUrl("omarchy theme install https://github.com/omacom/omarchy-demo-theme"),
                 QString("https://github.com/omacom/omarchy-demo-theme"));
        QCOMPARE(Backend::extractThemeRepoUrl("omarchy-theme-install \"https://github.com/omacom/omarchy-demo-theme\""),
                 QString("https://github.com/omacom/omarchy-demo-theme"));
        QCOMPARE(Backend::extractThemeRepoUrl("omacom/omarchy-demo-theme"),
                 QString("https://github.com/omacom/omarchy-demo-theme"));
        QCOMPARE(Backend::extractThemeRepoUrl("--upload-pack=evil"), QString());
        QCOMPARE(Backend::extractThemeRepoUrl("not a url; rm -rf /"), QString());

        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);
        Backend backend(&runner, paths, false);

        backend.installTheme("invalid input!");
        QCOMPARE(backend.statusKey(), QString("invalidThemeSource"));
        QCOMPARE(backend.statusIsError(), true);

        runner.calls.clear();
        backend.installTheme("omarchy theme install https://github.com/omacom/omarchy-demo-theme");
        QVERIFY(runner.calls.contains("omarchy theme install https://github.com/omacom/omarchy-demo-theme"));
        QCOMPARE(backend.statusKey(), QString("themeInstalled"));
        QCOMPARE(backend.statusIsError(), false);

        runner.calls.clear();
        backend.updateThemes();
        QVERIFY(runner.calls.contains("omarchy theme update"));
        QCOMPARE(backend.statusKey(), QString("themesUpdated"));
    }

    void displayModesKeyboardWindowsAndStorage() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);

        Backend backend(&runner, paths, false);
        backend.refreshAll();

        // Display modes & VRR
        QCOMPARE(backend.vrrMode(), 2);
        const QVariantList modes = backend.monitors()[0].toMap().value("availableModes").toList();
        QCOMPARE(modes.size(), 2);
        QCOMPARE(modes[0].toMap().value("mode").toString(), QString("2560x1600@120"));
        runner.calls.clear();
        backend.setMonitorMode("eDP-1", "2560x1600@60");
        QVERIFY(runner.calls.contains("omarchy hyprland monitor resolution --monitor eDP-1 2560x1600@60"));
        backend.setVrrMode(1);
        QVERIFY(runner.calls.contains("hyprctl eval hl.config({ misc = { vrr = 1 } })"));

        // Hyprctl IPC "unknown request" (even with exit 0) surfaces as an error instead of silent success.
        runner.stub("hyprctl", {"eval", "hl.config({ misc = { vrr = 2 } })"}, "unknown request\n", 0);
        backend.setVrrMode(2);
        QCOMPARE(backend.statusKey(), QString("actionFailed"));
        QCOMPARE(backend.statusIsError(), true);
        QCOMPARE(backend.statusDetail(), QString("unknown request"));

        // Keyboard layout, repeat & custom keybinding
        QCOMPARE(backend.kbLayout(), QString("gb"));
        QCOMPARE(backend.repeatRate(), 45);
        QCOMPARE(backend.repeatDelay(), 225);
        QCOMPARE(backend.keybindings().size(), 2);
        runner.calls.clear();
        backend.setKeyboardLayout("us,dk", "intl");
        QVERIFY(runner.calls.contains(
            "hyprctl eval hl.config({ input = { kb_layout = \"us,dk\", kb_variant = \"intl\" } })"));
        backend.addCustomKeybinding("SUPER + SHIFT + S", "Settings", "settings");
        QVERIFY(runner.calls.contains("hyprctl reload"));
        QFile bf(paths.hyprBindingsLua);
        QVERIFY(bf.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(bf.readAll()).contains("o.bind(\"SUPER + SHIFT + S\", \"Settings\", \"settings\")"));

        // Windows & Effects (CSS gaps parsing, live Lua eval, atomic Lua persistence)
        QCOMPARE(backend.workspaceLayout(), QString("scrolling"));
        QCOMPARE(backend.gapsIn(), 6);
        QCOMPARE(backend.gapsOut(), 12);
        QCOMPARE(backend.borderSize(), 3);
        QCOMPARE(backend.windowRounding(), 8);
        QCOMPARE(backend.blurSize(), 10);
        QCOMPARE(backend.blurPasses(), 2);
        QCOMPARE(backend.shadowRange(), 20);
        runner.calls.clear();
        backend.setGapsIn(10);
        QVERIFY(runner.calls.contains("hyprctl eval hl.config({ general = { gaps_in = 10 } })"));
        backend.setBlurPasses(3);
        QVERIFY(runner.calls.contains("hyprctl eval hl.config({ decoration = { blur = { passes = 3 } } })"));
        const QString winLuaPath = paths.togglesDir + "/hypr/settings-windows.lua";
        QVERIFY(QFileInfo::exists(winLuaPath));
        backend.resetWindowsSettings();
        QVERIFY(!QFileInfo::exists(winLuaPath));

        // Storage & Processes
        QCOMPARE(backend.blockDevices().size(), 2);
        QCOMPARE(backend.blockDevices()[1].toMap().value("removable").toBool(), true);
        QCOMPARE(backend.loadAverage(), QString("1.25 • 0.90 • 0.72"));
        QCOMPARE(backend.runningProcesses().size(), 2);
        QCOMPARE(backend.runningProcesses()[0].toMap().value("name").toString(), QString("Hyprland"));

        runner.calls.clear();
        backend.mountBlockDevice("sda1");
        QVERIFY(runner.calls.contains("udisksctl mount -b /dev/sda1"));
        backend.setProcessSortBy("mem");
        QCOMPARE(backend.runningProcesses()[0].toMap().value("name").toString(), QString("firefox"));
        backend.terminateProcess(202);
        QVERIFY(runner.calls.contains("kill -TERM 202"));
        backend.createSnapshot();
        QVERIFY(runner.detachedCalls.contains(
            "omarchy-launch-floating-terminal-with-presentation omarchy-snapshot create"));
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
        QCOMPARE(backend.dnsMode(), QString("Cloudflare"));
        QCOMPARE(backend.wifiBand(), QString("5"));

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

    void speedTestCalculations() {
        QCOMPARE(SpeedTest::computeMbps(0, 1000), 0.0);
        QCOMPARE(SpeedTest::computeMbps(1250000, 0), 0.0);
        // 1,250,000 bytes in 1,000 ms = 10,000,000 bits/s = 10.0 Mbps.
        QVERIFY(qFuzzyCompare(SpeedTest::computeMbps(1250000, 1000), 10.0));

        QCOMPARE(SpeedTest::computeMedian({}), -1.0);
        QVERIFY(qFuzzyCompare(SpeedTest::computeMedian({20.0, 10.0, 14.0}), 14.0));
        QVERIFY(qFuzzyCompare(SpeedTest::computeMedian({20.0, 10.0, 14.0, 18.0}), 16.0));

        QCOMPARE(SpeedTest::computeJitter({}), 0.0);
        QCOMPARE(SpeedTest::computeJitter({12.0}), 0.0);
        // |15-10| + |11-15| + |14-11| = 5 + 4 + 3 = 12 / 3 = 4.0
        QVERIFY(qFuzzyCompare(SpeedTest::computeJitter({10.0, 15.0, 11.0, 14.0}), 4.0));

        QCOMPARE(SpeedTest::formatServerLabel("London", "LHR"), QString("London (LHR)"));
        QCOMPARE(SpeedTest::formatServerLabel("London", ""), QString("London"));
        QCOMPARE(SpeedTest::formatServerLabel("", "LHR"), QString("LHR"));
        QCOMPARE(SpeedTest::formatServerLabel("  ", "  "), QString());
    }

    void speedTestRunsEndToEndCancelsAndReportsErrors() {
        // Tiny local HTTP/1.1 mock speed-test server on loopback.
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        struct ConnState {
            QByteArray buffer;
            int headerEnd = -1;
            qint64 contentLength = 0;
            QString method;
            QString path;
            bool responded = false;
        };

        connect(&server, &QTcpServer::newConnection, &server, [&server]() {
            while (auto *sock = server.nextPendingConnection()) {
                auto state = std::make_shared<ConnState>();
                connect(sock, &QTcpSocket::readyRead, sock, [sock, state]() {
                    state->buffer.append(sock->readAll());
                    if (state->headerEnd < 0) {
                        state->headerEnd = state->buffer.indexOf("\r\n\r\n");
                        if (state->headerEnd < 0)
                            return;
                        const QByteArray head = state->buffer.left(state->headerEnd);
                        const QList<QByteArray> lines = head.split('\n');
                        if (!lines.isEmpty()) {
                            const QList<QByteArray> parts = lines.first().trimmed().split(' ');
                            if (parts.size() >= 2) {
                                state->method = QString::fromLatin1(parts[0]);
                                state->path = QString::fromLatin1(parts[1]);
                            }
                        }
                        for (int i = 1; i < lines.size(); ++i) {
                            const QByteArray l = lines[i].trimmed();
                            if (l.toLower().startsWith("content-length:"))
                                state->contentLength = l.mid(15).trimmed().toLongLong();
                        }
                    }

                    const qint64 bodyReceived = state->buffer.size() - (state->headerEnd + 4);
                    if (state->responded || bodyReceived < state->contentLength)
                        return;
                    state->responded = true;

                    QByteArray body;
                    if (state->method == "GET" && state->path.startsWith("/__down")) {
                        static const QRegularExpression re("bytes=(\\d+)");
                        const auto match = re.match(state->path);
                        const int n = match.hasMatch() ? std::min(match.captured(1).toInt(), 256 * 1024) : 0;
                        body = QByteArray(n, 'x');
                    }
                    const QByteArray resp = "HTTP/1.1 200 OK\r\n"
                                            "Content-Type: application/octet-stream\r\n"
                                            "city: London\r\n"
                                            "colo: LHR\r\n"
                                            "Content-Length: " + QByteArray::number(body.size()) + "\r\n"
                                            "Connection: close\r\n\r\n" + body;
                    sock->write(resp);
                    sock->flush();
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });

        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        Backend backend(&runner, paths, false);

        SpeedTest::Config cfg;
        cfg.baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        cfg.pingSamples = 3;
        cfg.phaseDurationMs = 300;
        cfg.warmupMs = 50;
        cfg.downloadStreams = 2;
        cfg.uploadStreams = 2;
        cfg.downloadChunkBytes = 64 * 1024;
        cfg.uploadChunkBytes = 32 * 1024;
        cfg.requestTimeoutMs = 5000;
        backend.setSpeedTestConfig(cfg);

        QCOMPARE(backend.speedTestState(), QString("idle"));
        backend.startSpeedTest();
        QVERIFY(backend.speedTestRunning());

        QTRY_COMPARE_WITH_TIMEOUT(backend.speedTestState(), QString("done"), 5000);
        QCOMPARE(backend.speedTestRunning(), false);
        QCOMPARE(backend.speedTestProgress(), 1.0);
        QCOMPARE(backend.speedTestServer(), QString("London (LHR)"));
        QVERIFY(backend.speedTestPingMs() >= 0.0);
        QVERIFY(backend.speedTestJitterMs() >= 0.0);
        QVERIFY(backend.speedTestDownloadMbps() > 0.0);
        QVERIFY(backend.speedTestUploadMbps() > 0.0);
        QCOMPARE(backend.speedTestError(), QString());

        // Cancelling mid-test resets cleanly to idle.
        cfg.phaseDurationMs = 5000;
        backend.setSpeedTestConfig(cfg);
        backend.startSpeedTest();
        QVERIFY(backend.speedTestRunning());
        backend.cancelSpeedTest();
        QCOMPARE(backend.speedTestState(), QString("idle"));
        QCOMPARE(backend.speedTestRunning(), false);

        // Unreachable endpoint reports a clean error state.
        const quint16 closedPort = server.serverPort();
        server.close();
        cfg.baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(closedPort);
        backend.setSpeedTestConfig(cfg);
        backend.startSpeedTest();
        QTRY_COMPARE_WITH_TIMEOUT(backend.speedTestState(), QString("error"), 5000);
        QVERIFY(!backend.speedTestError().isEmpty());
    }

    void wifiQrPayloadAndSharing() {
        QCOMPARE(Backend::escapeWifiQrField(R"(My;Net:1,"A"\B)"), QString(R"(My\;Net\:1\,\"A\"\\B)"));
        QCOMPARE(Backend::buildWifiQrPayload("HomeWifi", "WPA", "s3cr;et"),
                 QString(R"(WIFI:T:WPA;S:HomeWifi;P:s3cr\;et;;)"));
        QCOMPARE(Backend::buildWifiQrPayload("CafeNet", "none", ""),
                 QString("WIFI:T:nopass;S:CafeNet;;"));
        QCOMPARE(Backend::buildWifiQrPayload("Secret", "sae", "pass:1", true),
                 QString(R"(WIFI:T:WPA;S:Secret;P:pass\:1;H:true;;)"));
        QCOMPARE(Backend::buildWifiQrPayload("", "WPA", "pass"), QString());

        const QVariantMap parsed = Backend::parseWifiShowPassword(
            "SSID: My Studio\n"
            "Security: WPA\n"
            "Password: top secret\n\n"
            "████████████\n");
        QCOMPARE(parsed.value("ssid").toString(), QString("My Studio"));
        QCOMPARE(parsed.value("security").toString(), QString("WPA"));
        QCOMPARE(parsed.value("password").toString(), QString("top secret"));

        // QR image renders crisp black modules inside a white 4-module quiet zone.
        QVERIFY(QrImageProvider::renderQrImage("").isNull());
        const QImage qr = QrImageProvider::renderQrImage("WIFI:T:WPA;S:HomeWifi;P:secret123;;", 256);
        QVERIFY(!qr.isNull());
        QCOMPARE(qr.width(), qr.height());
        QCOMPARE(qr.pixelColor(0, 0), QColor(Qt::white));
        bool sawBlack = false;
        for (int y = 0; y < qr.height() && !sawBlack; ++y)
            for (int x = 0; x < qr.width() && !sawBlack; ++x)
                if (qr.pixelColor(x, y) == QColor(Qt::black))
                    sawBlack = true;
        QVERIFY(sawBlack);

        // Backend::loadWifiShare reads credentials via nmcli and populates QrImageProvider.
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        seedFakeSystem(runner, paths);
        runner.stub("nmcli", {"dev", "wifi", "show-password", "ifname", "wlan0"},
                    "SSID: HomeNet\nSecurity: WPA\nPassword: hunter2\n");

        QrImageProvider qrProvider;
        Backend backend(&runner, paths, false);
        backend.setQrProvider(&qrProvider);
        backend.refreshAll();

        backend.loadWifiShare("wlan0", "HomeNet");
        QCOMPARE(backend.wifiShareLoading(), false);
        QCOMPARE(backend.wifiShareError(), QString());
        QCOMPARE(backend.wifiShareSsid(), QString("HomeNet"));
        QCOMPARE(backend.wifiShareSecurity(), QString("WPA"));
        QCOMPARE(backend.wifiSharePassword(), QString("hunter2"));
        QVERIFY(backend.wifiShareQrUrl().toString().startsWith("image://qr/wifi?v="));

        QSize renderedSize;
        const QImage served = qrProvider.requestImage("wifi", &renderedSize, QSize(220, 220));
        QVERIFY(!served.isNull());
        QVERIFY(renderedSize.width() > 0);

        // Clearing wipes cached credentials and QR payload.
        backend.clearWifiShare();
        QCOMPARE(backend.wifiShareSsid(), QString());
        QCOMPARE(backend.wifiSharePassword(), QString());
        QVERIFY(backend.wifiShareQrUrl().isEmpty());
        QVERIFY(qrProvider.requestImage("wifi", &renderedSize, QSize(220, 220)).isNull());

        // Fallback to `nmcli -s -g ... connection show` works when show-password fails.
        runner.stub("nmcli", {"dev", "wifi", "show-password", "ifname", "wlan0"}, "", 1, "not supported");
        runner.stub("nmcli",
                    {"-s", "-g",
                     "802-11-wireless.ssid,802-11-wireless-security.key-mgmt,802-11-wireless-security.psk,802-11-wireless.hidden",
                     "connection", "show", "HomeNet"},
                    "HomeNet\nwpa-psk\nfallbackpass\nyes\n");
        backend.loadWifiShare("wlan0", "HomeNet");
        QCOMPARE(backend.wifiShareError(), QString());
        QCOMPARE(backend.wifiShareSsid(), QString("HomeNet"));
        QCOMPARE(backend.wifiSharePassword(), QString("fallbackpass"));
        QVERIFY(!qrProvider.requestImage("wifi", &renderedSize, QSize(220, 220)).isNull());
    }

    void themeModeClassificationAndFiltering() {
        QTemporaryDir dir;
        const Backend::Paths paths = tempPaths(dir);

        // Explicit dark and light modes in stock themes.
        write(paths.stockThemesDir + "/tokyo-night/colors.toml",
              "mode = \"dark\"\nbackground = \"#1a1b26\"\naccent = \"#7aa2f7\"\n");
        write(paths.stockThemesDir + "/catppuccin-latte/colors.toml",
              "mode = \"light\"\nbackground = \"#eff1f5\"\naccent = \"#1e66f5\"\n");
        // Legacy theme with no mode key falls back to background luminance.
        write(paths.userThemesDir + "/bright-paper/colors.toml",
              "bg = \"#faf8f5\"\naccent = \"#d20f39\"\n");
        // Legacy theme detected via light.mode file.
        write(paths.userThemesDir + "/marker-light/light.mode", "");
        // User overlay that only overrides accent inherits mode from stock.
        write(paths.userThemesDir + "/catppuccin-latte/colors.toml",
              "accent = \"#8839ef\"\n");

        const QVariantMap dark = Backend::inspectThemeEntry("Tokyo Night", paths.userThemesDir, paths.stockThemesDir);
        QCOMPARE(dark.value("mode").toString(), QString("dark"));
        QCOMPARE(dark.value("isLight").toBool(), false);
        QCOMPARE(dark.value("background").toString(), QString("#1a1b26"));
        QCOMPARE(dark.value("accent").toString(), QString("#7aa2f7"));

        const QVariantMap latte = Backend::inspectThemeEntry("Catppuccin Latte", paths.userThemesDir, paths.stockThemesDir);
        QCOMPARE(latte.value("mode").toString(), QString("light"));
        QCOMPARE(latte.value("isLight").toBool(), true);
        QCOMPARE(latte.value("accent").toString(), QString("#8839ef"));

        const QVariantMap paper = Backend::inspectThemeEntry("Bright Paper", paths.userThemesDir, paths.stockThemesDir);
        QCOMPARE(paper.value("mode").toString(), QString("light"));
        QCOMPARE(paper.value("isLight").toBool(), true);

        const QVariantMap marker = Backend::inspectThemeEntry("Marker Light", paths.userThemesDir, paths.stockThemesDir);
        QCOMPARE(marker.value("mode").toString(), QString("light"));
        QCOMPARE(marker.value("isLight").toBool(), true);

        FakeSystemRunner runner;
        seedFakeSystem(runner, paths);
        runner.stub("omarchy", {"theme", "list"}, "Tokyo Night\nCatppuccin Latte\nBright Paper\n");
        Backend backend(&runner, paths, false);
        backend.refreshAll();
        QCOMPARE(backend.themeEntries().size(), 3);
        QCOMPARE(backend.themeEntries()[0].toMap().value("mode").toString(), QString("dark"));
        QCOMPARE(backend.themeEntries()[1].toMap().value("mode").toString(), QString("light"));
        QCOMPARE(backend.themeEntries()[2].toMap().value("mode").toString(), QString("light"));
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

    void malformedShellJsonIsPreservedAndReportsError() {
        QTemporaryDir dir;
        FakeSystemRunner runner;
        const Backend::Paths paths = tempPaths(dir);
        const QByteArray brokenJson = R"({"bar":{"position":"bottom",}})";
        write(paths.shellJson, brokenJson);

        Backend backend(&runner, paths, false);

        // Idle timers refuse to overwrite broken shell.json.
        backend.setIdleTimers(120, 1800);
        QCOMPARE(backend.statusKey(), QString("actionFailed"));
        QCOMPARE(backend.statusIsError(), true);
        QFile f1(paths.shellJson);
        QVERIFY(f1.open(QIODevice::ReadOnly));
        QCOMPARE(f1.readAll(), brokenJson);
        f1.close();

        // Clock format refuses to overwrite broken shell.json.
        backend.dismissStatus();
        backend.setClockFormat("HH:mm");
        QCOMPARE(backend.statusKey(), QString("actionFailed"));
        QCOMPARE(backend.statusIsError(), true);
        QFile f2(paths.shellJson);
        QVERIFY(f2.open(QIODevice::ReadOnly));
        QCOMPARE(f2.readAll(), brokenJson);
        f2.close();

        // Night Light temperature refuses to overwrite broken shell.json.
        backend.dismissStatus();
        backend.setNightLightTemperature(3200);
        QCOMPARE(backend.statusKey(), QString("actionFailed"));
        QCOMPARE(backend.statusIsError(), true);
        QFile f3(paths.shellJson);
        QVERIFY(f3.open(QIODevice::ReadOnly));
        QCOMPARE(f3.readAll(), brokenJson);
        f3.close();

        // Non-object JSON (e.g., an array) is also preserved without overwrite.
        const QByteArray arrayJson = R"(["not","an","object"])";
        write(paths.shellJson, arrayJson);
        backend.dismissStatus();
        backend.setIdleTimers(180, 900);
        QCOMPARE(backend.statusKey(), QString("actionFailed"));
        QCOMPARE(backend.statusIsError(), true);
        QFile f4(paths.shellJson);
        QVERIFY(f4.open(QIODevice::ReadOnly));
        QCOMPARE(f4.readAll(), arrayJson);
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
        auto *avatarProvider = new AvatarImageProvider();
        backend.setAvatarProvider(avatarProvider);
        engine.addImageProvider(QStringLiteral("avatar"), avatarProvider);
        auto *qrProvider = new QrImageProvider();
        backend.setQrProvider(qrProvider);
        engine.addImageProvider(QStringLiteral("qr"), qrProvider);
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
        QVERIFY(item(window->contentItem(), "speedTestButton"));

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

        // Search finds Speed Test and QR sharing under Wi-Fi & Network.
        QTest::keyClick(window, '/');
        for (const char ch : QByteArray("speed"))
            QTest::keyClick(window, ch);
        QCOMPARE(pageTitle->property("text").toString(), QString("Wi-Fi & Network"));
        QTest::keyClick(window, Qt::Key_Escape);

        QTest::keyClick(window, '/');
        for (const char ch : QByteArray("qr"))
            QTest::keyClick(window, ch);
        QCOMPARE(pageTitle->property("text").toString(), QString("Wi-Fi & Network"));
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(window->findChild<QObject *>("wifiShareDialog"));
        QVERIFY(item(window->contentItem(), "themeModeFilterBar"));
        QVERIFY(item(window->contentItem(), "themeComboBox"));
        QVERIFY(item(window->contentItem(), "nightLightIntensitySlider"));
        QVERIFY(item(window->contentItem(), "liveClockLabel"));
        QVERIFY(item(window->contentItem(), "clock12HourBar"));
        QVERIFY(item(window->contentItem(), "clockSecondsSwitch"));

        // Deep-linking via navigateTo() switches pages and sub-tabs cleanly.
        QMetaObject::invokeMethod(window, "navigateTo", Q_ARG(QVariant, QString("clock")));
        QCOMPARE(pageTitle->property("text").toString(), QString("Language & Region"));
        QMetaObject::invokeMethod(window, "navigateTo", Q_ARG(QVariant, QString("keybindings")));
        QCOMPARE(pageTitle->property("text").toString(), QString("Input & Devices"));

        // Search finds Plugins under Apps & Plugins and Password under Users & Accounts.
        QTest::keyClick(window, '/');
        for (const char ch : QByteArray("plugins"))
            QTest::keyClick(window, ch);
        QCOMPARE(pageTitle->property("text").toString(), QString("Apps & Plugins"));
        QTest::keyClick(window, Qt::Key_Escape);

        // Short pages size the scroll area to their own height, not the tallest hidden page.
        QTest::keyClick(window, '/');
        for (const char ch : QByteArray("disturb"))
            QTest::keyClick(window, ch);
        QCOMPARE(pageTitle->property("text").toString(), QString("Notifications & Focus"));
        auto *scroll = item(window->contentItem(), "pageScroll");
        QVERIFY(scroll);
        QTRY_VERIFY(scroll->property("contentHeight").toReal() > 100
                    && scroll->property("contentHeight").toReal() < scroll->height());
        QTest::keyClick(window, Qt::Key_Escape);

        QTest::keyClick(window, '/');
        for (const char ch : QByteArray("password"))
            QTest::keyClick(window, ch);
        QCOMPARE(pageTitle->property("text").toString(), QString("Users & Accounts"));
        QTest::keyClick(window, Qt::Key_Escape);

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

    void typeToSearchFocusesAndRespectsContext() {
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
        auto *avatarProvider = new AvatarImageProvider();
        backend.setAvatarProvider(avatarProvider);
        engine.addImageProvider(QStringLiteral("avatar"), avatarProvider);
        auto *qrProvider = new QrImageProvider();
        backend.setQrProvider(qrProvider);
        engine.addImageProvider(QStringLiteral("qr"), qrProvider);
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
        auto *search = item(window->contentItem(), "searchInput");
        QVERIFY(pageTitle);
        QVERIFY(search);
        QVERIFY(!search->hasActiveFocus());

        // Typing right after launch automatically focuses and fills the search field.
        for (const char ch : QByteArray("battery"))
            QTest::keyClick(window, ch);
        QVERIFY(search->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString("battery"));
        QCOMPARE(pageTitle->property("text").toString(), QString("Power & Battery"));

        // Escape clears search and restores root focus so typing works immediately again.
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(search->property("text").toString(), QString());
        QVERIFY(!search->hasActiveFocus());

        // Former single-letter shortcuts (q, r, k, digits) now feed type-to-search cleanly.
        for (const char ch : QByteArray("qr"))
            QTest::keyClick(window, ch);
        QCOMPARE(search->property("text").toString(), QString("qr"));
        QCOMPARE(pageTitle->property("text").toString(), QString("Wi-Fi & Network"));
        QTest::keyClick(window, Qt::Key_Escape);

        for (const char ch : QByteArray("reboot"))
            QTest::keyClick(window, ch);
        QCOMPARE(search->property("text").toString(), QString("reboot"));
        QCOMPARE(pageTitle->property("text").toString(), QString("About"));
        QTest::keyClick(window, Qt::Key_Escape);

        for (const char ch : QByteArray("keyboard"))
            QTest::keyClick(window, ch);
        QCOMPARE(search->property("text").toString(), QString("keyboard"));
        QCOMPARE(pageTitle->property("text").toString(), QString("Input & Devices"));
        QTest::keyClick(window, Qt::Key_Escape);

        // Bare Space when unfocused does not start a search, while space inside an active search works.
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!search->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString());

        for (const char ch : QByteArray("night light"))
            QTest::keyClick(window, ch);
        QCOMPARE(search->property("text").toString(), QString("night light"));
        QCOMPARE(pageTitle->property("text").toString(), QString("Display"));

        // Pressing Enter unfocuses search; typing afterwards starts a fresh query instead of appending.
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(!search->hasActiveFocus());
        for (const char ch : QByteArray("sound"))
            QTest::keyClick(window, ch);
        QVERIFY(search->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString("sound"));
        QCOMPARE(pageTitle->property("text").toString(), QString("Sound"));
        QTest::keyClick(window, Qt::Key_Escape);

        // Arrow Down works while search is focused and Enter preserves the stepped category.
        for (const char ch : QByteArray("wi"))
            QTest::keyClick(window, ch);
        QCOMPARE(pageTitle->property("text").toString(), QString("Wi-Fi & Network"));
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(pageTitle->property("text").toString(), QString("Bluetooth"));
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(pageTitle->property("text").toString(), QString("Bluetooth"));
        QTest::keyClick(window, Qt::Key_Escape);

        // Typing inside another text input does not hijack into global search.
        QMetaObject::invokeMethod(window, "navigateTo", Q_ARG(QVariant, QString("clock")));
        QCOMPARE(pageTitle->property("text").toString(), QString("Language & Region"));
        auto *clockField = item(window->contentItem(), "customClockFormatField");
        QVERIFY(clockField);
        clockField->forceActiveFocus();
        QVERIFY(clockField->hasActiveFocus());
        const QString beforeClockText = clockField->property("text").toString();
        QTest::keyClick(window, 'x');
        QVERIFY(clockField->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString());
        QCOMPARE(clockField->property("text").toString(), beforeClockText + "x");
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(!clockField->hasActiveFocus());

        // Typing while a modal overlay is open does not trigger background search.
        auto *help = window->findChild<QObject *>("help");
        QVERIFY(help);
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, 'b');
        QCOMPARE(search->property("text").toString(), QString());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        // Closing the modal overlay restores type-to-search immediately.
        for (const char ch : QByteArray("bluetooth"))
            QTest::keyClick(window, ch);
        QVERIFY(search->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString("bluetooth"));
        QCOMPARE(pageTitle->property("text").toString(), QString("Bluetooth"));
        QTest::keyClick(window, Qt::Key_Escape);

        // Opening a password dialog blocks type-to-search immediately (even before enter transition finishes)
        // so typed secrets can never leak into the cleartext search box.
        auto *wifiPassDialog = window->findChild<QObject *>("wifiPasswordDialog");
        QVERIFY(wifiPassDialog);
        QMetaObject::invokeMethod(wifiPassDialog, "open");
        QVERIFY(wifiPassDialog->property("visible").toBool());
        QTest::keyClick(window, 's');
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QVERIFY(!search->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString());
        QMetaObject::invokeMethod(wifiPassDialog, "close");
        QTRY_VERIFY(!wifiPassDialog->property("visible").toBool());

        // Type-to-search resumes cleanly once the dialog closes.
        for (const char ch : QByteArray("sound"))
            QTest::keyClick(window, ch);
        QVERIFY(search->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString("sound"));
        QCOMPARE(pageTitle->property("text").toString(), QString("Sound"));

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(SettingsTests)
#include "settings_tests.moc"
