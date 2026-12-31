import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1100
    height: 760
    minimumWidth: 780
    minimumHeight: 540
    visible: true
    title: qsTr("Settings")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property int currentPage: 0
    property string searchQuery: ""
    property bool searchManuallyStepped: false
    readonly property string currentCategoryId: categories[currentPage].id

    readonly property bool modalOpen: help.visible
                                      || networkDialogs.anyOpened
                                      || userDialogs.anyOpened
                                      || systemDialogs.anyOpened

    readonly property bool otherInputFocused: appsPage.hasFocusInput
                                              || inputPage.hasFocusInput
                                              || storagePage.hasFocusInput
                                              || languagePage.hasFocusInput

    // Type-to-search and global shortcuts defer while editing any text field or modal dialog.
    readonly property bool typing: searchField.inputActiveFocus
                                   || otherInputFocused
                                   || modalOpen

    function ensureRootFocus() {
        if (!win.visible || win.modalOpen)
            return
        const f = win.activeFocusItem
        if (f === null || f.parent === null || f === win.contentItem)
            rootItem.forceActiveFocus()
    }

    function isTypeToSearchKey(event) {
        if (win.typing)
            return false
        if ((event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) !== 0)
            return false
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab
                || event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                || event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace
                || event.key === Qt.Key_Delete)
            return false
        const text = event.text || ""
        if (text.length === 0)
            return false
        if (/^[\x00-\x1F\x7F\s]+$/.test(text))
            return false
        if (text === "?" || text === "/")
            return false
        const focused = win.activeFocusItem
        if (focused && (focused.cursorPosition !== undefined || focused.readOnly !== undefined))
            return false
        return true
    }

    onActiveFocusItemChanged: ensureRootFocus()
    onModalOpenChanged: {
        if (!modalOpen)
            ensureRootFocus()
    }

    readonly property var categories: [
        {
            id: "network",
            icon: "network",
            color: theme.colors.blue || theme.accent,
            groupBreak: false,
            title: qsTr("Wi-Fi & Network"),
            subtitle: qsTr("Wireless connections, Ethernet interfaces, DNS, and Wi-Fi band"),
            keywords: "wifi wi-fi wireless network internet ethernet dns cloudflare google band ip mac speed speedtest bandwidth ping latency download upload mbps qr qrcode share forget"
        },
        {
            id: "bluetooth",
            icon: "bluetooth",
            color: theme.colors.cyan || theme.accent,
            groupBreak: false,
            title: qsTr("Bluetooth"),
            subtitle: qsTr("Paired accessories, wireless audio, and device visibility"),
            keywords: "bluetooth pair scan headphones mouse keyboard discoverable wireless forget"
        },
        {
            id: "sound",
            icon: "sound",
            color: theme.colors.red || theme.accent,
            groupBreak: true,
            title: qsTr("Sound"),
            subtitle: qsTr("Output volume, microphone level, and active audio devices"),
            keywords: "sound audio volume speaker headphones microphone mic mute pipewire output input"
        },
        {
            id: "display",
            icon: "display",
            color: theme.colors.yellow || theme.accent,
            groupBreak: false,
            title: qsTr("Display"),
            subtitle: qsTr("Monitors, brightness, Night Light, scaling, and text size"),
            keywords: "display monitor screen brightness night light warm scale rotation resolution vrr text size font primary secondary mirror duplicate extend single"
        },
        {
            id: "appearance",
            icon: "appearance",
            color: theme.colors.magenta || theme.accent,
            groupBreak: false,
            title: qsTr("Appearance"),
            subtitle: qsTr("Themes, wallpapers, window corners, transparency, fonts, and icons"),
            keywords: "appearance theme wallpaper background scaling fill fit stretch center tile dark light corners rounded sharp transparency glass blur animations font icons"
        },
        {
            id: "windows",
            icon: "windows",
            color: theme.colors.cyan || theme.accent,
            groupBreak: false,
            title: qsTr("Windows & Effects"),
            subtitle: qsTr("Tiling layout, gaps, borders, rounding, opacity, blur, and shadows"),
            keywords: "windows effects hyprland gaps border rounding opacity dim blur shadow layout dwindle scrolling floating"
        },
        {
            id: "shell",
            icon: "shell",
            color: theme.colors.orange || theme.accent,
            groupBreak: false,
            title: qsTr("Desktop & Shell"),
            subtitle: qsTr("Status bar placement, application dock, and fullscreen desktop"),
            keywords: "desktop shell bar top bottom dock hide autohide fullscreen workspace"
        },
        {
            id: "notifications",
            icon: "notifications",
            color: theme.colors.red || theme.accent,
            groupBreak: false,
            title: qsTr("Notifications & Focus"),
            subtitle: qsTr("Do Not Disturb, idle screensaver, and crash capture alerts"),
            keywords: "notifications do not disturb dnd focus silence alerts screensaver crash"
        },
        {
            id: "power",
            icon: "power",
            color: theme.colors.green || theme.accent,
            groupBreak: true,
            title: qsTr("Power & Battery"),
            subtitle: qsTr("Battery status, power profiles, Stay Awake, and idle lock timers"),
            keywords: "power battery charging performance balanced saver stay awake sleep suspend idle lock timeout"
        },
        {
            id: "input",
            icon: "input",
            color: theme.colors.cyan || theme.accent,
            groupBreak: false,
            title: qsTr("Input & Devices"),
            subtitle: qsTr("Mouse, touchpad, keyboard layouts, repeat rate, and keybindings"),
            keywords: "input mouse pointer speed sensitivity acceleration accel flat adaptive scroll scrolling direction classic inverted natural left handed touchpad trackpad tap click palm touchscreen keyboard layout variant repeat keybindings shortcuts hotkeys fn media keys restart hardware"
        },
        {
            id: "storage",
            icon: "storage",
            color: theme.colors.orange || theme.accent,
            groupBreak: false,
            title: qsTr("Storage & Processes"),
            subtitle: qsTr("Disks, partitions, swap, snapshots, and running processes"),
            keywords: "storage disk drive partition mount unmount usb swap snapshot snapper processes cpu memory load pid kill end activity monitor"
        },
        {
            id: "apps",
            icon: "apps",
            color: theme.colors.magenta || theme.accent,
            groupBreak: true,
            title: qsTr("Apps & Plugins"),
            subtitle: qsTr("Default applications, installed apps, and Omarchy shell plugins"),
            keywords: "default apps applications installed plugins plugin widget bar extension browser terminal editor dictation agent chrome firefox foot code nvim"
        },
        {
            id: "users",
            icon: "users",
            color: theme.colors.blue || theme.accent,
            groupBreak: false,
            title: qsTr("Users & Accounts"),
            subtitle: qsTr("User profiles, profile picture, passwords, and authentication"),
            keywords: "users user account profile picture avatar photo face password login admin administrator fingerprint fido2 security"
        },
        {
            id: "language",
            icon: "language",
            color: theme.colors.blue || theme.accent,
            groupBreak: false,
            title: qsTr("Language & Region"),
            subtitle: qsTr("Display language, regional formats, time zone, and status bar clock"),
            keywords: "language region locale format timezone time date clock 12 24 hour am pm seconds bar ntp"
        },
        {
            id: "about",
            icon: "about",
            color: theme.accent,
            groupBreak: false,
            title: qsTr("About"),
            subtitle: qsTr("Device identity, hardware specifications, updates, and power actions"),
            keywords: "about system info hardware cpu ram memory disk storage gpu kernel version uptime reboot shutdown logout lock windows bios uefi firmware update check updates upgrade channel stable rc edge"
        }
    ]

    // Setting-level search index so queries jump directly to the exact page & sub-tab.
    readonly property var settingIndex: [
        { label: qsTr("Internet Speed Test"), pageId: "network", tab: "", keys: "speed speedtest bandwidth download upload ping" },
        { label: qsTr("Share Wi-Fi"), pageId: "network", tab: "", keys: "qr qrcode share wifi password" },
        { label: qsTr("DNS Provider"), pageId: "network", tab: "", keys: "dns cloudflare google automatic" },
        { label: qsTr("Wi-Fi Band"), pageId: "network", tab: "", keys: "band 2.4 5 6 ghz" },
        { label: qsTr("Night Light"), pageId: "display", tab: "", keys: "night light warm color" },
        { label: qsTr("Variable Refresh Rate (VRR)"), pageId: "display", tab: "", keys: "vrr freesync gsync refresh" },
        { label: qsTr("Desktop Text Size"), pageId: "display", tab: "", keys: "text size font scale" },
        { label: qsTr("Wallpaper"), pageId: "appearance", tab: "", keys: "wallpaper background image" },
        { label: qsTr("Active Theme"), pageId: "appearance", tab: "", keys: "theme palette dark light" },
        { label: qsTr("Background Blur"), pageId: "windows", tab: "", keys: "blur glass opacity shadow" },
        { label: qsTr("Inner Gaps"), pageId: "windows", tab: "", keys: "gaps border rounding layout" },
        { label: qsTr("Status Bar Clock"), pageId: "language", tab: "", keys: "clock 12 24 hour am pm seconds date time bar" },
        { label: qsTr("Time Zone"), pageId: "language", tab: "", keys: "timezone ntp time zone" },
        { label: qsTr("Display Language"), pageId: "language", tab: "", keys: "language locale region format" },
        { label: qsTr("Keybindings"), pageId: "input", tab: "bindings", keys: "keybindings shortcuts hotkeys bind" },
        { label: qsTr("Keyboard Layout"), pageId: "input", tab: "keyboard", keys: "keyboard layout variant repeat fn" },
        { label: qsTr("Tap to Click"), pageId: "input", tab: "pointer", keys: "touchpad mouse pointer scroll sensitivity tap" },
        { label: qsTr("Processes"), pageId: "storage", tab: "processes", keys: "processes cpu memory pid kill activity" },
        { label: qsTr("Create Snapshot"), pageId: "storage", tab: "storage", keys: "snapshot disk drive mount usb" },
        { label: qsTr("Omarchy Shell Plugins"), pageId: "apps", tab: "plugins", keys: "plugins plugin widget bar" },
        { label: qsTr("Installed Apps"), pageId: "apps", tab: "installed", keys: "installed apps launch remove" },
        { label: qsTr("Default Apps"), pageId: "apps", tab: "defaults", keys: "default browser terminal editor dictation agent" },
        { label: qsTr("Account Password"), pageId: "users", tab: "", keys: "password avatar profile fingerprint fido2" },
        { label: qsTr("Omarchy & System Updates"), pageId: "about", tab: "", keys: "update upgrade channel firmware" },
        { label: qsTr("Reboot to Windows"), pageId: "about", tab: "", keys: "windows bios uefi reboot shutdown" }
    ]

    function pageIndexById(id) {
        for (let i = 0; i < categories.length; ++i) {
            if (categories[i].id === id)
                return i
        }
        return -1
    }

    function applySubTab(pageId, tab) {
        if (!tab || tab === "")
            return
        if (pageId === "input") inputPage.activeTab = tab
        else if (pageId === "storage") storagePage.activeTab = tab
        else if (pageId === "apps") appsPage.activeTab = tab
    }

    function navigateTo(target) {
        const raw = String(target || "").trim().toLowerCase()
        if (raw === "")
            return
        const aliases = {
            "wifi": { id: "network", tab: "" },
            "wi-fi": { id: "network", tab: "" },
            "audio": { id: "sound", tab: "" },
            "volume": { id: "sound", tab: "" },
            "monitors": { id: "display", tab: "" },
            "themes": { id: "appearance", tab: "" },
            "wallpaper": { id: "appearance", tab: "" },
            "bar": { id: "shell", tab: "" },
            "dock": { id: "shell", tab: "" },
            "battery": { id: "power", tab: "" },
            "mouse": { id: "input", tab: "pointer" },
            "touchpad": { id: "input", tab: "pointer" },
            "keyboard": { id: "input", tab: "keyboard" },
            "keybindings": { id: "input", tab: "bindings" },
            "processes": { id: "storage", tab: "processes" },
            "plugins": { id: "apps", tab: "plugins" },
            "defaults": { id: "apps", tab: "defaults" },
            "accounts": { id: "users", tab: "" },
            "clock": { id: "language", tab: "" },
            "time": { id: "language", tab: "" },
            "date": { id: "language", tab: "" },
            "region": { id: "language", tab: "" },
            "updates": { id: "about", tab: "" }
        }
        let pageId = raw
        let tab = ""
        if (aliases[raw]) {
            pageId = aliases[raw].id
            tab = aliases[raw].tab
        }
        const idx = pageIndexById(pageId)
        if (idx >= 0) {
            selectPage(idx)
            applySubTab(pageId, tab)
        }
    }

    readonly property var visibleCategories: {
        const q = win.searchQuery.trim().toLowerCase()
        let out = []
        for (let i = 0; i < categories.length; ++i) {
            const c = categories[i]
            if (q === ""
                || c.title.toLowerCase().indexOf(q) >= 0
                || c.subtitle.toLowerCase().indexOf(q) >= 0
                || c.keywords.indexOf(q) >= 0) {
                out.push({ pageIndex: i, data: c, showDivider: q === "" && c.groupBreak })
            }
        }
        return out
    }

    readonly property var matchingSettings: {
        const q = win.searchQuery.trim().toLowerCase()
        if (q === "")
            return []
        let labelMatches = []
        let keyMatches = []
        for (let i = 0; i < settingIndex.length; ++i) {
            const s = settingIndex[i]
            const idx = pageIndexById(s.pageId)
            if (idx < 0)
                continue
            const entry = { label: s.label, pageIndex: idx, pageId: s.pageId, tab: s.tab, categoryTitle: categories[idx].title }
            if (s.label.toLowerCase().indexOf(q) >= 0)
                labelMatches.push(entry)
            else if (s.keys.indexOf(q) >= 0)
                keyMatches.push(entry)
        }
        return labelMatches.concat(keyMatches).slice(0, 6)
    }

    function selectPage(index) {
        if (index < 0 || index >= categories.length)
            return
        win.currentPage = index
        pageScroll.contentY = 0
        for (let i = 0; i < visibleCategories.length; ++i) {
            if (visibleCategories[i].pageIndex === index) {
                categoryList.positionViewAtIndex(i, ListView.Contain)
                break
            }
        }
        backend.refreshSection(categories[index].id)
    }

    function stepCategory(delta) {
        if (visibleCategories.length === 0)
            return
        let pos = 0
        for (let i = 0; i < visibleCategories.length; ++i) {
            if (visibleCategories[i].pageIndex === win.currentPage) {
                pos = i
                break
            }
        }
        const next = Math.max(0, Math.min(visibleCategories.length - 1, pos + delta))
        win.searchManuallyStepped = true
        selectPage(visibleCategories[next].pageIndex)
    }

    function translatedStatus(key, detail) {
        if (key === "saved") return qsTr("Settings updated")
        if (key === "themeApplied") return qsTr("Theme applied")
        if (key === "themeInstalled") return qsTr("Theme installed and applied")
        if (key === "themesUpdated") return qsTr("Installed themes updated")
        if (key === "invalidThemeSource") return qsTr("Enter a valid GitHub URL, owner/repo, or omarchy theme install command")
        if (key === "bindingAdded") return qsTr("Keybinding added and reloaded")
        if (key === "bindingRemoved") return qsTr("Keybinding removed and reloaded")
        if (key === "invalidBinding") return qsTr("Fill in keys, description, and command")
        if (key === "deviceMounted") return qsTr("Drive mounted")
        if (key === "deviceUnmounted") return qsTr("Drive unmounted")
        if (key === "snapshotLaunched") return qsTr("Opened snapshot creator in terminal")
        if (key === "processEnded") return qsTr("Sent terminate signal to process")
        if (key === "wallpaperChanged") return qsTr("Switched to next wallpaper")
        if (key === "wifiOn") return qsTr("Wi-Fi turned on")
        if (key === "wifiOff") return qsTr("Wi-Fi turned off")
        if (key === "wifiConnected") return qsTr("Connected to Wi-Fi network")
        if (key === "wifiForgotten") return qsTr("Forgot saved Wi-Fi network")
        if (key === "wifiPasswordCopied") return qsTr("Wi-Fi password copied to clipboard")
        if (key === "ipCopied") return qsTr("IP address copied to clipboard")
        if (key === "networkDisconnected") return qsTr("Disconnected from network")
        if (key === "bluetoothOn") return qsTr("Bluetooth turned on")
        if (key === "bluetoothOff") return qsTr("Bluetooth turned off")
        if (key === "bluetoothConnected") return qsTr("Bluetooth device connected")
        if (key === "bluetoothDisconnected") return qsTr("Bluetooth device disconnected")
        if (key === "bluetoothPaired") return qsTr("Bluetooth device paired")
        if (key === "bluetoothRemoved") return qsTr("Bluetooth device removed")
        if (key === "displayReverted") return qsTr("Reverted to previous display settings")
        if (key === "restarted") return qsTr("Service restarted")
        if (key === "updateLaunched") return qsTr("Opened Omarchy Update in terminal")
        if (key === "channelSwitchLaunched") return qsTr("Opened channel switch to %1 in terminal").arg(detail)
        if (key === "firmwareLaunched") return qsTr("Opened firmware updater in terminal")
        if (key === "systemInfoCopied") return qsTr("System information copied to clipboard")
        if (key === "windowsNotFound") return qsTr("Windows Boot Manager was not found in UEFI boot entries")
        if (key === "appLaunched") return qsTr("Application launched")
        if (key === "appRemoved") return qsTr("Application removed")
        if (key === "pluginInstalled") return qsTr("Plugin installed and enabled")
        if (key === "pluginsUpdated") return qsTr("Plugins updated")
        if (key === "pluginRemoved") return qsTr("Plugin removed")
        if (key === "pluginCloned") return qsTr("Plugin cloned to your config")
        if (key === "invalidPluginUrl") return qsTr("Enter a valid Git repository URL (https:// or git@)")
        if (key === "avatarUpdated") return qsTr("Profile picture updated")
        if (key === "avatarRemoved") return qsTr("Profile picture removed")
        if (key === "passwordChanged") return qsTr("Password updated")
        if (key === "userCreated") return qsTr("User account created")
        if (key === "userRemoved") return qsTr("User account removed")
        if (key === "authCancelled") return qsTr("Authentication cancelled")
        if (key === "invalidPassword") return qsTr("Enter a valid non-empty password")
        if (key === "invalidUsername") return qsTr("Use lowercase letters, digits, underscores, or hyphens")
        if (key === "lastAdminGuard") return qsTr("Cannot remove administrator role from the only admin account")
        if (key === "cannotDeleteCurrentUser") return qsTr("Cannot remove the currently signed-in user")
        if (key === "securityLaunched") return qsTr("Opened security setup in terminal")
        if (key === "missingTool") return qsTr("Required tool not found: %1").arg(detail)
        if (key === "commandTimedOut") return qsTr("Command timed out: %1").arg(detail)
        if (key === "actionFailed") return qsTr("Action failed: %1").arg(detail)
        return detail
    }

    // Keyboard navigation
    Shortcut { sequence: "?"; enabled: !win.typing; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+R"; enabled: !win.modalOpen; onActivated: backend.refreshSection(win.currentCategoryId) }
    Shortcut { sequence: "/"; enabled: !win.typing; onActivated: searchField.forceInputFocus() }
    Shortcut { sequence: "Ctrl+F"; enabled: !win.modalOpen; onActivated: searchField.forceInputFocus() }
    Shortcut {
        sequence: "Up"
        enabled: !win.otherInputFocused && !win.modalOpen
                 && !(win.activeFocusItem && win.activeFocusItem.popup !== undefined)
        onActivated: win.stepCategory(-1)
    }
    Shortcut {
        sequence: "Down"
        enabled: !win.otherInputFocused && !win.modalOpen
                 && !(win.activeFocusItem && win.activeFocusItem.popup !== undefined)
        onActivated: win.stepCategory(1)
    }
    Shortcut {
        sequence: "Ctrl+1"
        enabled: !win.modalOpen && (win.currentCategoryId === "input" || win.currentCategoryId === "storage" || win.currentCategoryId === "apps")
        onActivated: {
            if (win.currentCategoryId === "input") inputPage.activeTab = "pointer"
            else if (win.currentCategoryId === "storage") storagePage.activeTab = "storage"
            else appsPage.activeTab = "defaults"
        }
    }
    Shortcut {
        sequence: "Ctrl+2"
        enabled: !win.modalOpen && (win.currentCategoryId === "input" || win.currentCategoryId === "storage" || win.currentCategoryId === "apps")
        onActivated: {
            if (win.currentCategoryId === "input") inputPage.activeTab = "keyboard"
            else if (win.currentCategoryId === "storage") storagePage.activeTab = "processes"
            else appsPage.activeTab = "installed"
        }
    }
    Shortcut {
        sequence: "Ctrl+3"
        enabled: !win.modalOpen && (win.currentCategoryId === "input" || win.currentCategoryId === "apps")
        onActivated: {
            if (win.currentCategoryId === "input") inputPage.activeTab = "bindings"
            else appsPage.activeTab = "plugins"
        }
    }
    Shortcut {
        sequence: "Escape"
        enabled: searchField.inputActiveFocus || win.searchQuery !== ""
                 || appsPage.hasFocusInput || inputPage.hasFocusInput
                 || storagePage.hasFocusInput || languagePage.hasFocusInput
        onActivated: {
            if (appsPage.hasFocusInput) appsPage.clearFocus()
            else if (inputPage.hasFocusInput) inputPage.clearFocus()
            else if (storagePage.hasFocusInput) storagePage.clearFocus()
            else if (languagePage.hasFocusInput) languagePage.clearFocus()
            else {
                win.searchQuery = ""
                searchField.clear()
            }
            win.ensureRootFocus()
        }
    }

    Item {
        id: rootItem
        anchors.fill: parent
        focus: true
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        Keys.onPressed: function(event) {
            if (win.isTypeToSearchKey(event)) {
                searchField.startTyping(event.text)
                event.accepted = true
            }
        }

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // Left sidebar
            Rectangle {
                Layout.preferredWidth: 272
                Layout.fillHeight: true
                color: theme.light ? Qt.rgba(0, 0, 0, 0.032) : Qt.rgba(1, 1, 1, 0.024)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.topMargin: 14
                    anchors.bottomMargin: 12
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 10

                    // User profile hero tile (opens Users & Accounts)
                    Rectangle {
                        readonly property int usersIndex: win.pageIndexById("users")
                        Layout.fillWidth: true
                        implicitHeight: 62
                        radius: Math.min(8, theme.radius)
                        color: win.currentPage === usersIndex
                               ? (theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.09))
                               : (userHover.containsMouse
                                  ? (theme.light ? Qt.rgba(0, 0, 0, 0.05) : Qt.rgba(1, 1, 1, 0.06))
                                  : "transparent")

                        Behavior on color { ColorAnimation { duration: 110 } }

                        MouseArea {
                            id: userHover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.selectPage(parent.usersIndex)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 12

                            UserAvatar {
                                displayName: backend.userFullName !== "" ? backend.userFullName : backend.userName
                                avatarUrl: backend.userAvatarUrl
                                hasAvatar: backend.hasUserAvatar
                                diameter: 42
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    Layout.fillWidth: true
                                    text: backend.userFullName !== "" ? backend.userFullName
                                          : (backend.userName !== "" ? backend.userName : qsTr("User"))
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: backend.omarchyVersion !== ""
                                          ? "%1 • Omarchy %2".arg(backend.hostName).arg(backend.omarchyVersion)
                                          : backend.hostName
                                    font.pixelSize: 11
                                    color: theme.colors.muted
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }

                    // Search box
                    SettingsSearchField {
                        id: searchField
                        inputObjectName: "searchInput"
                        implicitHeight: 36
                        placeholderText: qsTr("Search settings…")
                        onAccepted: {
                            if (!win.searchManuallyStepped && win.matchingSettings.length > 0) {
                                const top = win.matchingSettings[0]
                                win.selectPage(top.pageIndex)
                                win.applySubTab(top.pageId, top.tab)
                            }
                            clearInputFocus()
                            win.ensureRootFocus()
                        }
                        onTextChanged: {
                            win.searchManuallyStepped = false
                            win.searchQuery = text
                            if (win.matchingSettings.length > 0) {
                                const top = win.matchingSettings[0]
                                win.currentPage = top.pageIndex
                                win.applySubTab(top.pageId, top.tab)
                                backend.ensureSectionLoaded(top.pageId)
                            } else if (win.visibleCategories.length > 0) {
                                let stillVisible = false
                                for (let i = 0; i < win.visibleCategories.length; ++i) {
                                    if (win.visibleCategories[i].pageIndex === win.currentPage) {
                                        stillVisible = true
                                        break
                                    }
                                }
                                if (!stillVisible) {
                                    win.currentPage = win.visibleCategories[0].pageIndex
                                    backend.ensureSectionLoaded(win.categories[win.currentPage].id)
                                }
                            }
                        }
                    }

                    // Direct setting-level jump results while searching
                    ColumnLayout {
                        visible: win.matchingSettings.length > 0
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            Layout.fillWidth: true
                            Layout.leftMargin: 6
                            text: qsTr("MATCHING SETTINGS")
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 0.5
                            color: theme.colors.muted
                        }

                        Repeater {
                            model: win.matchingSettings
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 34
                                radius: Math.min(6, theme.radius)
                                color: matchMouse.containsMouse
                                       ? (theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.08))
                                       : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 6

                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.label
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        color: theme.foreground
                                        elide: Text.ElideRight
                                    }

                                    Label {
                                        text: modelData.categoryTitle
                                        font.pixelSize: 10
                                        color: theme.colors.muted
                                        elide: Text.ElideRight
                                    }
                                }

                                MouseArea {
                                    id: matchMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        win.selectPage(modelData.pageIndex)
                                        win.applySubTab(modelData.pageId, modelData.tab)
                                        searchField.clearInputFocus()
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.leftMargin: 8
                            Layout.rightMargin: 8
                            Layout.topMargin: 4
                            Layout.bottomMargin: 2
                            height: 1
                            color: theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.08)
                        }
                    }

                    // Grouped category list
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ListView {
                            id: categoryList
                            objectName: "categoryList"
                            anchors.fill: parent
                            clip: true
                            spacing: 2
                            model: win.visibleCategories
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Item {
                                required property var modelData
                                readonly property bool selected: modelData.pageIndex === win.currentPage
                                readonly property bool showDiv: modelData.showDivider === true

                                width: ListView.view.width
                                height: showDiv ? 49 : 40

                                Rectangle {
                                    visible: showDiv
                                    anchors.top: parent.top
                                    anchors.topMargin: 4
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    height: 1
                                    color: theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.08)
                                }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 40
                                    radius: Math.min(7, theme.radius)
                                    color: selected
                                           ? (theme.light ? Qt.rgba(0, 0, 0, 0.085) : Qt.rgba(1, 1, 1, 0.10))
                                           : (rowMouse.containsMouse
                                              ? (theme.light ? Qt.rgba(0, 0, 0, 0.04) : Qt.rgba(1, 1, 1, 0.05))
                                              : "transparent")

                                    Behavior on color { ColorAnimation { duration: 110 } }

                                    Rectangle {
                                        visible: selected
                                        width: 3
                                        height: 18
                                        radius: 2
                                        color: theme.accent
                                        anchors.left: parent.left
                                        anchors.leftMargin: 3
                                        anchors.verticalCenter: parent.verticalCenter
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 10

                                        CategoryGlyph {
                                            iconName: modelData.data.icon
                                            badgeColor: modelData.data.color
                                            active: selected
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: modelData.data.title
                                            font.pixelSize: 13
                                            font.weight: selected ? Font.DemiBold : Font.Normal
                                            color: theme.foreground
                                            horizontalAlignment: Text.AlignLeft
                                            elide: Text.ElideRight
                                        }
                                    }

                                    MouseArea {
                                        id: rowMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: win.selectPage(modelData.pageIndex)
                                    }
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            width: parent.width - 24
                            visible: win.visibleCategories.length === 0 && win.matchingSettings.length === 0
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            text: qsTr("No matching settings")
                            font.pixelSize: 13
                            color: theme.colors.muted
                        }
                    }

                    // Bottom shortcut hint
                    Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 6
                        text: qsTr("Press ? for shortcuts")
                        font.pixelSize: 11
                        color: theme.colors.muted
                        horizontalAlignment: Text.AlignLeft
                        elide: Text.ElideRight
                    }
                }
            }

            // Vertical divider between sidebar and detail pane
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.08)
            }

            // Right detail pane
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // Page header
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: headerRow.implicitHeight + 34

                        RowLayout {
                            id: headerRow
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: 28
                            anchors.rightMargin: 28
                            spacing: 14

                            CategoryGlyph {
                                iconName: win.categories[win.currentPage].icon
                                badgeColor: win.categories[win.currentPage].color
                                active: true
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    objectName: "pageTitle"
                                    Layout.fillWidth: true
                                    text: win.categories[win.currentPage].title
                                    font.pixelSize: 22
                                    font.weight: Font.Bold
                                    color: theme.foreground
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: win.categories[win.currentPage].subtitle
                                    font.pixelSize: 12
                                    color: theme.colors.muted
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }
                            }

                            BusyIndicator {
                                running: backend.busy
                                visible: backend.busy
                                implicitWidth: 24
                                implicitHeight: 24
                            }

                            AccentButton {
                                text: qsTr("Refresh")
                                onClicked: backend.refreshSection(win.currentCategoryId)
                            }
                        }

                        Rectangle {
                            anchors.bottom: parent.bottom
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: 1
                            color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
                        }
                    }

                    // Scrollable page body
                    Flickable {
                        id: pageScroll
                        objectName: "pageScroll"
                        readonly property Item activePage: pageStack.itemAt(win.currentPage)
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: width
                        contentHeight: (activePage ? activePage.implicitHeight : 0) + 64
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        onContentHeightChanged: {
                            const maxY = Math.max(0, contentHeight - height)
                            if (contentY > maxY)
                                contentY = maxY
                        }

                        StackLayout {
                            id: pageStack
                            anchors.top: parent.top
                            anchors.topMargin: 20
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Math.min(pageScroll.width - 56, 800)
                            height: pageScroll.activePage ? pageScroll.activePage.implicitHeight : 0
                            currentIndex: win.currentPage

                            NetworkPage {
                                onRequestWifiPassword: function(ssid) { networkDialogs.openWifiPassword(ssid) }
                                onRequestShareWifi: function(device, ssid) { networkDialogs.openWifiShare(device, ssid) }
                                onRequestForgetWifi: function(ssid) {
                                    systemDialogs.openConfirm("forgetWifi",
                                                              qsTr("Forget Wi-Fi Network"),
                                                              qsTr("Remove saved credentials for \"%1\"?").arg(ssid),
                                                              ssid)
                                }
                            }
                            BluetoothPage {
                                onRequestRemoveBluetooth: function(address, name) {
                                    systemDialogs.openConfirm("removeBluetooth",
                                                              qsTr("Forget Bluetooth Device"),
                                                              qsTr("Remove paired Bluetooth device \"%1\"?").arg(name),
                                                              address)
                                }
                            }
                            SoundPage {}
                            DisplayPage {}
                            AppearancePage {
                                onRequestInstallTheme: systemDialogs.openInstallTheme()
                            }
                            WindowsPage {}
                            ShellPage {}
                            NotificationsPage {}
                            PowerPage {}
                            InputPage {
                                id: inputPage
                                onActiveTabChanged: pageScroll.contentY = 0
                                onRequestAddBinding: systemDialogs.openAddBinding()
                            }
                            StoragePage {
                                id: storagePage
                                onActiveTabChanged: pageScroll.contentY = 0
                                onRequestEndProcess: function(pid, procName) {
                                    systemDialogs.openConfirm("endProcess",
                                                              qsTr("End Process"),
                                                              qsTr("Send terminate signal to \"%1\" (PID %2)?").arg(procName).arg(pid),
                                                              String(pid))
                                }
                            }
                            AppsPage {
                                id: appsPage
                                onActiveTabChanged: pageScroll.contentY = 0
                                onRequestInstallPlugin: systemDialogs.openInstallPlugin()
                                onRequestRemovePlugin: function(pluginId, pluginName) {
                                    systemDialogs.openConfirm("removePlugin",
                                                              qsTr("Remove Plugin"),
                                                              qsTr("Remove the shell plugin \"%1\"?").arg(pluginName),
                                                              pluginId)
                                }
                                onRequestRemoveApp: function(desktopId, kind, appName) {
                                    systemDialogs.openConfirm("removeApp",
                                                              qsTr("Remove Application"),
                                                              qsTr("Remove \"%1\" from your launcher?").arg(appName),
                                                              desktopId, kind, appName)
                                }
                            }
                            UsersPage {
                                onRequestEditName: function(username, currentFullName) { userDialogs.openEditName(username, currentFullName) }
                                onRequestChangePassword: function(username) { userDialogs.openChangePassword(username) }
                                onRequestAddUser: userDialogs.openAddUser()
                                onRequestDeleteUser: function(username) {
                                    systemDialogs.openConfirm("deleteUser",
                                                              qsTr("Remove User Account"),
                                                              qsTr("Remove user account \"%1\"?").arg(username),
                                                              username)
                                }
                            }
                            LanguagePage {
                                id: languagePage
                            }
                            AboutPage {
                                onRequestSystemAction: function(action, prompt) {
                                    systemDialogs.openConfirm("systemAction", qsTr("Confirm Action"), prompt, action)
                                }
                                onRequestChannelSwitch: function(channel) {
                                    systemDialogs.openConfirm("switchChannel",
                                                              qsTr("Switch Release Channel"),
                                                              qsTr("Switch Omarchy to the \"%1\" channel and update packages in a terminal?").arg(channel),
                                                              channel)
                                }
                                onRequestRebootToWindows: {
                                    systemDialogs.openConfirm("rebootWindows",
                                                              qsTr("Reboot to Windows"),
                                                              qsTr("Set Windows Boot Manager for the next boot and restart now?"))
                                }
                            }
                        }
                    }
                }

                // Floating non-shifting status toast
                Rectangle {
                    visible: backend.statusKey !== ""
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.rightMargin: 24
                    anchors.bottomMargin: 20
                    width: Math.min(parent.width - 48, Math.max(260, statusRow.implicitWidth + 28))
                    implicitHeight: statusRow.implicitHeight + 16
                    radius: Math.min(8, theme.radius)
                    color: theme.background
                    border.width: 1
                    border.color: backend.statusIsError
                                  ? Qt.alpha(theme.colors.red || "#f7768e", 0.55)
                                  : Qt.alpha(theme.colors.green || theme.accent, 0.55)
                    z: 10

                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: backend.statusIsError
                               ? Qt.alpha(theme.colors.red || "#f7768e", 0.14)
                               : Qt.alpha(theme.colors.green || theme.accent, 0.14)
                    }

                    RowLayout {
                        id: statusRow
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 14
                        anchors.rightMargin: 10
                        spacing: 12

                        Label {
                            objectName: "statusBannerLabel"
                            Layout.fillWidth: true
                            text: win.translatedStatus(backend.statusKey, backend.statusDetail)
                            font.pixelSize: 13
                            color: theme.foreground
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.Wrap
                        }

                        AccentButton {
                            implicitHeight: 28
                            leftPadding: 10
                            rightPadding: 10
                            text: qsTr("Dismiss")
                            onClicked: backend.dismissStatus()
                        }
                    }
                }
            }
        }
    }

    NetworkDialogs {
        id: networkDialogs
        rightToLeft: win.rightToLeft
    }

    UserDialogs {
        id: userDialogs
        rightToLeft: win.rightToLeft
    }

    SystemDialogs {
        id: systemDialogs
        rightToLeft: win.rightToLeft
    }

    ShortcutsOverlay {
        id: help
        rightToLeft: win.rightToLeft
    }
}
