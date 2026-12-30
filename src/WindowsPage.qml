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
                return qsTr("%1 px between tiled windows").arg(Number(Math.round(gapsInSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: gapsInSlider
                implicitWidth: 210
                from: 0
                to: 30
                stepSize: 1
                boundValue: backend.gapsIn
                onCommitted: function(v) { backend.setGapsIn(Math.round(v)) }
            }
        }

        SettingsRow {
            title: qsTr("Outer Gaps")
            subtitle: {
                void translator.language
                return qsTr("%1 px around screen edges").arg(Number(Math.round(gapsOutSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: gapsOutSlider
                implicitWidth: 210
                from: 0
                to: 40
                stepSize: 1
                boundValue: backend.gapsOut
                onCommitted: function(v) { backend.setGapsOut(Math.round(v)) }
            }
        }

        SettingsRow {
            title: qsTr("Border Width")
            subtitle: {
                void translator.language
                return qsTr("%1 px").arg(Number(Math.round(borderSizeSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: borderSizeSlider
                implicitWidth: 210
                from: 0
                to: 8
                stepSize: 1
                boundValue: backend.borderSize
                onCommitted: function(v) { backend.setBorderSize(Math.round(v)) }
            }
        }

        SettingsRow {
            title: qsTr("Corner Radius")
            subtitle: {
                void translator.language
                return qsTr("%1 px rounding").arg(Number(Math.round(roundingSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: roundingSlider
                implicitWidth: 210
                from: 0
                to: 24
                stepSize: 1
                boundValue: backend.windowRounding
                onCommitted: function(v) { backend.setWindowRounding(Math.round(v)) }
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
                return qsTr("%1%").arg(Number(Math.round(activeOpacitySlider.value * 100)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: activeOpacitySlider
                implicitWidth: 210
                from: 0.5
                to: 1.0
                stepSize: 0.05
                boundValue: backend.activeOpacity
                onCommitted: function(v) { backend.setActiveOpacity(v) }
            }
        }

        SettingsRow {
            title: qsTr("Inactive Window Opacity")
            subtitle: {
                void translator.language
                return qsTr("%1%").arg(Number(Math.round(inactiveOpacitySlider.value * 100)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: inactiveOpacitySlider
                implicitWidth: 210
                from: 0.5
                to: 1.0
                stepSize: 0.05
                boundValue: backend.inactiveOpacity
                onCommitted: function(v) { backend.setInactiveOpacity(v) }
            }
        }

        SettingsRow {
            title: qsTr("Dim Inactive Windows")
            subtitle: qsTr("Subtly darken unfocused windows so the active window stands out.")

            Switch {
                checked: backend.dimInactive
                focusPolicy: Qt.TabFocus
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
                focusPolicy: Qt.TabFocus
                onToggled: backend.setBlurEnabled(checked)
            }
        }

        SettingsRow {
            enabled: backend.blurEnabled
            opacity: backend.blurEnabled ? 1.0 : 0.45
            title: qsTr("Blur Radius")
            subtitle: {
                void translator.language
                return qsTr("%1 px").arg(Number(Math.round(blurSizeSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: blurSizeSlider
                implicitWidth: 210
                from: 1
                to: 20
                stepSize: 1
                boundValue: backend.blurSize
                onCommitted: function(v) { backend.setBlurSize(Math.round(v)) }
            }
        }

        SettingsRow {
            enabled: backend.blurEnabled
            opacity: backend.blurEnabled ? 1.0 : 0.45
            title: qsTr("Blur Passes")
            subtitle: {
                void translator.language
                return qsTr("%1 passes").arg(Number(Math.round(blurPassesSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: blurPassesSlider
                implicitWidth: 210
                from: 1
                to: 6
                stepSize: 1
                snapMode: Slider.SnapAlways
                boundValue: backend.blurPasses
                onCommitted: function(v) { backend.setBlurPasses(Math.round(v)) }
            }
        }

        SettingsRow {
            title: qsTr("Drop Shadows")
            subtitle: qsTr("Render soft elevation shadows behind floating and tiled windows.")

            Switch {
                checked: backend.shadowEnabled
                focusPolicy: Qt.TabFocus
                onToggled: backend.setShadowEnabled(checked)
            }
        }

        SettingsRow {
            enabled: backend.shadowEnabled
            opacity: backend.shadowEnabled ? 1.0 : 0.45
            title: qsTr("Shadow Range")
            subtitle: {
                void translator.language
                return qsTr("%1 px").arg(Number(Math.round(shadowRangeSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: shadowRangeSlider
                implicitWidth: 210
                from: 0
                to: 40
                stepSize: 2
                boundValue: backend.shadowRange
                onCommitted: function(v) { backend.setShadowRange(Math.round(v)) }
            }
        }
    }
}
