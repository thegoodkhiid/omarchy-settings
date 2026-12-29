import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    signal requestSystemAction(string action, string label)
    signal requestChannelSwitch(string channel)
    signal requestRebootToWindows()

    Layout.fillWidth: true
    spacing: 12

    function formatUptime(secs) {
        void translator.language
        var days = Math.floor(secs / 86400)
        var hours = Math.floor((secs % 86400) / 3600)
        var mins = Math.floor((secs % 3600) / 60)
        if (days > 0)
            return qsTr("%1 d %2 h %3 m").arg(days).arg(hours).arg(mins)
        if (hours > 0)
            return qsTr("%1 h %2 m").arg(hours).arg(mins)
        return qsTr("%1 m").arg(Math.max(1, mins))
    }

    // Device hero banner inspired by macOS About This Mac & Windows 11 System About
    SettingsCard {
        Item {
            Layout.fillWidth: true
            implicitHeight: heroRow.implicitHeight + 36

            RowLayout {
                id: heroRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 18
                spacing: 18

                Rectangle {
                    Layout.preferredWidth: 58
                    Layout.preferredHeight: 58
                    radius: Math.min(14, Math.max(6, theme.radius))
                    color: theme.accent

                    Label {
                        anchors.centerIn: parent
                        text: backend.hostName !== "" ? backend.hostName.charAt(0).toUpperCase() : "O"
                        font.pixelSize: 26
                        font.weight: Font.Bold
                        color: theme.accentForeground
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Label {
                        Layout.fillWidth: true
                        text: backend.hostName !== "" ? backend.hostName : qsTr("Omarchy Computer")
                        font.pixelSize: 20
                        font.weight: Font.Bold
                        color: theme.foreground
                        horizontalAlignment: Text.AlignLeft
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: backend.hardwareModel !== "" || backend.hardwareVendor !== ""
                        text: [backend.hardwareVendor, backend.hardwareModel].filter(function(s) { return s !== "" }).join(" • ")
                        font.pixelSize: 13
                        color: theme.colors.muted
                        horizontalAlignment: Text.AlignLeft
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        Layout.topMargin: 4
                        spacing: 8

                        Rectangle {
                            implicitWidth: osBadge.implicitWidth + 16
                            implicitHeight: 24
                            radius: Math.min(4, theme.radius)
                            color: Qt.alpha(theme.accent, 0.18)

                            Label {
                                id: osBadge
                                anchors.centerIn: parent
                                text: backend.omarchyVersion !== ""
                                      ? "%1 %2".arg(backend.osName).arg(backend.omarchyVersion)
                                      : backend.osName
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: theme.accent
                            }
                        }

                        Label {
                            text: qsTr("Uptime %1").arg(formatUptime(backend.uptimeSeconds))
                            font.pixelSize: 12
                            color: theme.colors.muted
                        }
                    }
                }
            }
        }
    }

    SectionHeader { text: qsTr("SOFTWARE UPDATE") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Omarchy & System Updates")
            subtitle: {
                void translator.language
                if (backend.updateState === "checking")
                    return qsTr("Checking for Omarchy and system package updates…")
                if (backend.updateState === "available") {
                    if (backend.omarchyUpdateInfo !== "" && backend.pendingPackageUpdates > 1)
                        return qsTr("%1 • %Ln updates available", "", backend.pendingPackageUpdates).arg(backend.omarchyUpdateInfo)
                    return qsTr("%Ln updates available", "", backend.pendingPackageUpdates)
                }
                if (backend.updateState === "upToDate") {
                    const checked = backend.lastUpdateCheckMs > 0
                                    ? new Date(backend.lastUpdateCheckMs).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
                                    : ""
                    return checked !== ""
                           ? qsTr("Your system is up to date • Checked at %1").arg(checked)
                           : qsTr("Your system is up to date")
                }
                if (backend.updateState === "error")
                    return qsTr("Could not check for updates: %1").arg(backend.updateError)
                return backend.updateChannel !== ""
                       ? qsTr("Release channel: %1").arg(backend.updateChannel)
                       : qsTr("Check for Omarchy and system package updates.")
            }

            BusyIndicator {
                visible: backend.updateState === "checking"
                running: backend.updateState === "checking"
                implicitWidth: 24
                implicitHeight: 24
            }

            Rectangle {
                visible: backend.updateState === "upToDate" || backend.updateState === "available"
                implicitWidth: updBadgeLabel.implicitWidth + 16
                implicitHeight: 24
                radius: Math.min(4, theme.radius)
                color: backend.updateState === "upToDate"
                       ? Qt.alpha(theme.colors.green || theme.accent, 0.20)
                       : Qt.alpha(theme.accent, 0.20)

                Label {
                    id: updBadgeLabel
                    anchors.centerIn: parent
                    text: backend.updateState === "upToDate" ? qsTr("Up to date") : qsTr("Updates available")
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    color: backend.updateState === "upToDate" ? (theme.colors.green || theme.accent) : theme.accent
                }
            }

            AccentButton {
                objectName: "checkUpdatesButton"
                highlighted: backend.updateState !== "available"
                enabled: backend.updateState !== "checking"
                text: backend.updateState === "checking" ? qsTr("Checking…") : qsTr("Check for Updates")
                onClicked: backend.checkForUpdates()
            }

            AccentButton {
                objectName: "runUpdateButton"
                visible: backend.updateState === "available"
                highlighted: true
                text: qsTr("Update Now")
                onClicked: backend.runSystemUpdate()
            }
        }

        // Pending updates summary list (up to 6 packages)
        Item {
            visible: backend.updateState === "available" && backend.availableUpdates.length > 0
            Layout.fillWidth: true
            implicitHeight: pkgListCol.implicitHeight + 24

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                height: 1
                color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
            }

            ColumnLayout {
                id: pkgListCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 16
                spacing: 4

                Repeater {
                    model: backend.availableUpdates.slice(0, 6)
                    delegate: Label {
                        required property string modelData
                        Layout.fillWidth: true
                        text: modelData
                        font.pixelSize: 12
                        font.family: "monospace"
                        color: theme.colors.muted
                        horizontalAlignment: Text.AlignLeft
                        elide: Text.ElideRight
                    }
                }

                Label {
                    visible: backend.availableUpdates.length > 6
                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    text: qsTr("and %Ln more", "", backend.availableUpdates.length - 6)
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: theme.accent
                    horizontalAlignment: Text.AlignLeft
                }
            }
        }

        SettingsRow {
            title: qsTr("Release Channel")
            subtitle: qsTr("Choose which Omarchy update stream to follow (switches in terminal).")

            SegmentedBar {
                objectName: "updateChannelBar"
                currentValue: backend.updateChannel !== "" ? backend.updateChannel : "stable"
                options: [
                    { value: "stable", label: qsTr("Stable") },
                    { value: "rc", label: qsTr("RC") },
                    { value: "edge", label: qsTr("Edge") }
                ]
                onSelected: function(v) { page.requestChannelSwitch(v) }
            }
        }

        SettingsRow {
            title: qsTr("System Firmware")
            subtitle: qsTr("Check for and install BIOS, UEFI, and device firmware updates via fwupd.")

            AccentButton {
                text: qsTr("Update Firmware")
                onClicked: backend.updateFirmware()
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 10

        SectionHeader {
            Layout.topMargin: 0
            Layout.bottomMargin: 0
            text: qsTr("HARDWARE SPECIFICATIONS")
        }

        AccentButton {
            text: qsTr("Copy Info")
            onClicked: backend.copySystemInfo()
        }
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Processor")
            subtitle: {
                void translator.language
                if (backend.cpuModel === "")
                    return qsTr("Unknown")
                return backend.cpuCores > 0
                       ? qsTr("%1 (%2 threads)")
                           .arg(backend.cpuModel)
                           .arg(Number(backend.cpuCores).toLocaleString(Qt.locale(), "f", 0))
                       : backend.cpuModel
            }
        }

        SettingsRow {
            title: qsTr("Graphics")
            subtitle: backend.gpuModel !== "" ? backend.gpuModel : qsTr("Integrated graphics")
        }

        SettingsRow {
            title: qsTr("Memory")
            subtitle: {
                void translator.language
                return qsTr("%1 GB used of %2 GB")
                    .arg(backend.memoryUsedGb.toLocaleString(Qt.locale(), "f", 1))
                    .arg(backend.memoryTotalGb.toLocaleString(Qt.locale(), "f", 1))
            }

            Rectangle {
                Layout.preferredWidth: 140
                Layout.preferredHeight: 8
                radius: Math.min(4, theme.radius)
                color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.10)

                Rectangle {
                    height: parent.height
                    width: parent.width * (backend.memoryTotalGb > 0
                                           ? Math.max(0, Math.min(1, backend.memoryUsedGb / backend.memoryTotalGb))
                                           : 0)
                    radius: parent.radius
                    color: theme.colors.blue || theme.accent
                }
            }
        }

        SettingsRow {
            title: qsTr("Storage (/)")
            subtitle: {
                void translator.language
                return qsTr("%1 GB used of %2 GB")
                    .arg(backend.diskUsedGb.toLocaleString(Qt.locale(), "f", 1))
                    .arg(backend.diskTotalGb.toLocaleString(Qt.locale(), "f", 1))
            }

            Rectangle {
                Layout.preferredWidth: 140
                Layout.preferredHeight: 8
                radius: Math.min(4, theme.radius)
                color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.10)

                Rectangle {
                    height: parent.height
                    width: parent.width * (backend.diskTotalGb > 0
                                           ? Math.max(0, Math.min(1, backend.diskUsedGb / backend.diskTotalGb))
                                           : 0)
                    radius: parent.radius
                    color: theme.colors.magenta || theme.accent
                }
            }
        }

        SettingsRow {
            title: qsTr("Linux Kernel")
            subtitle: backend.kernelVersion
        }
    }

    SectionHeader { text: qsTr("SESSION & BOOT") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Power & Session Actions")
            subtitle: qsTr("Lock, sign out, restart, or shut down this computer.")

            AccentButton {
                text: qsTr("Lock")
                onClicked: backend.systemAction("lock")
            }

            AccentButton {
                text: qsTr("Log Out")
                onClicked: page.requestSystemAction("logout", qsTr("Log out of your current session?"))
            }

            AccentButton {
                text: qsTr("Reboot")
                onClicked: page.requestSystemAction("reboot", qsTr("Restart this computer now?"))
            }

            AccentButton {
                danger: true
                text: qsTr("Shut Down")
                onClicked: page.requestSystemAction("shutdown", qsTr("Shut down this computer now?"))
            }
        }

        SettingsRow {
            title: qsTr("Boot Options")
            subtitle: backend.hasWindowsBootEntry
                      ? qsTr("Restart once into Windows Boot Manager or enter UEFI/BIOS firmware setup.")
                      : qsTr("Restart directly into your computer's UEFI/BIOS firmware setup.")

            AccentButton {
                objectName: "rebootWindowsButton"
                visible: backend.hasWindowsBootEntry
                highlighted: true
                text: qsTr("Reboot to Windows")
                onClicked: page.requestRebootToWindows()
            }

            AccentButton {
                objectName: "rebootFirmwareButton"
                text: qsTr("Reboot to BIOS")
                onClicked: page.requestSystemAction("firmware", qsTr("Restart into BIOS/UEFI firmware setup now?"))
            }
        }
    }
}
