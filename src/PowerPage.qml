import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    Layout.fillWidth: true
    spacing: 12

    Timer {
        interval: 10000
        repeat: true
        running: page.visible
        onTriggered: backend.refreshBatteryOnly()
    }

    readonly property var powerProfileOptions: {
        void translator.language
        const all = [
            { value: "power-saver", label: qsTr("Power Saver") },
            { value: "balanced", label: qsTr("Balanced") },
            { value: "performance", label: qsTr("Performance") }
        ]
        if (!backend.availablePowerProfiles || backend.availablePowerProfiles.length === 0)
            return all
        let out = []
        for (let i = 0; i < all.length; ++i) {
            if (backend.availablePowerProfiles.indexOf(all[i].value) >= 0)
                out.push(all[i])
        }
        return out.length > 0 ? out : all
    }

    // Hero battery card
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

                UsageBar {
                    visible: backend.hasBattery
                    Layout.fillWidth: true
                    barHeight: 10
                    fraction: backend.batteryPercent / 100.0
                    fillColor: backend.batteryPercent <= 20
                               ? (theme.colors.red || "#f7768e")
                               : (theme.colors.green || theme.accent)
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
                options: page.powerProfileOptions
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
                focusPolicy: Qt.TabFocus
                onToggled: backend.setStayAwake(checked)
            }
        }

        SettingsRow {
            title: qsTr("Suspend in System Menu")
            subtitle: qsTr("Allow suspending the machine from the Omarchy power menu.")

            Switch {
                checked: backend.suspendEnabled
                focusPolicy: Qt.TabFocus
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
                    { value: "900", label: qsTr("15 min") },
                    { value: "0", label: qsTr("Off") }
                ]
                onSelected: function(v) {
                    const ss = Number(v)
                    const lock = (ss > 0 && backend.idleLockSeconds > 0 && backend.idleLockSeconds < ss)
                                 ? ss
                                 : backend.idleLockSeconds
                    backend.setIdleTimers(ss, lock)
                }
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
                    { value: "1800", label: qsTr("30 min") },
                    { value: "0", label: qsTr("Off") }
                ]
                onSelected: function(v) {
                    const lock = Number(v)
                    const ss = (lock > 0 && backend.idleScreensaverSeconds > lock)
                               ? lock
                               : backend.idleScreensaverSeconds
                    backend.setIdleTimers(ss, lock)
                }
            }
        }
    }
}
