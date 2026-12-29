import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    // Hero battery card inspired by Windows 11 & macOS Battery settings
    SettingsCard {
        Item {
            Layout.fillWidth: true
            implicitHeight: batteryCol.implicitHeight + 32

            ColumnLayout {
                id: batteryCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 18
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Label {
                        text: {
                            void translator.language
                            if (!backend.hasBattery)
                                return qsTr("Plugged In")
                            return qsTr("%1%").arg(Number(backend.batteryPercent).toLocaleString(Qt.locale(), "f", 0))
                        }
                        font.pixelSize: 28
                        font.weight: Font.Bold
                        color: theme.foreground
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            text: backend.hasBattery
                                  ? (backend.batteryStatus !== "" ? backend.batteryStatus : qsTr("Battery"))
                                  : qsTr("AC Power")
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            color: theme.foreground
                        }

                        Label {
                            text: backend.onAcPower
                                  ? qsTr("Power adapter connected")
                                  : (backend.hasBattery ? qsTr("Running on battery") : qsTr("Desktop power source"))
                            font.pixelSize: 12
                            color: theme.colors.muted
                        }
                    }
                }

                // Battery bar
                Rectangle {
                    visible: backend.hasBattery
                    Layout.fillWidth: true
                    Layout.preferredHeight: 10
                    radius: Math.min(5, theme.radius)
                    color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.10)

                    Rectangle {
                        height: parent.height
                        width: parent.width * Math.max(0, Math.min(1, backend.batteryPercent / 100.0))
                        radius: parent.radius
                        color: backend.batteryPercent <= 20
                               ? (theme.colors.red || "#f7768e")
                               : (theme.colors.green || theme.accent)
                    }
                }
            }
        }
    }

    SectionHeader { text: qsTr("POWER MODE") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Power Profile")
            subtitle: qsTr("Balance battery life, thermal output, and CPU performance.")

            SegmentedBar {
                currentValue: backend.powerProfile
                options: [
                    { value: "power-saver", label: qsTr("Power Saver") },
                    { value: "balanced", label: qsTr("Balanced") },
                    { value: "performance", label: qsTr("Performance") }
                ]
                onSelected: function(v) { backend.setPowerProfile(v) }
            }
        }
    }

    SectionHeader { text: qsTr("SLEEP & IDLE") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Stay Awake")
            subtitle: qsTr("Prevent the screen from dimming, locking, or sleeping while idle.")

            Switch {
                objectName: "stayAwakeSwitch"
                checked: backend.stayAwake
                focusPolicy: Qt.NoFocus
                onToggled: backend.setStayAwake(checked)
            }
        }

        SettingsRow {
            title: qsTr("Suspend in System Menu")
            subtitle: qsTr("Allow suspending the machine from the Omarchy power menu.")

            Switch {
                checked: backend.suspendEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setSuspendEnabled(checked)
            }
        }

        SettingsRow {
            title: qsTr("Screensaver Timeout")
            subtitle: qsTr("Start the screensaver after this period of inactivity.")

            SegmentedBar {
                currentValue: String(backend.idleScreensaverSeconds)
                options: [
                    { value: "120", label: qsTr("2 min") },
                    { value: "300", label: qsTr("5 min") },
                    { value: "600", label: qsTr("10 min") },
                    { value: "900", label: qsTr("15 min") }
                ]
                onSelected: function(v) { backend.setIdleTimers(Number(v), backend.idleLockSeconds) }
            }
        }

        SettingsRow {
            title: qsTr("Screen Lock Timeout")
            subtitle: qsTr("Lock the desktop automatically after this period of inactivity.")

            SegmentedBar {
                currentValue: String(backend.idleLockSeconds)
                options: [
                    { value: "300", label: qsTr("5 min") },
                    { value: "600", label: qsTr("10 min") },
                    { value: "900", label: qsTr("15 min") },
                    { value: "1800", label: qsTr("30 min") }
                ]
                onSelected: function(v) { backend.setIdleTimers(backend.idleScreensaverSeconds, Number(v)) }
            }
        }
    }
}
