import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("POINTING & TOUCH")
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Touchpad")
            subtitle: qsTr("Enable or disable the built-in laptop touchpad.")

            Switch {
                objectName: "touchpadSwitch"
                checked: backend.touchpadEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setTouchpadEnabled(checked)
            }
        }

        SettingsRow {
            title: qsTr("Touchscreen")
            subtitle: qsTr("Enable or disable touch input on supported displays.")

            Switch {
                checked: backend.touchscreenEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setTouchscreenEnabled(checked)
            }
        }
    }

    SectionHeader { text: qsTr("KEYBOARD") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Top Row Keys")
            subtitle: backend.keyboardTopRow === "unsupported"
                      ? qsTr("Hardware top-row switching is not supported on this keyboard.")
                      : qsTr("Choose whether top-row keys send media actions or standard F1–F12 keys.")

            SegmentedBar {
                visible: backend.keyboardTopRow !== "unsupported"
                currentValue: backend.keyboardTopRow
                options: [
                    { value: "mediakeys", label: qsTr("Media Keys") },
                    { value: "fnkeys", label: qsTr("Function Keys") }
                ]
                onSelected: function(v) { backend.setKeyboardTopRow(v) }
            }
        }
    }

    SectionHeader { text: qsTr("HARDWARE RECOVERY") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Restart Trackpad Driver")
            subtitle: qsTr("Reload the touchpad module if gestures or cursor tracking stall.")

            AccentButton {
                text: qsTr("Restart")
                onClicked: backend.restartService("trackpad")
            }
        }

        SettingsRow {
            title: qsTr("Restart Audio Stack")
            subtitle: qsTr("Restart PipeWire and WirePlumber if audio devices disappear.")

            AccentButton {
                text: qsTr("Restart")
                onClicked: backend.restartService("audio")
            }
        }
    }
}
