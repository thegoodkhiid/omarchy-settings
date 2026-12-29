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

    // Pending dialog state
    property string pendingWifiSsid: ""
    property string pendingConfirmKind: ""
    property string pendingConfirmTitle: ""
    property string pendingConfirmPrompt: ""
    property string pendingConfirmArg1: ""
    property string pendingConfirmArg2: ""
    property string pendingConfirmArg3: ""
    property string pendingEditUsername: ""
    property string pendingPasswordUser: ""
    property string passwordErrorText: ""
    property string addUserErrorText: ""

    // Single-key shortcuts are disabled while typing in any search field or dialog.
    readonly property bool typing: searchInput.activeFocus
                                   || appsPage.hasFocusInput
                                   || inputPage.hasFocusInput
                                   || storagePage.hasFocusInput
                                   || wifiPasswordDialog.opened
                                   || wifiShareDialog.opened
                                   || confirmActionDialog.opened
                                   || installPluginDialog.opened
                                   || installThemeDialog.opened
                                   || addBindingDialog.opened
                                   || editNameDialog.opened
                                   || changePasswordDialog.opened
                                   || addUserDialog.opened

    readonly property var categories: [
        {
            id: "network",
            icon: "network",
            color: theme.colors.blue || theme.accent,
            groupBreak: false,
            title: qsTr("Wi-Fi & Network"),
            subtitle: qsTr("Wireless connections, Ethernet interfaces, DNS, and Wi-Fi band"),
            keywords: "wifi wi-fi wireless network internet ethernet dns cloudflare google band ip speed speedtest bandwidth ping latency download upload mbps qr qrcode share"
        },
        {
            id: "bluetooth",
            icon: "bluetooth",
            color: theme.colors.cyan || theme.accent,
            groupBreak: false,
            title: qsTr("Bluetooth"),
            subtitle: qsTr("Paired accessories, wireless audio, and device visibility"),
            keywords: "bluetooth pair headphones mouse keyboard discoverable wireless"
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
            keywords: "display monitor screen brightness night light warm scale rotation resolution text size font primary secondary mirror duplicate extend single"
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
            subtitle: qsTr("Display language, regional formats, time zone, and NTP clock sync"),
            keywords: "language region locale format timezone time date clock ntp"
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

    function selectPage(index) {
        if (index < 0 || index >= categories.length)
            return
        win.currentPage = index
        pageScroll.contentY = 0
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
        selectPage(visibleCategories[next].pageIndex)
    }

    function openConfirm(kind, title, prompt, arg1, arg2, arg3) {
        win.pendingConfirmKind = kind
        win.pendingConfirmTitle = title
        win.pendingConfirmPrompt = prompt
        win.pendingConfirmArg1 = arg1 || ""
        win.pendingConfirmArg2 = arg2 || ""
        win.pendingConfirmArg3 = arg3 || ""
        confirmActionDialog.open()
    }

    function translatedStatus(key, detail) {
        if (key === "saved") return qsTr("Settings updated")
        if (key === "themeApplied") return qsTr("Theme applied")
        if (key === "themeInstalled") return qsTr("Theme installed and applied")
        if (key === "themesUpdated") return qsTr("Installed themes updated")
        if (key === "invalidThemeSource") return qsTr("Enter a valid GitHub URL, owner/repo, or omarchy theme install command")
        if (key === "bindingAdded") return qsTr("Keybinding added and reloaded")
        if (key === "invalidBinding") return qsTr("Fill in keys, description, and command")
        if (key === "deviceMounted") return qsTr("Drive mounted")
        if (key === "deviceUnmounted") return qsTr("Drive unmounted")
        if (key === "snapshotLaunched") return qsTr("Opened snapshot creator in terminal")
        if (key === "processEnded") return qsTr("Sent terminate signal to process")
        if (key === "wallpaperChanged") return qsTr("Switched to next wallpaper")
        if (key === "wifiOn") return qsTr("Wi-Fi turned on")
        if (key === "wifiOff") return qsTr("Wi-Fi turned off")
        if (key === "wifiConnected") return qsTr("Connected to Wi-Fi network")
        if (key === "wifiPasswordCopied") return qsTr("Wi-Fi password copied to clipboard")
        if (key === "networkDisconnected") return qsTr("Disconnected from network")
        if (key === "bluetoothOn") return qsTr("Bluetooth turned on")
        if (key === "bluetoothOff") return qsTr("Bluetooth turned off")
        if (key === "bluetoothConnected") return qsTr("Bluetooth device connected")
        if (key === "bluetoothDisconnected") return qsTr("Bluetooth device disconnected")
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
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "R"; enabled: !win.typing; onActivated: backend.refreshSection(categories[win.currentPage].id) }
    Shortcut { sequence: "Ctrl+R"; onActivated: backend.refreshSection(categories[win.currentPage].id) }
    Shortcut { sequence: "/"; enabled: !win.typing; onActivated: searchInput.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+F"; onActivated: searchInput.forceActiveFocus() }
    Shortcut { sequence: "Up"; enabled: !win.typing && !help.opened; onActivated: win.stepCategory(-1) }
    Shortcut { sequence: "Down"; enabled: !win.typing && !help.opened; onActivated: win.stepCategory(1) }
    Shortcut { sequence: "K"; enabled: !win.typing && !help.opened; onActivated: win.stepCategory(-1) }
    Shortcut { sequence: "J"; enabled: !win.typing && !help.opened; onActivated: win.stepCategory(1) }
    Shortcut { sequence: "1"; enabled: !win.typing && !help.opened && (win.currentPage === 9 || win.currentPage === 10 || win.currentPage === 11); onActivated: { if (win.currentPage === 9) inputPage.activeTab = "pointer"; else if (win.currentPage === 10) storagePage.activeTab = "storage"; else appsPage.activeTab = "defaults" } }
    Shortcut { sequence: "2"; enabled: !win.typing && !help.opened && (win.currentPage === 9 || win.currentPage === 10 || win.currentPage === 11); onActivated: { if (win.currentPage === 9) inputPage.activeTab = "keyboard"; else if (win.currentPage === 10) storagePage.activeTab = "processes"; else appsPage.activeTab = "installed" } }
    Shortcut { sequence: "3"; enabled: !win.typing && !help.opened && (win.currentPage === 9 || win.currentPage === 11); onActivated: { if (win.currentPage === 9) inputPage.activeTab = "bindings"; else appsPage.activeTab = "plugins" } }
    Shortcut {
        sequence: "Escape"
        enabled: searchInput.activeFocus || win.searchQuery !== "" || appsPage.hasFocusInput || inputPage.hasFocusInput || storagePage.hasFocusInput
        onActivated: {
            if (appsPage.hasFocusInput) {
                appsPage.clearFocus()
            } else if (inputPage.hasFocusInput) {
                inputPage.clearFocus()
            } else if (storagePage.hasFocusInput) {
                storagePage.clearFocus()
            } else {
                win.searchQuery = ""
                searchInput.text = ""
                searchInput.focus = false
            }
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // Left sidebar (macOS Sequoia & Windows 11 24H2 Settings style)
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
                        Layout.fillWidth: true
                        implicitHeight: 62
                        radius: Math.min(8, theme.radius)
                        color: win.currentPage === 12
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
                            onClicked: win.selectPage(12)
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

                    // Search box with crisp vector magnifying glass
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 36
                        radius: Math.min(7, theme.radius)
                        color: theme.light ? Qt.rgba(1, 1, 1, 0.85) : Qt.rgba(1, 1, 1, 0.065)
                        border.width: 1
                        border.color: searchInput.activeFocus
                                      ? theme.accent
                                      : (theme.light ? Qt.rgba(0, 0, 0, 0.10) : Qt.rgba(1, 1, 1, 0.09))

                        Behavior on border.color { ColorAnimation { duration: 110 } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 8
                            spacing: 8

                            Canvas {
                                Layout.preferredWidth: 14
                                Layout.preferredHeight: 14
                                antialiasing: true
                                onPaint: {
                                    const ctx = getContext("2d")
                                    ctx.reset()
                                    ctx.strokeStyle = theme.colors.muted
                                    ctx.lineWidth = 1.6
                                    ctx.lineCap = "round"
                                    ctx.beginPath()
                                    ctx.arc(6, 6, 4.3, 0, Math.PI * 2)
                                    ctx.stroke()
                                    ctx.beginPath()
                                    ctx.moveTo(9.3, 9.3)
                                    ctx.lineTo(12.8, 12.8)
                                    ctx.stroke()
                                }
                            }

                            TextInput {
                                id: searchInput
                                objectName: "searchInput"
                                Layout.fillWidth: true
                                color: theme.foreground
                                selectionColor: theme.accent
                                selectedTextColor: theme.accentForeground
                                font.pixelSize: 13
                                clip: true
                                verticalAlignment: TextInput.AlignVCenter
                                onAccepted: searchInput.focus = false
                                onTextChanged: {
                                    win.searchQuery = text
                                    if (win.visibleCategories.length > 0) {
                                        let stillVisible = false
                                        for (let i = 0; i < win.visibleCategories.length; ++i) {
                                            if (win.visibleCategories[i].pageIndex === win.currentPage) {
                                                stillVisible = true
                                                break
                                            }
                                        }
                                        if (!stillVisible)
                                            win.currentPage = win.visibleCategories[0].pageIndex
                                    }
                                }

                                Label {
                                    anchors.fill: parent
                                    verticalAlignment: Text.AlignVCenter
                                    text: qsTr("Search settings…")
                                    font.pixelSize: 13
                                    color: theme.colors.muted
                                    visible: searchInput.text === ""
                                }
                            }

                            Label {
                                visible: searchInput.text !== ""
                                text: "×"
                                font.pixelSize: 16
                                color: theme.colors.muted

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        searchInput.text = ""
                                        searchInput.focus = false
                                    }
                                }
                            }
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

                                    // Windows 11-style active accent pill along leading edge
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
                            visible: win.visibleCategories.length === 0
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
                                onClicked: backend.refreshSection(win.categories[win.currentPage].id)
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

                    // Inline feedback banner
                    Rectangle {
                        visible: backend.statusKey !== ""
                        Layout.fillWidth: true
                        Layout.leftMargin: 28
                        Layout.rightMargin: 28
                        Layout.topMargin: 12
                        implicitHeight: statusRow.implicitHeight + 16
                        radius: Math.min(7, theme.radius)
                        color: backend.statusIsError
                               ? Qt.alpha(theme.colors.red || "#f7768e", 0.16)
                               : Qt.alpha(theme.colors.green || theme.accent, 0.16)
                        border.width: 1
                        border.color: backend.statusIsError
                                      ? Qt.alpha(theme.colors.red || "#f7768e", 0.40)
                                      : Qt.alpha(theme.colors.green || theme.accent, 0.40)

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
                                text: qsTr("Dismiss")
                                onClicked: backend.dismissStatus()
                            }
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
                        contentHeight: (activePage ? activePage.implicitHeight : 0) + 48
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
                                onRequestWifiPassword: function(ssid) {
                                    win.pendingWifiSsid = ssid
                                    wifiPasswordDialog.open()
                                }
                                onRequestShareWifi: function(device, ssid) {
                                    backend.loadWifiShare(device, ssid)
                                    wifiShareDialog.open()
                                }
                            }
                            BluetoothPage {}
                            SoundPage {}
                            DisplayPage {}
                            AppearancePage {
                                onRequestInstallTheme: installThemeDialog.open()
                            }
                            WindowsPage {}
                            ShellPage {}
                            NotificationsPage {}
                            PowerPage {}
                            InputPage {
                                id: inputPage
                                onActiveTabChanged: pageScroll.contentY = 0
                                onRequestAddBinding: addBindingDialog.open()
                            }
                            StoragePage {
                                id: storagePage
                                onActiveTabChanged: pageScroll.contentY = 0
                                onRequestEndProcess: function(pid, procName) {
                                    win.openConfirm("endProcess",
                                                    qsTr("End Process"),
                                                    qsTr("Send terminate signal to \"%1\" (PID %2)?").arg(procName).arg(pid),
                                                    String(pid))
                                }
                            }
                            AppsPage {
                                id: appsPage
                                onActiveTabChanged: pageScroll.contentY = 0
                                onRequestInstallPlugin: installPluginDialog.open()
                                onRequestRemovePlugin: function(pluginId, pluginName) {
                                    win.openConfirm("removePlugin",
                                                    qsTr("Remove Plugin"),
                                                    qsTr("Remove the shell plugin \"%1\"?").arg(pluginName),
                                                    pluginId)
                                }
                                onRequestRemoveApp: function(desktopId, kind, appName) {
                                    win.openConfirm("removeApp",
                                                    qsTr("Remove Application"),
                                                    qsTr("Remove \"%1\" from your launcher?").arg(appName),
                                                    desktopId, kind, appName)
                                }
                            }
                            UsersPage {
                                onRequestEditName: function(username, currentFullName) {
                                    win.pendingEditUsername = username
                                    editNameField.text = currentFullName
                                    editNameDialog.open()
                                }
                                onRequestChangePassword: function(username) {
                                    win.pendingPasswordUser = username
                                    newPassField.text = ""
                                    confirmPassField.text = ""
                                    win.passwordErrorText = ""
                                    changePasswordDialog.open()
                                }
                                onRequestAddUser: {
                                    addUsernameField.text = ""
                                    addFullNameField.text = ""
                                    addUserPassField.text = ""
                                    addUserConfirmField.text = ""
                                    addUserAdminSwitch.checked = false
                                    win.addUserErrorText = ""
                                    addUserDialog.open()
                                }
                                onRequestDeleteUser: function(username) {
                                    win.openConfirm("deleteUser",
                                                    qsTr("Remove User Account"),
                                                    qsTr("Remove user account \"%1\" and its home directory?").arg(username),
                                                    username)
                                }
                            }
                            LanguagePage {}
                            AboutPage {
                                onRequestSystemAction: function(action, prompt) {
                                    win.openConfirm("systemAction", qsTr("Confirm Action"), prompt, action)
                                }
                                onRequestChannelSwitch: function(channel) {
                                    win.openConfirm("switchChannel",
                                                    qsTr("Switch Release Channel"),
                                                    qsTr("Switch Omarchy to the \"%1\" channel and update packages in a terminal?").arg(channel),
                                                    channel)
                                }
                                onRequestRebootToWindows: {
                                    win.openConfirm("rebootWindows",
                                                    qsTr("Reboot to Windows"),
                                                    qsTr("Set Windows Boot Manager for the next boot and restart now?"))
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Wi-Fi Password Dialog
    Dialog {
        id: wifiPasswordDialog
        objectName: "wifiPasswordDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Connect to %1").arg(win.pendingWifiSsid)
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            wifiPassField.text = ""
            wifiPassField.forceActiveFocus()
        }
        onAccepted: backend.connectWifi(win.pendingWifiSsid, wifiPassField.text)

        ColumnLayout {
            implicitWidth: 340
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Enter the Wi-Fi password for this network.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 13
            }

            TextField {
                id: wifiPassField
                Layout.fillWidth: true
                placeholderText: qsTr("Password")
                echoMode: TextInput.Password
                onAccepted: wifiPasswordDialog.accept()
            }
        }
    }

    // Share Wi-Fi QR Code Dialog
    Dialog {
        id: wifiShareDialog
        objectName: "wifiShareDialog"
        property bool revealPassword: false
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Share Wi-Fi")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Close
        onOpened: revealPassword = false
        onClosed: {
            revealPassword = false
            backend.clearWifiShare()
        }

        ColumnLayout {
            implicitWidth: 340
            spacing: 14
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: {
                    void translator.language
                    if (backend.wifiShareLoading)
                        return qsTr("Loading Wi-Fi credentials…")
                    if (backend.wifiShareError !== "")
                        return qsTr("Could not generate QR code: %1").arg(backend.wifiShareError)
                    return qsTr("Scan this QR code with a phone or tablet to join %1.").arg(backend.wifiShareSsid)
                }
                wrapMode: Text.Wrap
                color: backend.wifiShareError !== "" ? (theme.colors.red || "#f7768e") : theme.colors.muted
                font.pixelSize: 13
            }

            BusyIndicator {
                visible: backend.wifiShareLoading
                running: backend.wifiShareLoading
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 36
                implicitHeight: 36
            }

            Rectangle {
                visible: !backend.wifiShareLoading && backend.wifiShareError === "" && backend.wifiShareQrUrl.toString() !== ""
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 236
                implicitHeight: 236
                radius: Math.min(12, Math.max(4, theme.radius))
                color: "#ffffff"

                Image {
                    objectName: "wifiShareQrImage"
                    anchors.centerIn: parent
                    width: 220
                    height: 220
                    source: backend.wifiShareQrUrl
                    sourceSize.width: 320
                    sourceSize.height: 320
                    fillMode: Image.PreserveAspectFit
                    smooth: false
                    cache: false
                }
            }

            Rectangle {
                visible: !backend.wifiShareLoading && backend.wifiShareError === "" && backend.wifiShareSsid !== ""
                Layout.fillWidth: true
                implicitHeight: shareInfoCol.implicitHeight + 20
                radius: Math.min(8, theme.radius)
                color: theme.light ? Qt.rgba(0, 0, 0, 0.035) : Qt.rgba(1, 1, 1, 0.04)
                border.width: 1
                border.color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.08)

                ColumnLayout {
                    id: shareInfoCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 12
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Network")
                            font.pixelSize: 12
                            color: theme.colors.muted
                        }

                        Label {
                            Layout.fillWidth: true
                            text: backend.wifiShareSsid
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            color: theme.foreground
                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            visible: backend.wifiShareSecurity !== ""
                            implicitWidth: secLbl.implicitWidth + 12
                            implicitHeight: 20
                            radius: Math.min(4, theme.radius)
                            color: Qt.alpha(theme.accent, 0.16)

                            Label {
                                id: secLbl
                                anchors.centerIn: parent
                                text: backend.wifiShareSecurity === "Open" ? qsTr("Open") : backend.wifiShareSecurity
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                color: theme.accent
                            }
                        }
                    }

                    RowLayout {
                        visible: backend.wifiSharePassword !== ""
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Password")
                            font.pixelSize: 12
                            color: theme.colors.muted
                        }

                        Label {
                            objectName: "wifiSharePasswordLabel"
                            Layout.fillWidth: true
                            text: wifiShareDialog.revealPassword ? backend.wifiSharePassword : "••••••••••••"
                            font.pixelSize: 13
                            font.family: "monospace"
                            color: theme.foreground
                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideRight
                        }

                        AccentButton {
                            implicitHeight: 28
                            leftPadding: 10
                            rightPadding: 10
                            text: wifiShareDialog.revealPassword ? qsTr("Hide") : qsTr("Show")
                            onClicked: wifiShareDialog.revealPassword = !wifiShareDialog.revealPassword
                        }

                        AccentButton {
                            implicitHeight: 28
                            leftPadding: 10
                            rightPadding: 10
                            text: qsTr("Copy")
                            onClicked: backend.copyWifiPassword()
                        }
                    }
                }
            }
        }
    }

    // Add Custom Keybinding Dialog
    Dialog {
        id: addBindingDialog
        objectName: "addBindingDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Add Keybinding")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            bindKeysField.text = ""
            bindDescField.text = ""
            bindCmdField.text = ""
            bindKeysField.forceActiveFocus()
        }
        onAccepted: {
            backend.addCustomKeybinding(bindKeysField.text, bindDescField.text, bindCmdField.text)
        }

        ColumnLayout {
            implicitWidth: 400
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Appends a new o.bind(...) entry to ~/.config/hypr/bindings.lua and reloads Hyprland.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 12
            }

            TextField {
                id: bindKeysField
                Layout.fillWidth: true
                placeholderText: qsTr("Keys (e.g. SUPER + SHIFT + S)")
            }

            TextField {
                id: bindDescField
                Layout.fillWidth: true
                placeholderText: qsTr("Description (e.g. Settings)")
            }

            TextField {
                id: bindCmdField
                Layout.fillWidth: true
                placeholderText: qsTr("Command (e.g. settings)")
                onAccepted: addBindingDialog.accept()
            }
        }
    }

    // Install Theme from GitHub URL or install command Dialog
    Dialog {
        id: installThemeDialog
        objectName: "installThemeDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Install Theme")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            themeSourceField.text = ""
            themeSourceField.forceActiveFocus()
        }
        onAccepted: {
            if (themeSourceField.text.trim() !== "")
                backend.installTheme(themeSourceField.text.trim())
        }

        ColumnLayout {
            implicitWidth: 420
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Paste a GitHub repository link, owner/repo, or full omarchy theme install command.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 13
            }

            TextField {
                id: themeSourceField
                Layout.fillWidth: true
                placeholderText: "https://github.com/user/omarchy-theme"
                onAccepted: installThemeDialog.accept()
            }
        }
    }

    // Install Plugin from Git Dialog
    Dialog {
        id: installPluginDialog
        objectName: "installPluginDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Install Shell Plugin")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            pluginUrlField.text = ""
            pluginUrlField.forceActiveFocus()
        }
        onAccepted: {
            if (pluginUrlField.text.trim() !== "")
                backend.installPluginFromGit(pluginUrlField.text.trim())
        }

        ColumnLayout {
            implicitWidth: 380
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Enter the Git repository URL of the Omarchy shell plugin to install.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 13
            }

            TextField {
                id: pluginUrlField
                Layout.fillWidth: true
                placeholderText: "https://github.com/user/plugin-repo"
                onAccepted: installPluginDialog.accept()
            }
        }
    }

    // Edit User Display Name Dialog
    Dialog {
        id: editNameDialog
        objectName: "editNameDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Edit Display Name")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: editNameField.forceActiveFocus()
        onAccepted: backend.updateUserFullName(win.pendingEditUsername, editNameField.text)

        ColumnLayout {
            implicitWidth: 340
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            TextField {
                id: editNameField
                Layout.fillWidth: true
                placeholderText: qsTr("Full Name")
                onAccepted: editNameDialog.accept()
            }
        }
    }

    // Change Password Dialog
    Dialog {
        id: changePasswordDialog
        objectName: "changePasswordDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Change Password for %1").arg(win.pendingPasswordUser)
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: newPassField.forceActiveFocus()
        onAccepted: {
            if (newPassField.text === "") {
                win.passwordErrorText = qsTr("Password cannot be empty.")
                changePasswordDialog.open()
                return
            }
            if (newPassField.text !== confirmPassField.text) {
                win.passwordErrorText = qsTr("Passwords do not match.")
                changePasswordDialog.open()
                return
            }
            backend.changeUserPassword(win.pendingPasswordUser, newPassField.text)
            newPassField.text = ""
            confirmPassField.text = ""
        }

        ColumnLayout {
            implicitWidth: 360
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("You will be asked to authorize with your current administrator password.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 12
            }

            TextField {
                id: newPassField
                Layout.fillWidth: true
                placeholderText: qsTr("New Password")
                echoMode: TextInput.Password
            }

            TextField {
                id: confirmPassField
                Layout.fillWidth: true
                placeholderText: qsTr("Confirm New Password")
                echoMode: TextInput.Password
                onAccepted: changePasswordDialog.accept()
            }

            Label {
                visible: win.passwordErrorText !== ""
                Layout.fillWidth: true
                text: win.passwordErrorText
                color: theme.colors.red || "#f7768e"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }
    }

    // Add User Dialog
    Dialog {
        id: addUserDialog
        objectName: "addUserDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Add User Account")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: addUsernameField.forceActiveFocus()
        onAccepted: {
            const uname = addUsernameField.text.trim()
            if (!/^[a-z_][a-z0-9_-]*$/.test(uname)) {
                win.addUserErrorText = qsTr("Use lowercase letters, digits, underscores, or hyphens")
                addUserDialog.open()
                return
            }
            if (addUserPassField.text !== addUserConfirmField.text) {
                win.addUserErrorText = qsTr("Passwords do not match.")
                addUserDialog.open()
                return
            }
            backend.createUserAccount(uname, addFullNameField.text.trim(),
                                      addUserAdminSwitch.checked, addUserPassField.text)
            addUserPassField.text = ""
            addUserConfirmField.text = ""
        }

        ColumnLayout {
            implicitWidth: 380
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            TextField {
                id: addUsernameField
                Layout.fillWidth: true
                placeholderText: qsTr("Username (lowercase)")
            }

            TextField {
                id: addFullNameField
                Layout.fillWidth: true
                placeholderText: qsTr("Full Name")
            }

            RowLayout {
                Layout.fillWidth: true

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Administrator (wheel group)")
                    font.pixelSize: 13
                    color: theme.foreground
                    horizontalAlignment: Text.AlignLeft
                }

                Switch {
                    id: addUserAdminSwitch
                    focusPolicy: Qt.NoFocus
                }
            }

            TextField {
                id: addUserPassField
                Layout.fillWidth: true
                placeholderText: qsTr("Initial Password")
                echoMode: TextInput.Password
            }

            TextField {
                id: addUserConfirmField
                Layout.fillWidth: true
                placeholderText: qsTr("Confirm Password")
                echoMode: TextInput.Password
                onAccepted: addUserDialog.accept()
            }

            Label {
                visible: win.addUserErrorText !== ""
                Layout.fillWidth: true
                text: win.addUserErrorText
                color: theme.colors.red || "#f7768e"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }
    }

    // Confirmation Dialog for destructive actions
    Dialog {
        id: confirmActionDialog
        objectName: "confirmActionDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: win.pendingConfirmTitle
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (win.pendingConfirmKind === "systemAction")
                backend.systemAction(win.pendingConfirmArg1)
            else if (win.pendingConfirmKind === "removePlugin")
                backend.removePlugin(win.pendingConfirmArg1)
            else if (win.pendingConfirmKind === "removeApp")
                backend.removeUserApp(win.pendingConfirmArg1, win.pendingConfirmArg2, win.pendingConfirmArg3)
            else if (win.pendingConfirmKind === "deleteUser")
                backend.deleteUserAccount(win.pendingConfirmArg1, true)
            else if (win.pendingConfirmKind === "endProcess")
                backend.terminateProcess(Number(win.pendingConfirmArg1))
            else if (win.pendingConfirmKind === "switchChannel")
                backend.setUpdateChannel(win.pendingConfirmArg1)
            else if (win.pendingConfirmKind === "rebootWindows")
                backend.rebootToWindows()
        }

        ColumnLayout {
            implicitWidth: 360
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: win.pendingConfirmPrompt
                wrapMode: Text.Wrap
                font.pixelSize: 14
                color: theme.foreground
            }
        }
    }

    // Keyboard shortcuts overlay
    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Keyboard Shortcuts")
                font.pixelSize: 16
                font.weight: Font.Bold
                color: theme.foreground
                Layout.bottomMargin: 4
            }

            Repeater {
                model: [
                    { keys: "Up / Down", action: qsTr("Switch settings category") },
                    { keys: "J / K", action: qsTr("Next or previous category") },
                    { keys: "/ or Ctrl+F", action: qsTr("Search settings") },
                    { keys: "R", action: qsTr("Refresh current page") },
                    { keys: "Escape", action: qsTr("Clear search or close dialog") },
                    { keys: "? or F1", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 104
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label {
                        text: modelData.action
                        color: theme.foreground
                    }
                }
            }
        }
    }
}
