#pragma once

#include <QColor>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QHash>
#include <QImage>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <functional>

#include "avatarprovider.h"
#include "filepicker.h"
#include "qrprovider.h"
#include "speedtest.h"
#include "systemrunner.h"

// Owns all system state and asynchronous actions for the Omarchy Settings app.
// Every value rendered by QML is a Q_PROPERTY with a NOTIFY signal, and every
// mutation runs asynchronously through SystemRunner so the UI never stalls.
class Backend : public QObject {
    Q_OBJECT

    // Global state
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString statusKey READ statusKey NOTIFY statusChanged)
    Q_PROPERTY(QString statusDetail READ statusDetail NOTIFY statusChanged)
    Q_PROPERTY(bool statusIsError READ statusIsError NOTIFY statusChanged)

    // Wi-Fi & Network
    Q_PROPERTY(bool wifiAvailable READ wifiAvailable NOTIFY networkChanged)
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY networkChanged)
    Q_PROPERTY(bool scanningWifi READ scanningWifi NOTIFY networkChanged)
    Q_PROPERTY(QString activeNetworkSummary READ activeNetworkSummary NOTIFY networkChanged)
    Q_PROPERTY(QVariantList networkDevices READ networkDevices NOTIFY networkChanged)
    Q_PROPERTY(QVariantList wifiNetworks READ wifiNetworks NOTIFY networkChanged)
    Q_PROPERTY(QStringList savedWifiProfiles READ savedWifiProfiles NOTIFY networkChanged)
    Q_PROPERTY(QString dnsMode READ dnsMode NOTIFY networkChanged)
    Q_PROPERTY(QString wifiBand READ wifiBand NOTIFY networkChanged)
    Q_PROPERTY(QString speedTestState READ speedTestState NOTIFY speedTestChanged)
    Q_PROPERTY(bool speedTestRunning READ speedTestRunning NOTIFY speedTestChanged)
    Q_PROPERTY(double speedTestProgress READ speedTestProgress NOTIFY speedTestChanged)
    Q_PROPERTY(double speedTestPingMs READ speedTestPingMs NOTIFY speedTestChanged)
    Q_PROPERTY(double speedTestJitterMs READ speedTestJitterMs NOTIFY speedTestChanged)
    Q_PROPERTY(double speedTestDownloadMbps READ speedTestDownloadMbps NOTIFY speedTestChanged)
    Q_PROPERTY(double speedTestUploadMbps READ speedTestUploadMbps NOTIFY speedTestChanged)
    Q_PROPERTY(QString speedTestServer READ speedTestServer NOTIFY speedTestChanged)
    Q_PROPERTY(QString speedTestError READ speedTestError NOTIFY speedTestChanged)
    Q_PROPERTY(bool wifiShareLoading READ wifiShareLoading NOTIFY wifiShareChanged)
    Q_PROPERTY(QString wifiShareSsid READ wifiShareSsid NOTIFY wifiShareChanged)
    Q_PROPERTY(QString wifiShareSecurity READ wifiShareSecurity NOTIFY wifiShareChanged)
    Q_PROPERTY(QString wifiSharePassword READ wifiSharePassword NOTIFY wifiShareChanged)
    Q_PROPERTY(QUrl wifiShareQrUrl READ wifiShareQrUrl NOTIFY wifiShareChanged)
    Q_PROPERTY(QString wifiShareError READ wifiShareError NOTIFY wifiShareChanged)

    // Bluetooth
    Q_PROPERTY(bool bluetoothAvailable READ bluetoothAvailable NOTIFY bluetoothChanged)
    Q_PROPERTY(bool bluetoothPowered READ bluetoothPowered NOTIFY bluetoothChanged)
    Q_PROPERTY(bool bluetoothDiscoverable READ bluetoothDiscoverable NOTIFY bluetoothChanged)
    Q_PROPERTY(bool scanningBluetooth READ scanningBluetooth NOTIFY bluetoothChanged)
    Q_PROPERTY(QString bluetoothControllerName READ bluetoothControllerName NOTIFY bluetoothChanged)
    Q_PROPERTY(QVariantList bluetoothDevices READ bluetoothDevices NOTIFY bluetoothChanged)
    Q_PROPERTY(QVariantList discoveredBluetoothDevices READ discoveredBluetoothDevices NOTIFY bluetoothChanged)

    // Sound
    Q_PROPERTY(bool audioAvailable READ audioAvailable NOTIFY soundChanged)
    Q_PROPERTY(int outputVolume READ outputVolume NOTIFY soundChanged)
    Q_PROPERTY(bool outputMuted READ outputMuted NOTIFY soundChanged)
    Q_PROPERTY(int inputVolume READ inputVolume NOTIFY soundChanged)
    Q_PROPERTY(bool inputMuted READ inputMuted NOTIFY soundChanged)
    Q_PROPERTY(QString defaultSink READ defaultSink NOTIFY soundChanged)
    Q_PROPERTY(QString defaultSource READ defaultSource NOTIFY soundChanged)
    Q_PROPERTY(QVariantList audioOutputs READ audioOutputs NOTIFY soundChanged)
    Q_PROPERTY(QVariantList audioInputs READ audioInputs NOTIFY soundChanged)

    // Display
    Q_PROPERTY(QVariantList monitors READ monitors NOTIFY displayChanged)
    Q_PROPERTY(QString displayMode READ displayMode NOTIFY displayChanged)
    Q_PROPERTY(int vrrMode READ vrrMode NOTIFY displayChanged)
    Q_PROPERTY(bool brightnessAvailable READ brightnessAvailable NOTIFY displayChanged)
    Q_PROPERTY(int brightness READ brightness NOTIFY displayChanged)
    Q_PROPERTY(int textSize READ textSize NOTIFY displayChanged)
    Q_PROPERTY(bool nightLightEnabled READ nightLightEnabled NOTIFY displayChanged)
    Q_PROPERTY(int nightLightTemperature READ nightLightTemperature NOTIFY displayChanged)
    Q_PROPERTY(int displayRevertSeconds READ displayRevertSeconds NOTIFY displayRevertChanged)

    // Appearance
    Q_PROPERTY(QString currentTheme READ currentTheme NOTIFY appearanceChanged)
    Q_PROPERTY(QStringList availableThemes READ availableThemes NOTIFY appearanceChanged)
    Q_PROPERTY(QVariantList themeEntries READ themeEntries NOTIFY appearanceChanged)
    Q_PROPERTY(QString currentWallpaperPath READ currentWallpaperPath NOTIFY appearanceChanged)
    Q_PROPERTY(QUrl currentWallpaperUrl READ currentWallpaperUrl NOTIFY appearanceChanged)
    Q_PROPERTY(QString currentWallpaperName READ currentWallpaperName NOTIFY appearanceChanged)
    Q_PROPERTY(bool currentWallpaperIsVideo READ currentWallpaperIsVideo NOTIFY appearanceChanged)
    Q_PROPERTY(QString wallpaperScaling READ wallpaperScaling NOTIFY appearanceChanged)
    Q_PROPERTY(QVariantList availableWallpapers READ availableWallpapers NOTIFY appearanceChanged)
    Q_PROPERTY(QString windowCorners READ windowCorners NOTIFY appearanceChanged)
    Q_PROPERTY(QString windowTransparency READ windowTransparency NOTIFY appearanceChanged)
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled NOTIFY appearanceChanged)
    Q_PROPERTY(QString currentFont READ currentFont NOTIFY appearanceChanged)
    Q_PROPERTY(QStringList availableFonts READ availableFonts NOTIFY appearanceChanged)
    Q_PROPERTY(QString currentIconSet READ currentIconSet NOTIFY appearanceChanged)
    Q_PROPERTY(QStringList availableIconSets READ availableIconSets NOTIFY appearanceChanged)

    // Desktop & Shell
    Q_PROPERTY(bool barVisible READ barVisible NOTIFY shellChanged)
    Q_PROPERTY(QString barPosition READ barPosition NOTIFY shellChanged)
    Q_PROPERTY(QString barBackground READ barBackground NOTIFY shellChanged)
    Q_PROPERTY(QString dockPosition READ dockPosition NOTIFY shellChanged)
    Q_PROPERTY(QString dockVisibility READ dockVisibility NOTIFY shellChanged)
    Q_PROPERTY(bool fullscreenDesktop READ fullscreenDesktop NOTIFY shellChanged)

    // Status Bar Clock Formats
    Q_PROPERTY(QString clockFormat READ clockFormat NOTIFY clockChanged)
    Q_PROPERTY(QString clockVerticalFormat READ clockVerticalFormat NOTIFY clockChanged)
    Q_PROPERTY(bool clockUse12Hour READ clockUse12Hour NOTIFY clockChanged)
    Q_PROPERTY(bool clockShowSeconds READ clockShowSeconds NOTIFY clockChanged)

    // Notifications & Focus
    Q_PROPERTY(bool doNotDisturb READ doNotDisturb NOTIFY notificationsChanged)
    Q_PROPERTY(bool screensaverEnabled READ screensaverEnabled NOTIFY notificationsChanged)
    Q_PROPERTY(bool crashCaptureEnabled READ crashCaptureEnabled NOTIFY notificationsChanged)

    // Power & Battery
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY powerChanged)
    Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY powerChanged)
    Q_PROPERTY(QString batteryStatus READ batteryStatus NOTIFY powerChanged)
    Q_PROPERTY(bool onAcPower READ onAcPower NOTIFY powerChanged)
    Q_PROPERTY(QString powerProfile READ powerProfile NOTIFY powerChanged)
    Q_PROPERTY(QStringList availablePowerProfiles READ availablePowerProfiles NOTIFY powerChanged)
    Q_PROPERTY(bool stayAwake READ stayAwake NOTIFY powerChanged)
    Q_PROPERTY(bool suspendEnabled READ suspendEnabled NOTIFY powerChanged)
    Q_PROPERTY(int idleScreensaverSeconds READ idleScreensaverSeconds NOTIFY powerChanged)
    Q_PROPERTY(int idleLockSeconds READ idleLockSeconds NOTIFY powerChanged)

    // Input & Devices
    Q_PROPERTY(bool touchpadEnabled READ touchpadEnabled NOTIFY inputChanged)
    Q_PROPERTY(bool touchscreenEnabled READ touchscreenEnabled NOTIFY inputChanged)
    Q_PROPERTY(QString keyboardTopRow READ keyboardTopRow NOTIFY inputChanged)
    Q_PROPERTY(double pointerSensitivity READ pointerSensitivity NOTIFY inputChanged)
    Q_PROPERTY(QString accelProfile READ accelProfile NOTIFY inputChanged)
    Q_PROPERTY(double mouseScrollFactor READ mouseScrollFactor NOTIFY inputChanged)
    Q_PROPERTY(bool mouseNaturalScroll READ mouseNaturalScroll NOTIFY inputChanged)
    Q_PROPERTY(bool mouseLeftHanded READ mouseLeftHanded NOTIFY inputChanged)
    Q_PROPERTY(double touchpadScrollFactor READ touchpadScrollFactor NOTIFY inputChanged)
    Q_PROPERTY(bool touchpadNaturalScroll READ touchpadNaturalScroll NOTIFY inputChanged)
    Q_PROPERTY(bool touchpadTapToClick READ touchpadTapToClick NOTIFY inputChanged)
    Q_PROPERTY(bool touchpadDisableWhileTyping READ touchpadDisableWhileTyping NOTIFY inputChanged)
    Q_PROPERTY(QString kbLayout READ kbLayout NOTIFY inputChanged)
    Q_PROPERTY(QString kbVariant READ kbVariant NOTIFY inputChanged)
    Q_PROPERTY(int repeatRate READ repeatRate NOTIFY inputChanged)
    Q_PROPERTY(int repeatDelay READ repeatDelay NOTIFY inputChanged)
    Q_PROPERTY(QVariantList keybindings READ keybindings NOTIFY inputChanged)
    Q_PROPERTY(QVariantList customKeybindings READ customKeybindings NOTIFY inputChanged)

    // Windows & Effects
    Q_PROPERTY(QString workspaceLayout READ workspaceLayout NOTIFY windowsChanged)
    Q_PROPERTY(int gapsIn READ gapsIn NOTIFY windowsChanged)
    Q_PROPERTY(int gapsOut READ gapsOut NOTIFY windowsChanged)
    Q_PROPERTY(int borderSize READ borderSize NOTIFY windowsChanged)
    Q_PROPERTY(int windowRounding READ windowRounding NOTIFY windowsChanged)
    Q_PROPERTY(double activeOpacity READ activeOpacity NOTIFY windowsChanged)
    Q_PROPERTY(double inactiveOpacity READ inactiveOpacity NOTIFY windowsChanged)
    Q_PROPERTY(bool dimInactive READ dimInactive NOTIFY windowsChanged)
    Q_PROPERTY(bool blurEnabled READ blurEnabled NOTIFY windowsChanged)
    Q_PROPERTY(int blurSize READ blurSize NOTIFY windowsChanged)
    Q_PROPERTY(int blurPasses READ blurPasses NOTIFY windowsChanged)
    Q_PROPERTY(bool shadowEnabled READ shadowEnabled NOTIFY windowsChanged)
    Q_PROPERTY(int shadowRange READ shadowRange NOTIFY windowsChanged)

    // Storage & Processes
    Q_PROPERTY(QVariantList storageVolumes READ storageVolumes NOTIFY storageChanged)
    Q_PROPERTY(QVariantList blockDevices READ blockDevices NOTIFY storageChanged)
    Q_PROPERTY(double swapTotalGb READ swapTotalGb NOTIFY storageChanged)
    Q_PROPERTY(double swapUsedGb READ swapUsedGb NOTIFY storageChanged)
    Q_PROPERTY(QString loadAverage READ loadAverage NOTIFY processesChanged)
    Q_PROPERTY(QString processSortBy READ processSortBy NOTIFY processesChanged)
    Q_PROPERTY(QVariantList runningProcesses READ runningProcesses NOTIFY processesChanged)

    // Language & Region
    Q_PROPERTY(QString currentLanguage READ currentLanguage NOTIFY languageChanged)
    Q_PROPERTY(QVariantList availableLanguages READ availableLanguages NOTIFY languageChanged)
    Q_PROPERTY(QString regionFormat READ regionFormat NOTIFY languageChanged)
    Q_PROPERTY(QVariantList availableRegionFormats READ availableRegionFormats NOTIFY languageChanged)
    Q_PROPERTY(QString timezone READ timezone NOTIFY languageChanged)
    Q_PROPERTY(QStringList availableTimezones READ availableTimezones NOTIFY languageChanged)
    Q_PROPERTY(bool ntpEnabled READ ntpEnabled NOTIFY languageChanged)

    // Default Apps, Installed Apps & Plugins
    Q_PROPERTY(QString defaultBrowser READ defaultBrowser NOTIFY defaultsChanged)
    Q_PROPERTY(QString defaultTerminal READ defaultTerminal NOTIFY defaultsChanged)
    Q_PROPERTY(QString defaultEditor READ defaultEditor NOTIFY defaultsChanged)
    Q_PROPERTY(QString defaultDictation READ defaultDictation NOTIFY defaultsChanged)
    Q_PROPERTY(QString defaultAgent READ defaultAgent NOTIFY defaultsChanged)
    Q_PROPERTY(QVariantList installedApps READ installedApps NOTIFY appsChanged)
    Q_PROPERTY(QVariantList shellPlugins READ shellPlugins NOTIFY pluginsChanged)

    // Users & Accounts
    Q_PROPERTY(QString userFullName READ userFullName NOTIFY usersChanged)
    Q_PROPERTY(bool userIsAdmin READ userIsAdmin NOTIFY usersChanged)
    Q_PROPERTY(QString userHomeDir READ userHomeDir NOTIFY usersChanged)
    Q_PROPERTY(QString userShell READ userShell NOTIFY usersChanged)
    Q_PROPERTY(bool hasUserAvatar READ hasUserAvatar NOTIFY usersChanged)
    Q_PROPERTY(QUrl userAvatarUrl READ userAvatarUrl NOTIFY usersChanged)
    Q_PROPERTY(QVariantList userAccounts READ userAccounts NOTIFY usersChanged)

    // About & System
    Q_PROPERTY(QString userName READ userName NOTIFY aboutChanged)
    Q_PROPERTY(QString hostName READ hostName NOTIFY aboutChanged)
    Q_PROPERTY(QString osName READ osName NOTIFY aboutChanged)
    Q_PROPERTY(QString omarchyVersion READ omarchyVersion NOTIFY aboutChanged)
    Q_PROPERTY(QString kernelVersion READ kernelVersion NOTIFY aboutChanged)
    Q_PROPERTY(QString hardwareVendor READ hardwareVendor NOTIFY aboutChanged)
    Q_PROPERTY(QString hardwareModel READ hardwareModel NOTIFY aboutChanged)
    Q_PROPERTY(QString cpuModel READ cpuModel NOTIFY aboutChanged)
    Q_PROPERTY(int cpuCores READ cpuCores NOTIFY aboutChanged)
    Q_PROPERTY(QString gpuModel READ gpuModel NOTIFY aboutChanged)
    Q_PROPERTY(double memoryTotalGb READ memoryTotalGb NOTIFY aboutChanged)
    Q_PROPERTY(double memoryUsedGb READ memoryUsedGb NOTIFY aboutChanged)
    Q_PROPERTY(double diskTotalGb READ diskTotalGb NOTIFY aboutChanged)
    Q_PROPERTY(double diskUsedGb READ diskUsedGb NOTIFY aboutChanged)
    Q_PROPERTY(qint64 uptimeSeconds READ uptimeSeconds NOTIFY aboutChanged)
    Q_PROPERTY(QString updateState READ updateState NOTIFY aboutChanged)
    Q_PROPERTY(QString updateChannel READ updateChannel NOTIFY aboutChanged)
    Q_PROPERTY(QString omarchyUpdateInfo READ omarchyUpdateInfo NOTIFY aboutChanged)
    Q_PROPERTY(int pendingPackageUpdates READ pendingPackageUpdates NOTIFY aboutChanged)
    Q_PROPERTY(QStringList availableUpdates READ availableUpdates NOTIFY aboutChanged)
    Q_PROPERTY(QString updateError READ updateError NOTIFY aboutChanged)
    Q_PROPERTY(qint64 lastUpdateCheckMs READ lastUpdateCheckMs NOTIFY aboutChanged)
    Q_PROPERTY(bool hasWindowsBootEntry READ hasWindowsBootEntry NOTIFY aboutChanged)
    Q_PROPERTY(QString windowsBootNum READ windowsBootNum NOTIFY aboutChanged)

public:
    struct Paths {
        QString shellJson;
        QString togglesDir;
        QString powerSupplyDir;
        QString procMeminfo;
        QString procUptime;
        QString procCpuinfo;
        QString themeCurrentDir;
        QString userBackgroundsDir;
        QString wallpaperStateJson;
        QString scaledWallpaperOutput;
        QString userAppsDir;
        QString systemAppsDir;
        QString etcPasswd;
        QString etcGroup;
        QString userFaceFile;
        QString hyprBindingsLua;
        QString procLoadavg;
        QString userThemesDir;
        QString stockThemesDir;

        static Paths defaults();
    };

    explicit Backend(QObject *parent = nullptr);
    Backend(SystemRunner *runner, const Paths &paths, bool autoRefresh = true, QObject *parent = nullptr,
            FilePicker *filePicker = nullptr);

    void setAvatarProvider(AvatarImageProvider *provider);
    void setQrProvider(QrImageProvider *provider);

    // Getters
    bool busy() const { return m_pendingOps > 0; }
    QString statusKey() const { return m_statusKey; }
    QString statusDetail() const { return m_statusDetail; }
    bool statusIsError() const { return m_statusIsError; }

    bool wifiAvailable() const { return m_wifiAvailable; }
    bool wifiEnabled() const { return m_wifiEnabled; }
    bool scanningWifi() const { return m_scanningWifi; }
    QString activeNetworkSummary() const { return m_activeNetworkSummary; }
    QVariantList networkDevices() const { return m_networkDevices; }
    QVariantList wifiNetworks() const { return m_wifiNetworks; }
    QStringList savedWifiProfiles() const { return m_savedWifiProfiles; }
    QString dnsMode() const { return m_dnsMode; }
    QString wifiBand() const { return m_wifiBand; }
    QString speedTestState() const { return m_speedTest.state(); }
    bool speedTestRunning() const { return m_speedTest.running(); }
    double speedTestProgress() const { return m_speedTest.progress(); }
    double speedTestPingMs() const { return m_speedTest.pingMs(); }
    double speedTestJitterMs() const { return m_speedTest.jitterMs(); }
    double speedTestDownloadMbps() const { return m_speedTest.downloadMbps(); }
    double speedTestUploadMbps() const { return m_speedTest.uploadMbps(); }
    QString speedTestServer() const { return m_speedTest.serverLocation(); }
    QString speedTestError() const { return m_speedTest.errorString(); }
    void setSpeedTestConfig(const SpeedTest::Config &config) { m_speedTest.setConfig(config); }
    bool wifiShareLoading() const { return m_wifiShareLoading; }
    QString wifiShareSsid() const { return m_wifiShareSsid; }
    QString wifiShareSecurity() const { return m_wifiShareSecurity; }
    QString wifiSharePassword() const { return m_wifiSharePassword; }
    QUrl wifiShareQrUrl() const { return m_wifiShareQrUrl; }
    QString wifiShareError() const { return m_wifiShareError; }

    bool bluetoothAvailable() const { return m_bluetoothAvailable; }
    bool bluetoothPowered() const { return m_bluetoothPowered; }
    bool bluetoothDiscoverable() const { return m_bluetoothDiscoverable; }
    bool scanningBluetooth() const { return m_scanningBluetooth; }
    QString bluetoothControllerName() const { return m_bluetoothControllerName; }
    QVariantList bluetoothDevices() const { return m_bluetoothDevices; }
    QVariantList discoveredBluetoothDevices() const { return m_discoveredBluetoothDevices; }

    bool audioAvailable() const { return m_audioAvailable; }
    int outputVolume() const { return m_outputVolume; }
    bool outputMuted() const { return m_outputMuted; }
    int inputVolume() const { return m_inputVolume; }
    bool inputMuted() const { return m_inputMuted; }
    QString defaultSink() const { return m_defaultSink; }
    QString defaultSource() const { return m_defaultSource; }
    QVariantList audioOutputs() const { return m_audioOutputs; }
    QVariantList audioInputs() const { return m_audioInputs; }

    QVariantList monitors() const { return m_monitors; }
    QString displayMode() const { return m_displayMode; }
    int vrrMode() const { return m_vrrMode; }
    bool brightnessAvailable() const { return m_brightnessAvailable; }
    int brightness() const { return m_brightness; }
    int textSize() const { return m_textSize; }
    bool nightLightEnabled() const { return m_nightLightEnabled; }
    int nightLightTemperature() const { return m_nightLightTemperature; }
    int displayRevertSeconds() const { return m_displayRevertSeconds; }

    QString currentTheme() const { return m_currentTheme; }
    QStringList availableThemes() const { return m_availableThemes; }
    QVariantList themeEntries() const { return m_themeEntries; }
    QString currentWallpaperPath() const { return m_currentWallpaperPath; }
    QUrl currentWallpaperUrl() const { return m_currentWallpaperUrl; }
    QString currentWallpaperName() const { return m_currentWallpaperName; }
    bool currentWallpaperIsVideo() const { return m_currentWallpaperIsVideo; }
    QString wallpaperScaling() const { return m_wallpaperScaling; }
    QVariantList availableWallpapers() const { return m_availableWallpapers; }
    QString windowCorners() const { return m_windowCorners; }
    QString windowTransparency() const { return m_windowTransparency; }
    bool animationsEnabled() const { return m_animationsEnabled; }
    QString currentFont() const { return m_currentFont; }
    QStringList availableFonts() const { return m_availableFonts; }
    QString currentIconSet() const { return m_currentIconSet; }
    QStringList availableIconSets() const { return m_availableIconSets; }

    bool barVisible() const { return m_barVisible; }
    QString barPosition() const { return m_barPosition; }
    QString barBackground() const { return m_barBackground; }
    QString dockPosition() const { return m_dockPosition; }
    QString dockVisibility() const { return m_dockVisibility; }
    bool fullscreenDesktop() const { return m_fullscreenDesktop; }

    QString clockFormat() const { return m_clockFormat; }
    QString clockVerticalFormat() const { return m_clockVerticalFormat; }
    bool clockUse12Hour() const { return isClockFormat12Hour(m_clockFormat); }
    bool clockShowSeconds() const { return clockFormatHasSeconds(m_clockFormat); }

    bool doNotDisturb() const { return m_doNotDisturb; }
    bool screensaverEnabled() const { return m_screensaverEnabled; }
    bool crashCaptureEnabled() const { return m_crashCaptureEnabled; }

    bool hasBattery() const { return m_hasBattery; }
    int batteryPercent() const { return m_batteryPercent; }
    QString batteryStatus() const { return m_batteryStatus; }
    bool onAcPower() const { return m_onAcPower; }
    QString powerProfile() const { return m_powerProfile; }
    QStringList availablePowerProfiles() const { return m_availablePowerProfiles; }
    bool stayAwake() const { return m_stayAwake; }
    bool suspendEnabled() const { return m_suspendEnabled; }
    int idleScreensaverSeconds() const { return m_idleScreensaverSeconds; }
    int idleLockSeconds() const { return m_idleLockSeconds; }

    bool touchpadEnabled() const { return m_touchpadEnabled; }
    bool touchscreenEnabled() const { return m_touchscreenEnabled; }
    QString keyboardTopRow() const { return m_keyboardTopRow; }
    double pointerSensitivity() const { return m_pointerSensitivity; }
    QString accelProfile() const { return m_accelProfile; }
    double mouseScrollFactor() const { return m_mouseScrollFactor; }
    bool mouseNaturalScroll() const { return m_mouseNaturalScroll; }
    bool mouseLeftHanded() const { return m_mouseLeftHanded; }
    double touchpadScrollFactor() const { return m_touchpadScrollFactor; }
    bool touchpadNaturalScroll() const { return m_touchpadNaturalScroll; }
    bool touchpadTapToClick() const { return m_touchpadTapToClick; }
    bool touchpadDisableWhileTyping() const { return m_touchpadDisableWhileTyping; }
    QString kbLayout() const { return m_kbLayout; }
    QString kbVariant() const { return m_kbVariant; }
    int repeatRate() const { return m_repeatRate; }
    int repeatDelay() const { return m_repeatDelay; }
    QVariantList keybindings() const { return m_keybindings; }
    QVariantList customKeybindings() const { return m_customKeybindings; }

    QString workspaceLayout() const { return m_workspaceLayout; }
    int gapsIn() const { return m_gapsIn; }
    int gapsOut() const { return m_gapsOut; }
    int borderSize() const { return m_borderSize; }
    int windowRounding() const { return m_windowRounding; }
    double activeOpacity() const { return m_activeOpacity; }
    double inactiveOpacity() const { return m_inactiveOpacity; }
    bool dimInactive() const { return m_dimInactive; }
    bool blurEnabled() const { return m_blurEnabled; }
    int blurSize() const { return m_blurSize; }
    int blurPasses() const { return m_blurPasses; }
    bool shadowEnabled() const { return m_shadowEnabled; }
    int shadowRange() const { return m_shadowRange; }

    QVariantList storageVolumes() const { return m_storageVolumes; }
    QVariantList blockDevices() const { return m_blockDevices; }
    double swapTotalGb() const { return m_swapTotalGb; }
    double swapUsedGb() const { return m_swapUsedGb; }
    QString loadAverage() const { return m_loadAverage; }
    QString processSortBy() const { return m_processSortBy; }
    QVariantList runningProcesses() const { return m_runningProcesses; }

    QString currentLanguage() const { return m_currentLanguage; }
    QVariantList availableLanguages() const { return m_availableLanguages; }
    QString regionFormat() const { return m_regionFormat; }
    QVariantList availableRegionFormats() const { return m_availableRegionFormats; }
    QString timezone() const { return m_timezone; }
    QStringList availableTimezones() const { return m_availableTimezones; }
    bool ntpEnabled() const { return m_ntpEnabled; }

    QString defaultBrowser() const { return m_defaultBrowser; }
    QString defaultTerminal() const { return m_defaultTerminal; }
    QString defaultEditor() const { return m_defaultEditor; }
    QString defaultDictation() const { return m_defaultDictation; }
    QString defaultAgent() const { return m_defaultAgent; }
    QVariantList installedApps() const { return m_installedApps; }
    QVariantList shellPlugins() const { return m_shellPlugins; }

    QString userFullName() const { return m_userFullName; }
    bool userIsAdmin() const { return m_userIsAdmin; }
    QString userHomeDir() const { return m_userHomeDir; }
    QString userShell() const { return m_userShell; }
    bool hasUserAvatar() const { return m_hasUserAvatar; }
    QUrl userAvatarUrl() const { return m_userAvatarUrl; }
    QVariantList userAccounts() const { return m_userAccounts; }

    QString userName() const { return m_userName; }
    QString hostName() const { return m_hostName; }
    QString osName() const { return m_osName; }
    QString omarchyVersion() const { return m_omarchyVersion; }
    QString kernelVersion() const { return m_kernelVersion; }
    QString hardwareVendor() const { return m_hardwareVendor; }
    QString hardwareModel() const { return m_hardwareModel; }
    QString cpuModel() const { return m_cpuModel; }
    int cpuCores() const { return m_cpuCores; }
    QString gpuModel() const { return m_gpuModel; }
    double memoryTotalGb() const { return m_memoryTotalGb; }
    double memoryUsedGb() const { return m_memoryUsedGb; }
    double diskTotalGb() const { return m_diskTotalGb; }
    double diskUsedGb() const { return m_diskUsedGb; }
    qint64 uptimeSeconds() const { return m_uptimeSeconds; }
    QString updateState() const { return m_updateState; }
    QString updateChannel() const { return m_updateChannel; }
    QString omarchyUpdateInfo() const { return m_omarchyUpdateInfo; }
    int pendingPackageUpdates() const { return m_pendingPackageUpdates; }
    QStringList availableUpdates() const { return m_availableUpdates; }
    QString updateError() const { return m_updateError; }
    qint64 lastUpdateCheckMs() const { return m_lastUpdateCheckMs; }
    bool hasWindowsBootEntry() const { return !m_windowsBootNum.isEmpty(); }
    QString windowsBootNum() const { return m_windowsBootNum; }

    // Invokable actions
    Q_INVOKABLE void dismissStatus();
    Q_INVOKABLE void refreshStartup();
    Q_INVOKABLE void refreshAll();
    Q_INVOKABLE void refreshSection(const QString &sectionId);
    Q_INVOKABLE void ensureSectionLoaded(const QString &sectionId);

    // Network
    Q_INVOKABLE void setWifiEnabled(bool enabled);
    Q_INVOKABLE void scanWifi();
    Q_INVOKABLE void connectWifi(const QString &ssid, const QString &password = {});
    Q_INVOKABLE void forgetWifiNetwork(const QString &ssid);
    Q_INVOKABLE void disconnectDevice(const QString &device);
    Q_INVOKABLE void copyText(const QString &text, const QString &statusKey = {});
    Q_INVOKABLE void setDnsMode(const QString &mode);
    Q_INVOKABLE void setWifiBand(const QString &band);
    Q_INVOKABLE void restartService(const QString &service);
    Q_INVOKABLE void startSpeedTest();
    Q_INVOKABLE void cancelSpeedTest();
    Q_INVOKABLE void loadWifiShare(const QString &device = {}, const QString &ssid = {});
    Q_INVOKABLE void copyWifiPassword();
    Q_INVOKABLE void clearWifiShare();

    // Bluetooth
    Q_INVOKABLE void setBluetoothPowered(bool enabled);
    Q_INVOKABLE void setBluetoothDiscoverable(bool enabled);
    Q_INVOKABLE void scanBluetooth();
    Q_INVOKABLE void connectBluetoothDevice(const QString &address);
    Q_INVOKABLE void disconnectBluetoothDevice(const QString &address);
    Q_INVOKABLE void pairBluetoothDevice(const QString &address);
    Q_INVOKABLE void removeBluetoothDevice(const QString &address);

    // Sound
    Q_INVOKABLE void setOutputVolume(int percent);
    Q_INVOKABLE void setOutputMuted(bool muted);
    Q_INVOKABLE void setInputVolume(int percent);
    Q_INVOKABLE void setInputMuted(bool muted);
    Q_INVOKABLE void setDefaultOutput(const QString &name);
    Q_INVOKABLE void setDefaultInput(const QString &name);
    Q_INVOKABLE void switchAudioOutput();

    // Display
    Q_INVOKABLE void setBrightness(int percent);
    Q_INVOKABLE void setTextSize(int size);
    Q_INVOKABLE void resetTextSize();
    Q_INVOKABLE void setNightLightEnabled(bool enabled);
    Q_INVOKABLE void setNightLightTemperature(int kelvin);
    Q_INVOKABLE void setMonitorScale(const QString &monitor, double scale);
    Q_INVOKABLE void setMonitorRotation(const QString &monitor, int degrees);
    Q_INVOKABLE void setMonitorMode(const QString &monitor, const QString &mode);
    Q_INVOKABLE void setVrrMode(int mode);
    Q_INVOKABLE void setDisplayMode(const QString &mode);
    Q_INVOKABLE void confirmDisplayChanges();
    Q_INVOKABLE void revertDisplayChanges();

    // Appearance
    Q_INVOKABLE void setTheme(const QString &name);
    Q_INVOKABLE void installTheme(const QString &source);
    Q_INVOKABLE void updateThemes();
    Q_INVOKABLE void nextWallpaper();
    Q_INVOKABLE void setWallpaper(const QString &path);
    Q_INVOKABLE void setWallpaperScaling(const QString &mode);
    Q_INVOKABLE void chooseWallpaperFile(const QString &title);
    Q_INVOKABLE void setWindowCorners(const QString &mode);
    Q_INVOKABLE void setWindowTransparency(const QString &mode);
    Q_INVOKABLE void setAnimationsEnabled(bool enabled);
    Q_INVOKABLE void setFont(const QString &font);
    Q_INVOKABLE void setIconSet(const QString &iconSet);

    // Desktop & Shell
    Q_INVOKABLE void setBarVisible(bool visible);
    Q_INVOKABLE void setBarPosition(const QString &position);
    Q_INVOKABLE void setBarBackground(const QString &background);
    Q_INVOKABLE void setDockPosition(const QString &position);
    Q_INVOKABLE void setDockVisibility(const QString &visibility);
    Q_INVOKABLE void setFullscreenDesktop(bool enabled);
    Q_INVOKABLE void restartShell();

    // Status Bar Clock Formats
    Q_INVOKABLE void setClockFormat(const QString &format);
    Q_INVOKABLE void setClockVerticalFormat(const QString &format);
    Q_INVOKABLE void setClockUse12Hour(bool use12Hour);
    Q_INVOKABLE void setClockShowSeconds(bool showSeconds);
    Q_INVOKABLE QString previewClockFormat(const QString &format) const;

    // Notifications & Focus
    Q_INVOKABLE void setDoNotDisturb(bool enabled);
    Q_INVOKABLE void setScreensaverEnabled(bool enabled);
    Q_INVOKABLE void setCrashCaptureEnabled(bool enabled);

    // Power & Battery
    Q_INVOKABLE void setPowerProfile(const QString &profile);
    Q_INVOKABLE void setStayAwake(bool enabled);
    Q_INVOKABLE void setSuspendEnabled(bool enabled);
    Q_INVOKABLE void setIdleTimers(int screensaverSeconds, int lockSeconds);

    // Input & Devices
    Q_INVOKABLE void setTouchpadEnabled(bool enabled);
    Q_INVOKABLE void setTouchscreenEnabled(bool enabled);
    Q_INVOKABLE void setKeyboardTopRow(const QString &mode);
    Q_INVOKABLE void setPointerSensitivity(double sensitivity);
    Q_INVOKABLE void setAccelProfile(const QString &profile);
    Q_INVOKABLE void setMouseScrollFactor(double factor);
    Q_INVOKABLE void setMouseNaturalScroll(bool enabled);
    Q_INVOKABLE void setMouseLeftHanded(bool enabled);
    Q_INVOKABLE void setTouchpadScrollFactor(double factor);
    Q_INVOKABLE void setTouchpadNaturalScroll(bool enabled);
    Q_INVOKABLE void setTouchpadTapToClick(bool enabled);
    Q_INVOKABLE void setTouchpadDisableWhileTyping(bool enabled);
    Q_INVOKABLE void resetPointerSettings();
    Q_INVOKABLE void setKeyboardLayout(const QString &layout, const QString &variant = {});
    Q_INVOKABLE void setRepeatRate(int rate);
    Q_INVOKABLE void setRepeatDelay(int delay);
    Q_INVOKABLE void addCustomKeybinding(const QString &keys, const QString &description, const QString &command);
    Q_INVOKABLE void removeCustomKeybinding(int index);

    // Windows & Effects
    Q_INVOKABLE void setWorkspaceLayout(const QString &layout);
    Q_INVOKABLE void setGapsIn(int px);
    Q_INVOKABLE void setGapsOut(int px);
    Q_INVOKABLE void setBorderSize(int px);
    Q_INVOKABLE void setWindowRounding(int px);
    Q_INVOKABLE void setActiveOpacity(double opacity);
    Q_INVOKABLE void setInactiveOpacity(double opacity);
    Q_INVOKABLE void setDimInactive(bool enabled);
    Q_INVOKABLE void setBlurEnabled(bool enabled);
    Q_INVOKABLE void setBlurSize(int size);
    Q_INVOKABLE void setBlurPasses(int passes);
    Q_INVOKABLE void setShadowEnabled(bool enabled);
    Q_INVOKABLE void setShadowRange(int range);
    Q_INVOKABLE void resetWindowsSettings();

    // Storage & Processes
    Q_INVOKABLE void mountBlockDevice(const QString &device);
    Q_INVOKABLE void unmountBlockDevice(const QString &device);
    Q_INVOKABLE void createSnapshot();
    Q_INVOKABLE void setProcessSortBy(const QString &sortBy);
    Q_INVOKABLE void terminateProcess(int pid);
    Q_INVOKABLE void refreshProcessesOnly();
    Q_INVOKABLE void refreshBatteryOnly();

    // Language & Region
    Q_INVOKABLE void setLanguage(const QString &code);
    Q_INVOKABLE void setRegionFormat(const QString &code);
    Q_INVOKABLE void setTimezone(const QString &tz);
    Q_INVOKABLE void setNtpEnabled(bool enabled);

    // Default Apps, Installed Apps & Plugins
    Q_INVOKABLE void setDefaultBrowser(const QString &browser);
    Q_INVOKABLE void setDefaultTerminal(const QString &terminal);
    Q_INVOKABLE void setDefaultEditor(const QString &editor);
    Q_INVOKABLE void setDefaultDictation(const QString &dictation);
    Q_INVOKABLE void setDefaultAgent(const QString &agent);
    Q_INVOKABLE void launchApp(const QString &desktopId);
    Q_INVOKABLE void removeUserApp(const QString &desktopId, const QString &kind, const QString &name);
    Q_INVOKABLE void setPluginEnabled(const QString &pluginId, bool enabled);
    Q_INVOKABLE void installPluginFromGit(const QString &gitUrl);
    Q_INVOKABLE void updatePlugin(const QString &pluginId = {});
    Q_INVOKABLE void removePlugin(const QString &pluginId);
    Q_INVOKABLE void clonePlugin(const QString &pluginId);
    Q_INVOKABLE void reloadPlugins();

    // Users & Accounts
    Q_INVOKABLE void chooseUserAvatar(const QString &title);
    Q_INVOKABLE void setUserAvatar(const QString &imagePath);
    Q_INVOKABLE void removeUserAvatar();
    Q_INVOKABLE void updateUserFullName(const QString &username, const QString &fullName);
    Q_INVOKABLE void changeUserPassword(const QString &username, const QString &newPassword);
    Q_INVOKABLE void createUserAccount(const QString &username, const QString &fullName, bool isAdmin,
                                       const QString &password);
    Q_INVOKABLE void setUserAdmin(const QString &username, bool isAdmin);
    Q_INVOKABLE void deleteUserAccount(const QString &username, bool deleteHome);
    Q_INVOKABLE void launchSecuritySetup(const QString &kind);

    // System Power & Update Actions
    Q_INVOKABLE void systemAction(const QString &action);
    Q_INVOKABLE void rebootToWindows();
    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void runSystemUpdate();
    Q_INVOKABLE void setUpdateChannel(const QString &channel);
    Q_INVOKABLE void updateFirmware();
    Q_INVOKABLE void copySystemInfo();

    // Pure parsing helpers exposed for thorough unit testing
    static QStringList splitNmcliLine(const QString &line);
    static QVariantList parseWifiList(const QString &output, const QSet<QString> &savedProfiles = {});
    static QVariantList parseNetworkDevices(const QString &output);
    static QHash<QString, QVariantMap> parseDeviceDetails(const QString &output);
    static QString parseWifiBandStatus(const QString &output);
    static QVariantMap parseWifiShowPassword(const QString &output);
    static bool isClockFormat12Hour(const QString &format);
    static bool clockFormatHasSeconds(const QString &format);
    static QString convertClockFormat12Hour(const QString &format, bool use12Hour);
    static QString convertClockFormatSeconds(const QString &format, bool showSeconds);
    static QString formatClockPreview(const QString &format, const QDateTime &dt);
    static QVariantList parseCustomBindingsLua(const QString &content);
    static QString escapeWifiQrField(const QString &value);
    static QString buildWifiQrPayload(const QString &ssid, const QString &security,
                                      const QString &password, bool hidden = false);
    static QVariantList parseAudioDevices(const QString &jsonOutput, const QString &defaultName, bool skipMonitors);
    static bool parseWpctlVolume(const QString &output, int *percent, bool *muted);
    static QVariantList parseMonitors(const QString &jsonOutput);
    static QString inferDisplayMode(const QVariantList &monitors);
    static QImage composeScaledWallpaper(const QImage &src, const QSize &targetSize, const QString &mode,
                                         const QColor &bgColor);
    static QImage composeSquareAvatar(const QImage &src, int size = 512);
    static QVariantMap parseDesktopFile(const QString &filePath, const QString &source);
    static QVariantList parsePluginsJson(const QString &jsonOutput);
    static QVariantList parseUsersFromPasswd(const QString &passwdContent, const QString &groupContent,
                                             const QString &currentUser, int avatarRev);
    static QString extractThemeRepoUrl(const QString &input);
    static QVariantMap inspectThemeEntry(const QString &themeName, const QString &userThemesDir,
                                         const QString &stockThemesDir);
    static QVariantList parseKeybindingsOutput(const QString &output);
    static QVariantList parseBlockDevicesJson(const QString &jsonOutput);
    static QVariantList parseProcessesOutput(const QString &output);
    static QString parseWindowsBootEntry(const QString &efibootmgrOutput);

signals:
    void busyChanged();
    void statusChanged();
    void networkChanged();
    void speedTestChanged();
    void wifiShareChanged();
    void bluetoothChanged();
    void soundChanged();
    void displayChanged();
    void displayRevertChanged();
    void appearanceChanged();
    void shellChanged();
    void clockChanged();
    void notificationsChanged();
    void powerChanged();
    void inputChanged();
    void windowsChanged();
    void storageChanged();
    void processesChanged();
    void languageChanged();
    void defaultsChanged();
    void appsChanged();
    void pluginsChanged();
    void usersChanged();
    void aboutChanged();

private:
    void initWatchers();
    void rearmWatchers();
    void onWatchedPathChanged(const QString &path);
    void markSelfWrite();
    void runQuery(const QString &program, const QStringList &args, SystemRunner::Callback callback, int timeoutMs = 10000);
    void runAction(const QString &program, const QStringList &args, const QString &successKey,
                   const QString &refreshTarget, int timeoutMs = 15000);
    struct CommandStep {
        QString program;
        QStringList args;
        bool ignoreFailure = false;
    };
    void runSequence(const QList<CommandStep> &steps, const QString &successKey,
                     const QString &refreshTarget, int timeoutMs = 15000);
    bool launchInTerminal(const QString &presentationCmd, const QStringList &fallbackArgs);
    void setStatus(const QString &key, const QString &detail, bool isError);

    void refreshNetwork(bool rescanWifi = false);
    void refreshBluetooth();
    void refreshSound();
    void refreshDisplay();
    void refreshAppearance();
    void refreshShell();
    void refreshNotifications();
    void refreshPower();
    void refreshInput();
    void refreshWindows();
    void refreshStorage();
    void refreshProcesses();
    void savePointerLuaOverride();
    void saveKeyboardLuaOverride();
    void saveWindowsLuaOverride();
    void applyHyprPointerOption(const QString &luaExpr);
    void applyHyprKeyboardOption(const QString &luaExpr);
    void applyHyprWindowsOption(const QString &luaExpr);
    bool updateShellJson(const std::function<void(QJsonObject &)> &mutator);
    void refreshLanguage();
    void refreshDefaults();
    void refreshApps();
    void refreshPlugins();
    void refreshUsers();
    void refreshAbout();
    void runPrivilegedWithInput(const QString &polkitCmd, const QString &reason, const QStringList &pkexecArgs,
                                const QByteArray &stdinData, const QString &successKey, const QString &refreshTarget);
    void readLocalToggles();
    void readBatteryInfo();
    void readIdleTimers();
    void readNightLightConfig();
    void saveNightLightConfig(int kelvin);
    void readClockConfig();
    bool writeClockConfig(const QString &format, const QString &verticalFormat);
    void readCustomKeybindings();
    void readProcStats();
    void readWallpaperInfo();
    void applyWallpaperWithScaling(const QString &sourcePath, const QString &scalingMode);
    void saveWallpaperState(const QString &sourcePath, const QString &scalingMode);
    void rebuildBluetoothDevices();
    void mergeNetworkDeviceDetails();
    void startDisplayRevertCountdown(const QString &kind, const QString &prevDisplayMode,
                                     const QString &monitor, const QString &prevMode, int prevRotation);

    SystemRunner *m_runner = nullptr;
    FilePicker *m_filePicker = nullptr;
    AvatarImageProvider *m_avatarProvider = nullptr;
    QrImageProvider *m_qrProvider = nullptr;
    Paths m_paths;
    QFileSystemWatcher m_watcher;
    QTimer m_watchDebounce;
    QTimer m_statusTimer;
    QElapsedTimer m_selfWriteTimer;
    bool m_dirtyShell = false;
    bool m_dirtyTheme = false;
    bool m_dirtyToggles = false;
    QSet<QString> m_loadedSections;

    int m_pendingOps = 0;
    QString m_statusKey;
    QString m_statusDetail;
    bool m_statusIsError = false;

    // Network
    bool m_wifiAvailable = false;
    bool m_wifiEnabled = false;
    bool m_scanningWifi = false;
    QString m_activeNetworkSummary;
    QVariantList m_networkDevices;
    QHash<QString, QVariantMap> m_deviceDetails;
    QVariantList m_wifiNetworks;
    QStringList m_savedWifiProfiles;
    QString m_rawWifiListOutput;
    QString m_dnsMode = "DHCP";
    QString m_wifiBand = "auto";
    SpeedTest m_speedTest;
    bool m_wifiShareLoading = false;
    QString m_wifiShareSsid;
    QString m_wifiShareSecurity;
    QString m_wifiSharePassword;
    QUrl m_wifiShareQrUrl;
    QString m_wifiShareError;
    int m_wifiShareRevision = 0;

    // Bluetooth
    bool m_bluetoothAvailable = false;
    bool m_bluetoothPowered = false;
    bool m_bluetoothDiscoverable = false;
    bool m_scanningBluetooth = false;
    QString m_bluetoothControllerName;
    QVariantMap m_pairedBt;
    QVariantMap m_allBt;
    QSet<QString> m_connectedBt;
    QVariantList m_bluetoothDevices;
    QVariantList m_discoveredBluetoothDevices;

    // Sound
    bool m_audioAvailable = false;
    int m_outputVolume = 50;
    bool m_outputMuted = false;
    int m_inputVolume = 50;
    bool m_inputMuted = false;
    QString m_defaultSink;
    QString m_defaultSource;
    QString m_rawSinksJson;
    QString m_rawSourcesJson;
    QVariantList m_audioOutputs;
    QVariantList m_audioInputs;

    // Display
    QVariantList m_monitors;
    QString m_displayMode = "primary";
    int m_vrrMode = 0;
    bool m_brightnessAvailable = false;
    int m_brightness = 100;
    int m_textSize = 12;
    bool m_nightLightEnabled = false;
    int m_nightLightTemperature = 4000;
    QTimer m_displayRevertTimer;
    int m_displayRevertSeconds = 0;
    QString m_revertKind;
    QString m_revertDisplayMode;
    QString m_revertMonitor;
    QString m_revertMonitorMode;
    int m_revertMonitorRotation = 0;

    // Appearance
    QString m_currentTheme;
    QStringList m_availableThemes;
    QVariantList m_themeEntries;
    QString m_currentWallpaperPath;
    QUrl m_currentWallpaperUrl;
    QString m_currentWallpaperName;
    bool m_currentWallpaperIsVideo = false;
    QString m_wallpaperScaling = "fill";
    QVariantList m_availableWallpapers;
    int m_wallpaperRevision = 0;
    QString m_windowCorners = "rounded";
    QString m_windowTransparency = "opaque";
    bool m_animationsEnabled = true;
    QString m_currentFont;
    QStringList m_availableFonts;
    QString m_currentIconSet;
    QStringList m_availableIconSets;

    // Desktop & Shell
    bool m_barVisible = true;
    QString m_barPosition = "top";
    QString m_barBackground = "opaque";
    QString m_dockPosition = "bottom";
    QString m_dockVisibility = "first-app";
    bool m_fullscreenDesktop = false;

    // Status Bar Clock Formats
    QString m_clockFormat = "dddd HH:mm";
    QString m_clockVerticalFormat = "HH\n—\nmm";

    // Notifications & Focus
    bool m_doNotDisturb = false;
    bool m_screensaverEnabled = true;
    bool m_crashCaptureEnabled = true;

    // Power & Battery
    bool m_hasBattery = false;
    int m_batteryPercent = 0;
    QString m_batteryStatus;
    bool m_onAcPower = false;
    QString m_powerProfile = "balanced";
    QStringList m_availablePowerProfiles;
    bool m_stayAwake = false;
    bool m_suspendEnabled = true;
    int m_idleScreensaverSeconds = 300;
    int m_idleLockSeconds = 600;

    // Input & Devices
    bool m_touchpadEnabled = true;
    bool m_touchscreenEnabled = true;
    QString m_keyboardTopRow = "unsupported";
    double m_pointerSensitivity = 0.0;
    QString m_accelProfile = "adaptive";
    double m_mouseScrollFactor = 1.0;
    bool m_mouseNaturalScroll = false;
    bool m_mouseLeftHanded = false;
    double m_touchpadScrollFactor = 0.4;
    bool m_touchpadNaturalScroll = false;
    bool m_touchpadTapToClick = true;
    bool m_touchpadDisableWhileTyping = true;
    QString m_kbLayout = "us";
    QString m_kbVariant;
    int m_repeatRate = 40;
    int m_repeatDelay = 250;
    QVariantList m_keybindings;
    QVariantList m_customKeybindings;

    // Windows & Effects
    QString m_workspaceLayout = "dwindle";
    int m_gapsIn = 5;
    int m_gapsOut = 10;
    int m_borderSize = 2;
    int m_windowRounding = 6;
    double m_activeOpacity = 1.0;
    double m_inactiveOpacity = 1.0;
    bool m_dimInactive = false;
    bool m_blurEnabled = true;
    int m_blurSize = 8;
    int m_blurPasses = 1;
    bool m_shadowEnabled = true;
    int m_shadowRange = 16;

    // Storage & Processes
    QVariantList m_storageVolumes;
    QVariantList m_blockDevices;
    double m_swapTotalGb = 0.0;
    double m_swapUsedGb = 0.0;
    QString m_loadAverage;
    QString m_processSortBy = "cpu";
    QVariantList m_runningProcesses;

    // Language & Region
    QString m_currentLanguage = "en";
    QVariantList m_availableLanguages;
    QString m_regionFormat = "default";
    QVariantList m_availableRegionFormats;
    QString m_timezone;
    QStringList m_availableTimezones;
    bool m_ntpEnabled = true;

    // Default Apps, Installed Apps & Plugins
    QString m_defaultBrowser;
    QString m_defaultTerminal;
    QString m_defaultEditor;
    QString m_defaultDictation;
    QString m_defaultAgent;
    QVariantList m_installedApps;
    QVariantList m_shellPlugins;

    // Users & Accounts
    QString m_userFullName;
    bool m_userIsAdmin = false;
    QString m_userHomeDir;
    QString m_userShell;
    bool m_hasUserAvatar = false;
    QUrl m_userAvatarUrl;
    int m_avatarRevision = 0;
    QVariantList m_userAccounts;

    // About & System
    QString m_userName;
    QString m_hostName;
    QString m_osName = "Omarchy";
    QString m_omarchyVersion;
    QString m_kernelVersion;
    QString m_hardwareVendor;
    QString m_hardwareModel;
    QString m_cpuModel;
    int m_cpuCores = 0;
    QString m_gpuModel;
    double m_memoryTotalGb = 0.0;
    double m_memoryUsedGb = 0.0;
    double m_diskTotalGb = 0.0;
    double m_diskUsedGb = 0.0;
    qint64 m_uptimeSeconds = 0;
    QString m_updateState = "idle";
    QString m_updateChannel;
    QString m_omarchyUpdateInfo;
    int m_pendingPackageUpdates = 0;
    QStringList m_availableUpdates;
    QString m_updateError;
    qint64 m_lastUpdateCheckMs = 0;
    QString m_windowsBootNum;
};
