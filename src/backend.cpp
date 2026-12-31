#include "backend.h"
#include "backend_internal.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStorageInfo>
#include <QSysInfo>
#include <algorithm>
#include <memory>

#include "portalfilepicker.h"

using namespace backend_detail;

Backend::Paths Backend::Paths::defaults() {
    const QString home = QDir::homePath();
    const QString omarchyPath = qEnvironmentVariable("OMARCHY_PATH", QStringLiteral("/usr/share/omarchy"));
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
        home + "/.config/hypr/bindings.lua",
        "/proc/loadavg",
        home + "/.config/omarchy/themes",
        omarchyPath + "/themes",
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
    connect(&m_speedTest, &SpeedTest::changed, this, &Backend::speedTestChanged);

    m_displayRevertTimer.setInterval(1000);
    connect(&m_displayRevertTimer, &QTimer::timeout, this, [this]() {
        if (m_displayRevertSeconds <= 1) {
            revertDisplayChanges();
        } else {
            --m_displayRevertSeconds;
            emit displayRevertChanged();
        }
    });

    initWatchers();

    if (autoRefresh)
        QTimer::singleShot(0, this, &Backend::refreshStartup);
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

void Backend::setQrProvider(QrImageProvider *provider) {
    m_qrProvider = provider;
}

void Backend::initWatchers() {
    m_watchDebounce.setSingleShot(true);
    m_watchDebounce.setInterval(150);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Backend::onWatchedPathChanged);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Backend::onWatchedPathChanged);
    connect(&m_watchDebounce, &QTimer::timeout, this, [this] {
        const bool shellDirty = m_dirtyShell;
        const bool themeDirty = m_dirtyTheme;
        const bool togglesDirty = m_dirtyToggles;
        m_dirtyShell = false;
        m_dirtyTheme = false;
        m_dirtyToggles = false;
        rearmWatchers();

        // Always sync cheap local file state (zero subprocesses).
        if (togglesDirty)
            readLocalToggles();
        if (shellDirty) {
            readIdleTimers();
            readNightLightConfig();
            readClockConfig();
        }

        // Skip spawning external refresh processes for changes Settings itself just wrote.
        if (m_selfWriteTimer.isValid() && m_selfWriteTimer.elapsed() < 500)
            return;

        if (themeDirty && m_loadedSections.contains("appearance"))
            refreshAppearance();
        if (shellDirty && m_loadedSections.contains("shell"))
            refreshShell();
    });
    rearmWatchers();
}

void Backend::onWatchedPathChanged(const QString &path) {
    if (!m_paths.shellJson.isEmpty()
        && (path == m_paths.shellJson || path == QFileInfo(m_paths.shellJson).absolutePath())) {
        m_dirtyShell = true;
    }
    if (!m_paths.themeCurrentDir.isEmpty() && path.startsWith(m_paths.themeCurrentDir))
        m_dirtyTheme = true;
    if (!m_paths.togglesDir.isEmpty() && path.startsWith(m_paths.togglesDir))
        m_dirtyToggles = true;
    m_watchDebounce.start();
}

void Backend::markSelfWrite() {
    m_selfWriteTimer.start();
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

void Backend::copyText(const QString &text, const QString &statusKey) {
    if (text.isEmpty())
        return;
    if (auto *cb = QGuiApplication::clipboard())
        cb->setText(text);
    if (!statusKey.isEmpty())
        setStatus(statusKey, {}, false);
}

void Backend::runQuery(const QString &program, const QStringList &args, SystemRunner::Callback callback,
                       int timeoutMs) {
    if (!m_runner)
        return;
    m_runner->run(program, args, std::move(callback), timeoutMs, false);
}

namespace {

bool isHyprctlIpcError(const QString &program, const SystemRunner::Result &result) {
    if (program != "hyprctl")
        return false;
    const QString reply = result.stdoutText.trimmed();
    return reply.compare(QStringLiteral("unknown request"), Qt::CaseInsensitive) == 0
           || reply.startsWith(QStringLiteral("error:"), Qt::CaseInsensitive);
}

} // namespace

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
            } else if (result.exitCode != 0 || isHyprctlIpcError(program, result)) {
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
                const bool failed = !result.ok() || isHyprctlIpcError(step.program, result);
                if (failed && !step.ignoreFailure) {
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

bool Backend::updateShellJson(const std::function<void(QJsonObject &)> &mutator) {
    if (m_paths.shellJson.isEmpty())
        return false;

    QJsonObject root;
    if (QFileInfo::exists(m_paths.shellJson)) {
        QFile existing(m_paths.shellJson);
        if (!existing.open(QIODevice::ReadOnly)) {
            setStatus("actionFailed", existing.errorString(), true);
            return false;
        }
        const QByteArray raw = existing.readAll();
        if (!raw.trimmed().isEmpty()) {
            QJsonParseError err;
            const QJsonDocument parsed = QJsonDocument::fromJson(raw, &err);
            if (err.error != QJsonParseError::NoError || !parsed.isObject()) {
                const QString reason = err.error != QJsonParseError::NoError
                                           ? QStringLiteral("Invalid shell.json (%1)").arg(err.errorString())
                                           : QStringLiteral("Invalid shell.json (expected JSON object)");
                setStatus("actionFailed", reason, true);
                return false;
            }
            root = parsed.object();
        }
    }

    mutator(root);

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

bool Backend::launchInTerminal(const QString &presentationCmd, const QStringList &fallbackArgs) {
    if (!m_runner)
        return false;
    if (m_runner->hasExecutable("omarchy-launch-floating-terminal-with-presentation"))
        return m_runner->launchDetached("omarchy-launch-floating-terminal-with-presentation", {presentationCmd});
    if (m_runner->hasExecutable("xdg-terminal-exec")) {
        QStringList args{"-e"};
        args.append(fallbackArgs);
        return m_runner->launchDetached("xdg-terminal-exec", args);
    }
    return false;
}

void Backend::refreshStartup() {
    readLocalToggles();
    readBatteryInfo();
    readIdleTimers();
    readNightLightConfig();
    readClockConfig();
    readProcStats();
    refreshUsers();
    m_loadedSections.insert("users");

    runQuery("omarchy", {"version"}, [this](const SystemRunner::Result &res) {
        if (res.ok()) {
            m_omarchyVersion = firstNonEmptyLine(res.stdoutText);
            emit aboutChanged();
        }
    });

    refreshSection("network");
}

void Backend::refreshAll() {
    static const QStringList allSections = {
        "network", "bluetooth", "sound", "display", "appearance", "shell", "notifications",
        "power", "input", "windows", "storage", "language", "apps", "users", "about"
    };
    for (const QString &s : allSections)
        m_loadedSections.insert(s);

    readLocalToggles();
    readBatteryInfo();
    readIdleTimers();
    readNightLightConfig();
    readClockConfig();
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
    refreshWindows();
    refreshStorage();
    refreshProcesses();
    refreshLanguage();
    refreshDefaults();
    refreshApps();
    refreshPlugins();
    refreshUsers();
    refreshAbout();
}

void Backend::ensureSectionLoaded(const QString &sectionId) {
    if (sectionId.isEmpty() || m_loadedSections.contains(sectionId))
        return;
    refreshSection(sectionId);
}

void Backend::refreshSection(const QString &sectionId) {
    if (!sectionId.isEmpty())
        m_loadedSections.insert(sectionId);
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
    else if (sectionId == "appearance+windows") {
        m_loadedSections.insert("appearance");
        refreshAppearance();
        if (m_loadedSections.contains("windows"))
            refreshWindows();
    } else if (sectionId == "shell")
        refreshShell();
    else if (sectionId == "notifications")
        refreshNotifications();
    else if (sectionId == "power")
        refreshPower();
    else if (sectionId == "input")
        refreshInput();
    else if (sectionId == "windows")
        refreshWindows();
    else if (sectionId == "storage") {
        refreshStorage();
        refreshProcesses();
    } else if (sectionId == "language")
        refreshLanguage();
    else if (sectionId == "defaults" || sectionId == "apps") {
        m_loadedSections.insert("apps");
        m_loadedSections.insert("defaults");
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
    qint64 memTotalKb = 0;
    qint64 memAvailKb = 0;
    qint64 swapTotalKb = 0;
    qint64 swapFreeKb = 0;
    if (QFile file(m_paths.procMeminfo); file.open(QIODevice::ReadOnly)) {
        const QString content = QString::fromUtf8(file.readAll());
        for (const QString &line : content.split('\n')) {
            if (line.startsWith("MemTotal:"))
                memTotalKb = line.split(QRegularExpression("\\s+")).value(1).toLongLong();
            else if (line.startsWith("MemAvailable:"))
                memAvailKb = line.split(QRegularExpression("\\s+")).value(1).toLongLong();
            else if (line.startsWith("SwapTotal:"))
                swapTotalKb = line.split(QRegularExpression("\\s+")).value(1).toLongLong();
            else if (line.startsWith("SwapFree:"))
                swapFreeKb = line.split(QRegularExpression("\\s+")).value(1).toLongLong();
        }
    }
    constexpr double kbPerGb = 1024.0 * 1024.0;
    m_memoryTotalGb = memTotalKb / kbPerGb;
    m_memoryUsedGb = std::max<qint64>(0, memTotalKb - memAvailKb) / kbPerGb;
    m_swapTotalGb = swapTotalKb / kbPerGb;
    m_swapUsedGb = std::max<qint64>(0, swapTotalKb - swapFreeKb) / kbPerGb;

    const QString uptimeRaw = readTrimmedFile(m_paths.procUptime);
    m_uptimeSeconds = static_cast<qint64>(uptimeRaw.section(' ', 0, 0).toDouble());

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

    const QStorageInfo root = QStorageInfo::root();
    if (root.isValid() && root.bytesTotal() > 0) {
        constexpr double bytesPerGb = 1000.0 * 1000.0 * 1000.0;
        m_diskTotalGb = root.bytesTotal() / bytesPerGb;
        m_diskUsedGb = (root.bytesTotal() - root.bytesAvailable()) / bytesPerGb;
    }
    emit aboutChanged();
}

void Backend::restartService(const QString &service) {
    runAction("omarchy", {"restart", service}, "restarted", "");
}

void Backend::refreshBatteryOnly() {
    readBatteryInfo();
}
