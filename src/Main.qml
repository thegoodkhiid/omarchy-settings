import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1060
    height: 740
    minimumWidth: 760
    minimumHeight: 520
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
    property string pendingWifiSsid: ""
    property string pendingSystemAction: ""
    property string pendingSystemPrompt: ""

    // Single-key shortcuts are disabled while typing in search or a modal dialog.
    readonly property bool typing: searchInput.activeFocus || wifiPasswordDialog.opened || confirmActionDialog.opened

    readonly property var categories: [
        {
            id: "network",
            icon: "network",
            color: theme.colors.blue || theme.accent,
            title: qsTr("Wi-Fi & Network"),
            subtitle: qsTr("Wireless connections, Ethernet interfaces, DNS, and Wi-Fi band"),
            keywords: "wifi wi-fi wireless network internet ethernet dns cloudflare google band ip"
        },
        {
            id: "bluetooth",
            icon: "bluetooth",
            color: theme.colors.cyan || theme.accent,
            title: qsTr("Bluetooth"),
            subtitle: qsTr("Paired accessories, wireless audio, and device visibility"),
            keywords: "bluetooth pair headphones mouse keyboard discoverable wireless"
        },
        {
            id: "sound",
            icon: "sound",
            color: theme.colors.red || theme.accent,
            title: qsTr("Sound"),
            subtitle: qsTr("Output volume, microphone level, and active audio devices"),
            keywords: "sound audio volume speaker headphones microphone mic mute pipewire output input"
        },
        {
            id: "display",
            icon: "display",
            color: theme.colors.yellow || theme.accent,
            title: qsTr("Display"),
            subtitle: qsTr("Monitors, brightness, Night Light, scaling, and text size"),
            keywords: "display monitor screen brightness night light warm scale rotation resolution text size font primary secondary mirror duplicate extend single"
        },
        {
            id: "appearance",
            icon: "appearance",
            color: theme.colors.magenta || theme.accent,
            title: qsTr("Appearance"),
            subtitle: qsTr("Themes, wallpapers, window corners, transparency, fonts, and icons"),
            keywords: "appearance theme wallpaper background dark light corners rounded sharp transparency glass blur animations font icons"
        },
        {
            id: "shell",
            icon: "shell",
            color: theme.colors.orange || theme.accent,
            title: qsTr("Desktop & Shell"),
            subtitle: qsTr("Status bar placement, application dock, and fullscreen desktop"),
            keywords: "desktop shell bar top bottom dock hide autohide fullscreen workspace"
        },
        {
            id: "notifications",
            icon: "notifications",
            color: theme.colors.red || theme.accent,
            title: qsTr("Notifications & Focus"),
            subtitle: qsTr("Do Not Disturb, idle screensaver, and crash capture alerts"),
            keywords: "notifications do not disturb dnd focus silence alerts screensaver crash"
        },
        {
            id: "power",
            icon: "power",
            color: theme.colors.green || theme.accent,
            title: qsTr("Power & Battery"),
            subtitle: qsTr("Battery status, power profiles, Stay Awake, and idle lock timers"),
            keywords: "power battery charging performance balanced saver stay awake sleep suspend idle lock timeout"
        },
        {
            id: "input",
            icon: "input",
            color: theme.colors.cyan || theme.accent,
            title: qsTr("Input & Devices"),
            subtitle: qsTr("Touchpad, touchscreen, keyboard top row, and hardware recovery"),
            keywords: "input touchpad trackpad touchscreen keyboard fn media keys restart hardware"
        },
        {
            id: "language",
            icon: "language",
            color: theme.colors.blue || theme.accent,
            title: qsTr("Language & Region"),
            subtitle: qsTr("Display language, regional formats, time zone, and NTP clock sync"),
            keywords: "language region locale format timezone time date clock ntp"
        },
        {
            id: "defaults",
            icon: "defaults",
            color: theme.colors.magenta || theme.accent,
            title: qsTr("Default Apps"),
            subtitle: qsTr("Default browser, terminal, editor, dictation, and coding agent"),
            keywords: "default apps browser terminal editor dictation agent chrome firefox foot code nvim"
        },
        {
            id: "about",
            icon: "about",
            color: theme.accent,
            title: qsTr("About"),
            subtitle: qsTr("Device identity, hardware specifications, and session power actions"),
            keywords: "about system info hardware cpu ram memory disk storage gpu kernel version uptime reboot shutdown logout lock update check updates upgrade channel"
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
                out.push({ pageIndex: i, data: c })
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

    function translatedStatus(key, detail) {
        if (key === "saved") return qsTr("Settings updated")
        if (key === "themeApplied") return qsTr("Theme applied")
        if (key === "wallpaperChanged") return qsTr("Switched to next wallpaper")
        if (key === "wifiOn") return qsTr("Wi-Fi turned on")
        if (key === "wifiOff") return qsTr("Wi-Fi turned off")
        if (key === "wifiConnected") return qsTr("Connected to Wi-Fi network")
        if (key === "networkDisconnected") return qsTr("Disconnected from network")
        if (key === "bluetoothOn") return qsTr("Bluetooth turned on")
        if (key === "bluetoothOff") return qsTr("Bluetooth turned off")
        if (key === "bluetoothConnected") return qsTr("Bluetooth device connected")
        if (key === "bluetoothDisconnected") return qsTr("Bluetooth device disconnected")
        if (key === "restarted") return qsTr("Service restarted")
        if (key === "updateLaunched") return qsTr("Opened Omarchy Update in terminal")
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
    Shortcut {
        sequence: "Escape"
        enabled: searchInput.activeFocus || win.searchQuery !== ""
        onActivated: {
            win.searchQuery = ""
            searchInput.text = ""
            searchInput.focus = false
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // Left sidebar (macOS System Settings / Windows 11 Settings navigation)
            Rectangle {
                Layout.preferredWidth: 268
                Layout.fillHeight: true
                color: theme.light ? Qt.rgba(0, 0, 0, 0.03) : Qt.rgba(1, 1, 1, 0.025)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.topMargin: 16
                    anchors.bottomMargin: 12
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 10

                    // User & device card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 58
                        radius: theme.radius
                        color: userHover.containsMouse
                               ? (theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.07))
                               : "transparent"

                        MouseArea {
                            id: userHover
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.selectPage(11)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 12

                            Rectangle {
                                Layout.preferredWidth: 38
                                Layout.preferredHeight: 38
                                radius: 19
                                color: theme.accent

                                Label {
                                    anchors.centerIn: parent
                                    text: backend.userName !== "" ? backend.userName.charAt(0).toUpperCase() : "O"
                                    font.pixelSize: 16
                                    font.weight: Font.Bold
                                    color: theme.accentForeground
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1

                                Label {
                                    Layout.fillWidth: true
                                    text: backend.userName !== "" ? backend.userName : qsTr("User")
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: backend.omarchyVersion !== ""
                                          ? "%1 • %2".arg(backend.hostName).arg(backend.omarchyVersion)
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
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 36
                        radius: Math.min(6, theme.radius)
                        color: theme.light ? Qt.rgba(0, 0, 0, 0.055) : Qt.rgba(1, 1, 1, 0.065)
                        border.width: 1
                        border.color: searchInput.activeFocus
                                      ? theme.accent
                                      : (theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.09))

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 8
                            spacing: 6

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

                    // Category list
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

                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool selected: modelData.pageIndex === win.currentPage

                                width: ListView.view.width
                                height: 42
                                radius: Math.min(6, theme.radius)
                                color: selected
                                       ? (theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.10))
                                       : (rowMouse.containsMouse
                                          ? (theme.light ? Qt.rgba(0, 0, 0, 0.04) : Qt.rgba(1, 1, 1, 0.05))
                                          : "transparent")

                                // Windows 11-style active accent pill along the leading edge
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

                    // Bottom hint
                    Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 6
                        text: qsTr("Press ? for shortcuts")
                        font.pixelSize: 11
                        color: theme.colors.muted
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
                        implicitHeight: headerRow.implicitHeight + 36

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
                        radius: Math.min(6, theme.radius)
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
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: width
                        contentHeight: pageStack.implicitHeight + 48
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        StackLayout {
                            id: pageStack
                            anchors.top: parent.top
                            anchors.topMargin: 20
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Math.min(pageScroll.width - 56, 760)
                            currentIndex: win.currentPage

                            NetworkPage {
                                onRequestWifiPassword: function(ssid) {
                                    win.pendingWifiSsid = ssid
                                    wifiPasswordDialog.open()
                                }
                            }
                            BluetoothPage {}
                            SoundPage {}
                            DisplayPage {}
                            AppearancePage {}
                            ShellPage {}
                            NotificationsPage {}
                            PowerPage {}
                            InputPage {}
                            LanguagePage {}
                            DefaultsPage {}
                            AboutPage {
                                onRequestSystemAction: function(action, prompt) {
                                    win.pendingSystemAction = action
                                    win.pendingSystemPrompt = prompt
                                    confirmActionDialog.open()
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
        onAccepted: {
            backend.connectWifi(win.pendingWifiSsid, wifiPassField.text)
        }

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

    // Confirmation Dialog for destructive session actions
    Dialog {
        id: confirmActionDialog
        objectName: "confirmActionDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Confirm Action")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: backend.systemAction(win.pendingSystemAction)

        ColumnLayout {
            implicitWidth: 340
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: win.pendingSystemPrompt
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
