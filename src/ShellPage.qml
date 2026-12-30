import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("STATUS BAR")
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Show Status Bar")
            subtitle: qsTr("Display the Omarchy bar along the edge of your workspace.")

            Switch {
                objectName: "barVisibleSwitch"
                checked: backend.barVisible
                focusPolicy: Qt.TabFocus
                onToggled: backend.setBarVisible(checked)
            }
        }

        SettingsRow {
            title: qsTr("Bar Position")
            subtitle: qsTr("Choose which screen edge holds the status bar.")

            SegmentedBar {
                currentValue: backend.barPosition
                options: [
                    { value: "top", label: qsTr("Top") },
                    { value: "bottom", label: qsTr("Bottom") },
                    { value: "left", label: qsTr("Left") },
                    { value: "right", label: qsTr("Right") }
                ]
                onSelected: function(v) { backend.setBarPosition(v) }
            }
        }

        SettingsRow {
            title: qsTr("Bar Background")
            subtitle: qsTr("Pick a solid, glassy, or transparent bar surface.")

            SegmentedBar {
                currentValue: backend.barBackground
                options: [
                    { value: "opaque", label: qsTr("Opaque") },
                    { value: "glassy", label: qsTr("Glassy") },
                    { value: "none", label: qsTr("None") }
                ]
                onSelected: function(v) { backend.setBarBackground(v) }
            }
        }
    }

    SectionHeader { text: qsTr("DOCK") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Dock Visibility")
            subtitle: qsTr("Decide when the application dock appears on screen.")

            SegmentedBar {
                currentValue: backend.dockVisibility
                options: [
                    { value: "always", label: qsTr("Always") },
                    { value: "first-app", label: qsTr("Smart") },
                    { value: "hidden", label: qsTr("Auto-hide") },
                    { value: "off", label: qsTr("Off") }
                ]
                onSelected: function(v) { backend.setDockVisibility(v) }
            }
        }

        SettingsRow {
            title: qsTr("Dock Position")
            subtitle: qsTr("Place the dock along any edge of the screen.")

            SegmentedBar {
                currentValue: backend.dockPosition
                options: [
                    { value: "bottom", label: qsTr("Bottom") },
                    { value: "left", label: qsTr("Left") },
                    { value: "right", label: qsTr("Right") },
                    { value: "top", label: qsTr("Top") }
                ]
                onSelected: function(v) { backend.setDockPosition(v) }
            }
        }
    }

    SectionHeader { text: qsTr("WORKSPACE") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Fullscreen Desktop")
            subtitle: qsTr("Hide the status bar and remove window gaps for distraction-free focus.")

            Switch {
                checked: backend.fullscreenDesktop
                focusPolicy: Qt.TabFocus
                onToggled: backend.setFullscreenDesktop(checked)
            }
        }

        SettingsRow {
            title: qsTr("Restart Omarchy Shell")
            subtitle: qsTr("Reload the bar, dock, and notification daemon.")

            AccentButton {
                text: qsTr("Restart Shell")
                onClicked: backend.restartShell()
            }
        }
    }
}
