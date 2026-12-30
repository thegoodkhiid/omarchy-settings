import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("FOCUS")
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Do Not Disturb")
            subtitle: qsTr("Silence incoming desktop notifications until turned back off.")

            Switch {
                objectName: "dndSwitch"
                checked: backend.doNotDisturb
                focusPolicy: Qt.TabFocus
                onToggled: backend.setDoNotDisturb(checked)
            }
        }
    }

    SectionHeader { text: qsTr("SYSTEM ALERTS & IDLE") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Screensaver on Idle")
            subtitle: qsTr("Show the Omarchy screensaver after the desktop becomes idle.")

            Switch {
                checked: backend.screensaverEnabled
                focusPolicy: Qt.TabFocus
                onToggled: backend.setScreensaverEnabled(checked)
            }
        }

        SettingsRow {
            title: qsTr("Crash Capture Notifications")
            subtitle: qsTr("Notify when a background or desktop application crashes.")

            Switch {
                checked: backend.crashCaptureEnabled
                focusPolicy: Qt.TabFocus
                onToggled: backend.setCrashCaptureEnabled(checked)
            }
        }
    }
}
