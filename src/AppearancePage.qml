import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("THEME & WALLPAPER")
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Active Theme")
            subtitle: backend.currentTheme !== "" ? backend.currentTheme : qsTr("System default")

            AccentButton {
                highlighted: true
                text: qsTr("Next Wallpaper")
                onClicked: backend.nextWallpaper()
            }
        }

        Item {
            visible: backend.availableThemes.length > 0
            Layout.fillWidth: true
            implicitHeight: themeFlow.implicitHeight + 28

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                height: 1
                color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
            }

            Flow {
                id: themeFlow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 16
                spacing: 8

                Repeater {
                    model: backend.availableThemes
                    delegate: Rectangle {
                        required property string modelData
                        readonly property bool isCurrent: modelData === backend.currentTheme

                        implicitWidth: Math.min(220, themeChipLabel.implicitWidth + 24)
                        implicitHeight: 34
                        radius: Math.min(5, theme.radius)
                        color: isCurrent
                               ? theme.accent
                               : (chipMouse.containsMouse
                                  ? (theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.11))
                                  : (theme.light ? Qt.rgba(0, 0, 0, 0.045) : Qt.rgba(1, 1, 1, 0.055)))
                        border.width: 1
                        border.color: isCurrent
                                      ? theme.accent
                                      : (theme.light ? Qt.rgba(0, 0, 0, 0.10) : Qt.rgba(1, 1, 1, 0.10))

                        Label {
                            id: themeChipLabel
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData
                            font.pixelSize: 12
                            font.weight: isCurrent ? Font.DemiBold : Font.Normal
                            color: isCurrent ? theme.accentForeground : theme.foreground
                            elide: Text.ElideRight
                        }

                        MouseArea {
                            id: chipMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (!isCurrent)
                                    backend.setTheme(modelData)
                            }
                        }
                    }
                }
            }
        }
    }

    SectionHeader { text: qsTr("WINDOW STYLE") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Window Corners")
            subtitle: qsTr("Use sharp corners, rounded corners, or follow the active theme.")

            SegmentedBar {
                currentValue: backend.windowCorners
                options: [
                    { value: "theme", label: qsTr("Theme") },
                    { value: "sharp", label: qsTr("Sharp") },
                    { value: "rounded", label: qsTr("Rounded") }
                ]
                onSelected: function(v) { backend.setWindowCorners(v) }
            }
        }

        SettingsRow {
            title: qsTr("Window Transparency")
            subtitle: qsTr("Control window opacity and blur intensity.")

            SegmentedBar {
                currentValue: backend.windowTransparency
                options: [
                    { value: "opaque", label: qsTr("Opaque") },
                    { value: "transparent", label: qsTr("Transparent") },
                    { value: "glassy", label: qsTr("Glassy") }
                ]
                onSelected: function(v) { backend.setWindowTransparency(v) }
            }
        }

        SettingsRow {
            title: qsTr("Animations & Visual Effects")
            subtitle: qsTr("Enable smooth window animations, shadows, and blur.")

            Switch {
                objectName: "animationsSwitch"
                checked: backend.animationsEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setAnimationsEnabled(checked)
            }
        }
    }

    SectionHeader { text: qsTr("TYPOGRAPHY & ICONS") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Monospace Font")
            subtitle: qsTr("Used in terminals, editors, and the desktop shell.")

            ComboBox {
                implicitWidth: 220
                Material.roundedScale: theme.radius
                model: backend.availableFonts
                currentIndex: Math.max(0, backend.availableFonts.indexOf(backend.currentFont))
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0 && idx < backend.availableFonts.length)
                        backend.setFont(backend.availableFonts[idx])
                }
            }
        }

        SettingsRow {
            title: qsTr("App Icon Set")
            subtitle: qsTr("Choose the desktop icon style independent of the theme.")

            SegmentedBar {
                visible: backend.availableIconSets.length > 0
                currentValue: backend.currentIconSet
                options: {
                    let list = []
                    for (let i = 0; i < backend.availableIconSets.length; ++i)
                        list.push({ value: backend.availableIconSets[i], label: backend.availableIconSets[i] })
                    return list
                }
                onSelected: function(v) { backend.setIconSet(v) }
            }
        }
    }
}
