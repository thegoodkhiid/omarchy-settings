import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    signal requestInstallTheme()

    Layout.fillWidth: true
    spacing: 12

    function previewFillMode(mode) {
        if (mode === "fit") return Image.PreserveAspectFit
        if (mode === "stretch") return Image.Stretch
        if (mode === "center") return Image.Pad
        if (mode === "tile") return Image.Tile
        return Image.PreserveAspectCrop
    }

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("WALLPAPER")
    }

    SettingsCard {
        // Live wallpaper preview banner modeled after macOS & Windows 11 Personalization
        Item {
            Layout.fillWidth: true
            implicitHeight: 228

            Rectangle {
                id: previewFrame
                anchors.fill: parent
                anchors.margins: 16
                radius: Math.min(8, theme.radius)
                color: theme.background
                border.width: 1
                border.color: theme.light ? Qt.rgba(0, 0, 0, 0.14) : Qt.rgba(1, 1, 1, 0.14)
                clip: true

                Image {
                    id: wallpaperImage
                    objectName: "wallpaperPreview"
                    anchors.fill: parent
                    anchors.margins: 1
                    visible: backend.currentWallpaperUrl.toString() !== "" && !backend.currentWallpaperIsVideo
                    source: backend.currentWallpaperUrl
                    fillMode: previewFillMode(backend.wallpaperScaling)
                    asynchronous: true
                    smooth: true
                    cache: false
                }

                Label {
                    anchors.centerIn: parent
                    visible: backend.currentWallpaperPath === "" || backend.currentWallpaperIsVideo
                    text: backend.currentWallpaperIsVideo
                          ? qsTr("Video wallpaper active")
                          : qsTr("No wallpaper selected")
                    font.pixelSize: 13
                    color: theme.colors.muted
                }

                // Floating filename caption badge
                Rectangle {
                    visible: backend.currentWallpaperName !== ""
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 10
                    implicitWidth: Math.min(previewFrame.width - 24, captionLbl.implicitWidth + 18)
                    implicitHeight: 26
                    radius: Math.min(5, theme.radius)
                    color: Qt.rgba(0, 0, 0, 0.62)

                    Label {
                        id: captionLbl
                        anchors.fill: parent
                        anchors.leftMargin: 9
                        anchors.rightMargin: 9
                        verticalAlignment: Text.AlignVCenter
                        text: backend.currentWallpaperName
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        color: "#ffffff"
                        elide: Text.ElideRight
                    }
                }
            }
        }

        SettingsRow {
            title: qsTr("Wallpaper")
            subtitle: backend.currentWallpaperName !== ""
                      ? backend.currentWallpaperName
                      : qsTr("Choose an image from this theme or from your files.")

            AccentButton {
                objectName: "chooseWallpaperButton"
                text: qsTr("Choose Image…")
                onClicked: backend.chooseWallpaperFile(qsTr("Choose Wallpaper"))
            }

            AccentButton {
                highlighted: true
                text: qsTr("Next Wallpaper")
                onClicked: backend.nextWallpaper()
            }
        }

        // Theme wallpaper strip for one-click selection
        Item {
            visible: backend.availableWallpapers.length > 0
            Layout.fillWidth: true
            implicitHeight: 88

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                height: 1
                color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
            }

            Flickable {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.topMargin: 14
                anchors.bottomMargin: 14
                clip: true
                contentWidth: thumbRow.implicitWidth
                contentHeight: height
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds

                Row {
                    id: thumbRow
                    spacing: 10
                    height: parent.height

                    Repeater {
                        model: backend.availableWallpapers
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool active: modelData.path === backend.currentWallpaperPath

                            width: 96
                            height: 60
                            radius: Math.min(5, theme.radius)
                            color: theme.background
                            border.width: active ? 2 : 1
                            border.color: active
                                          ? theme.accent
                                          : (thumbMouse.containsMouse
                                             ? theme.foreground
                                             : (theme.light ? Qt.rgba(0, 0, 0, 0.14) : Qt.rgba(1, 1, 1, 0.14)))
                            clip: true

                            Image {
                                anchors.fill: parent
                                anchors.margins: active ? 2 : 1
                                visible: !modelData.isVideo
                                source: modelData.url
                                sourceSize.width: 192
                                sourceSize.height: 120
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                smooth: true
                            }

                            Label {
                                anchors.centerIn: parent
                                visible: modelData.isVideo
                                text: qsTr("Video")
                                font.pixelSize: 11
                                color: theme.colors.muted
                            }

                            MouseArea {
                                id: thumbMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (!active)
                                        backend.setWallpaper(modelData.path)
                                }
                            }
                        }
                    }
                }
            }
        }

        SettingsRow {
            title: qsTr("Wallpaper Scaling")
            subtitle: qsTr("Choose how the wallpaper fits your display.")

            SegmentedBar {
                objectName: "wallpaperScalingBar"
                currentValue: backend.wallpaperScaling
                options: [
                    { value: "fill", label: qsTr("Fill") },
                    { value: "fit", label: qsTr("Fit") },
                    { value: "stretch", label: qsTr("Stretch") },
                    { value: "center", label: qsTr("Center") },
                    { value: "tile", label: qsTr("Tile") }
                ]
                onSelected: function(v) { backend.setWallpaperScaling(v) }
            }
        }
    }

    SectionHeader { text: qsTr("THEME") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Active Theme")
            subtitle: qsTr("Choose an Omarchy color palette from the installed themes.")

            ComboBox {
                id: themeBox
                objectName: "themeComboBox"
                implicitWidth: 230
                Material.roundedScale: theme.radius
                model: backend.availableThemes
                currentIndex: Math.max(0, backend.availableThemes.indexOf(backend.currentTheme))
                enabled: backend.availableThemes.length > 0
                focusPolicy: Qt.NoFocus
                onActivated: function(idx) {
                    if (idx >= 0 && idx < backend.availableThemes.length)
                        backend.setTheme(backend.availableThemes[idx])
                }
            }
        }

        SettingsRow {
            title: qsTr("Install New Theme")
            subtitle: qsTr("Add a community theme from a GitHub link or Omarchy install command.")

            AccentButton {
                text: qsTr("Update Themes")
                onClicked: backend.updateThemes()
            }

            AccentButton {
                objectName: "installThemeButton"
                highlighted: true
                text: qsTr("Install Theme…")
                onClicked: page.requestInstallTheme()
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
                implicitWidth: 230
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
