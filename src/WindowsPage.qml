import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Hyprland Windows & Visual Effects controls: layout, gaps, borders, rounding,
// opacity, dimming, blur, and drop shadows.
ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    RowLayout {
        Layout.fillWidth: true

        SectionHeader {
            Layout.topMargin: 0
            Layout.bottomMargin: 0
            text: qsTr("WINDOW LAYOUT")
        }

        AccentButton {
            objectName: "resetWindowsButton"
            text: qsTr("Reset Defaults")
            onClicked: backend.resetWindowsSettings()
        }
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Default Workspace Layout")
            subtitle: qsTr("Choose how newly opened windows arrange themselves.")

            SegmentedBar {
                objectName: "workspaceLayoutBar"
                currentValue: backend.workspaceLayout
                options: [
                    { value: "dwindle", label: qsTr("Tiling") },
                    { value: "scrolling", label: qsTr("Scrolling") },
                    { value: "floating", label: qsTr("Floating") }
                ]
                onSelected: function(v) { backend.setWorkspaceLayout(v) }
            }
        }
    }

    SectionHeader { text: qsTr("GAPS & BORDERS") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Inner Gaps")
            subtitle: {
                void translator.language
                return qsTr("%1 px between tiled windows").arg(Number(backend.gapsIn).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 0
                to: 30
                stepSize: 1
                value: backend.gapsIn
                focusPolicy: Qt.NoFocus
                onMoved: backend.setGapsIn(Math.round(value))
            }
        }

        SettingsRow {
            title: qsTr("Outer Gaps")
            subtitle: {
                void translator.language
                return qsTr("%1 px around screen edges").arg(Number(backend.gapsOut).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 0
                to: 40
                stepSize: 1
                value: backend.gapsOut
                focusPolicy: Qt.NoFocus
                onMoved: backend.setGapsOut(Math.round(value))
            }
        }

        SettingsRow {
            title: qsTr("Border Width")
            subtitle: {
                void translator.language
                return qsTr("%1 px").arg(Number(backend.borderSize).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 0
                to: 8
                stepSize: 1
                value: backend.borderSize
                focusPolicy: Qt.NoFocus
                onMoved: backend.setBorderSize(Math.round(value))
            }
        }

        SettingsRow {
            title: qsTr("Corner Radius")
            subtitle: {
                void translator.language
                return qsTr("%1 px rounding").arg(Number(backend.windowRounding).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 0
                to: 24
                stepSize: 1
                value: backend.windowRounding
                focusPolicy: Qt.NoFocus
                onMoved: backend.setWindowRounding(Math.round(value))
            }
        }
    }

    SectionHeader { text: qsTr("OPACITY & DIMMING") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Active Window Opacity")
            subtitle: {
                void translator.language
                return qsTr("%1%").arg(Number(Math.round(backend.activeOpacity * 100)).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 0.5
                to: 1.0
                stepSize: 0.05
                value: backend.activeOpacity
                focusPolicy: Qt.NoFocus
                onMoved: backend.setActiveOpacity(value)
            }
        }

        SettingsRow {
            title: qsTr("Inactive Window Opacity")
            subtitle: {
                void translator.language
                return qsTr("%1%").arg(Number(Math.round(backend.inactiveOpacity * 100)).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 0.5
                to: 1.0
                stepSize: 0.05
                value: backend.inactiveOpacity
                focusPolicy: Qt.NoFocus
                onMoved: backend.setInactiveOpacity(value)
            }
        }

        SettingsRow {
            title: qsTr("Dim Inactive Windows")
            subtitle: qsTr("Subtly darken unfocused windows so the active window stands out.")

            Switch {
                checked: backend.dimInactive
                focusPolicy: Qt.NoFocus
                onToggled: backend.setDimInactive(checked)
            }
        }
    }

    SectionHeader { text: qsTr("BLUR & SHADOWS") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Background Blur")
            subtitle: qsTr("Blur behind translucent windows and glass surfaces.")

            Switch {
                checked: backend.blurEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setBlurEnabled(checked)
            }
        }

        SettingsRow {
            enabled: backend.blurEnabled
            opacity: backend.blurEnabled ? 1.0 : 0.45
            title: qsTr("Blur Radius")
            subtitle: {
                void translator.language
                return qsTr("%1 px").arg(Number(backend.blurSize).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 1
                to: 20
                stepSize: 1
                value: backend.blurSize
                focusPolicy: Qt.NoFocus
                onMoved: backend.setBlurSize(Math.round(value))
            }
        }

        SettingsRow {
            enabled: backend.blurEnabled
            opacity: backend.blurEnabled ? 1.0 : 0.45
            title: qsTr("Blur Passes")
            subtitle: {
                void translator.language
                return qsTr("%1 passes").arg(Number(backend.blurPasses).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 1
                to: 6
                stepSize: 1
                snapMode: Slider.SnapAlways
                value: backend.blurPasses
                focusPolicy: Qt.NoFocus
                onMoved: backend.setBlurPasses(Math.round(value))
            }
        }

        SettingsRow {
            title: qsTr("Drop Shadows")
            subtitle: qsTr("Render soft elevation shadows behind floating and tiled windows.")

            Switch {
                checked: backend.shadowEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setShadowEnabled(checked)
            }
        }

        SettingsRow {
            enabled: backend.shadowEnabled
            opacity: backend.shadowEnabled ? 1.0 : 0.45
            title: qsTr("Shadow Range")
            subtitle: {
                void translator.language
                return qsTr("%1 px").arg(Number(backend.shadowRange).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 210
                from: 0
                to: 40
                stepSize: 2
                value: backend.shadowRange
                focusPolicy: Qt.NoFocus
                onMoved: backend.setShadowRange(Math.round(value))
            }
        }
    }
}
