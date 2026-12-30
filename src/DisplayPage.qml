import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    // Multiple Displays & Mirroring (Windows 11 / macOS Display arrangement)
    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("MULTIPLE DISPLAYS")
        visible: backend.monitors.length >= 2
    }

    SettingsCard {
        visible: backend.monitors.length >= 2

        // Visual arrangement preview showing Display 1 (Primary) & Display 2 (Secondary)
        Item {
            Layout.fillWidth: true
            implicitHeight: 112

            RowLayout {
                anchors.centerIn: parent
                spacing: backend.displayMode === "duplicate" ? 0 : 14

                // Display 1 (Primary)
                Rectangle {
                    visible: backend.displayMode !== "duplicate"
                    Layout.preferredWidth: 116
                    Layout.preferredHeight: 72
                    radius: Math.min(6, theme.radius)
                    color: backend.displayMode === "secondary"
                           ? (theme.light ? Qt.rgba(0, 0, 0, 0.04) : Qt.rgba(1, 1, 1, 0.03))
                           : Qt.alpha(theme.accent, 0.22)
                    border.width: backend.displayMode === "secondary" ? 1 : 2
                    border.color: backend.displayMode === "secondary"
                                  ? (theme.light ? Qt.rgba(0, 0, 0, 0.16) : Qt.rgba(1, 1, 1, 0.16))
                                  : theme.accent

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 2

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "1"
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            color: backend.displayMode === "secondary" ? theme.colors.muted : theme.accent
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: backend.displayMode === "secondary" ? qsTr("Off") : qsTr("Primary")
                            font.pixelSize: 11
                            color: theme.colors.muted
                        }
                    }
                }

                // Display 2 (Secondary)
                Rectangle {
                    visible: backend.displayMode !== "duplicate"
                    Layout.preferredWidth: 132
                    Layout.preferredHeight: 80
                    radius: Math.min(6, theme.radius)
                    color: backend.displayMode === "primary"
                           ? (theme.light ? Qt.rgba(0, 0, 0, 0.04) : Qt.rgba(1, 1, 1, 0.03))
                           : Qt.alpha(theme.colors.blue || theme.accent, 0.20)
                    border.width: backend.displayMode === "primary" ? 1 : 2
                    border.color: backend.displayMode === "primary"
                                  ? (theme.light ? Qt.rgba(0, 0, 0, 0.16) : Qt.rgba(1, 1, 1, 0.16))
                                  : (theme.colors.blue || theme.accent)

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 2

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "2"
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            color: backend.displayMode === "primary"
                                   ? theme.colors.muted
                                   : (theme.colors.blue || theme.accent)
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: backend.displayMode === "primary" ? qsTr("Off") : qsTr("Secondary")
                            font.pixelSize: 11
                            color: theme.colors.muted
                        }
                    }
                }

                // Duplicated / Mirrored combined preview
                Rectangle {
                    visible: backend.displayMode === "duplicate"
                    Layout.preferredWidth: 152
                    Layout.preferredHeight: 78
                    radius: Math.min(6, theme.radius)
                    color: Qt.alpha(theme.accent, 0.22)
                    border.width: 2
                    border.color: theme.accent

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 2

                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "1 | 2"
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            color: theme.accent
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Mirrored")
                            font.pixelSize: 11
                            color: theme.colors.muted
                        }
                    }
                }
            }
        }

        SettingsRow {
            title: qsTr("Display Mode")
            subtitle: qsTr("Choose whether displays are single, duplicated, extended, or second display only.")

            SegmentedBar {
                objectName: "displayModeBar"
                currentValue: backend.displayMode
                options: [
                    { value: "primary", label: qsTr("Single") },
                    { value: "duplicate", label: qsTr("Duplicate") },
                    { value: "extend", label: qsTr("Extend") },
                    { value: "secondary", label: qsTr("Second Only") }
                ]
                onSelected: function(v) { backend.setDisplayMode(v) }
            }
        }
    }

    SectionHeader {
        Layout.topMargin: backend.monitors.length >= 2 ? 10 : 0
        text: qsTr("DISPLAYS")
        visible: backend.monitors.length > 0
    }

    Repeater {
        model: backend.monitors
        delegate: SettingsCard {
            required property var modelData
            readonly property string scaleKey: Number(modelData.scale).toFixed(2)
            readonly property bool isPrimary: modelData.isPrimary === true
            readonly property bool isDisabled: modelData.disabled === true
            readonly property bool isMirrored: modelData.mirrored === true

            // Display identity header row with number, Primary/Secondary badge, and status
            Item {
                Layout.fillWidth: true
                implicitHeight: Math.max(60, monHeader.implicitHeight + 24)

                RowLayout {
                    id: monHeader
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 12

                    Rectangle {
                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        radius: Math.min(6, theme.radius)
                        color: isDisabled
                               ? (theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.08))
                               : (isPrimary ? theme.accent : Qt.alpha(theme.colors.blue || theme.accent, 0.22))

                        Label {
                            anchors.centerIn: parent
                            text: String(modelData.displayNumber)
                            font.pixelSize: 14
                            font.weight: Font.Bold
                            color: isDisabled
                                   ? theme.colors.muted
                                   : (isPrimary ? theme.accentForeground : (theme.colors.blue || theme.accent))
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            Layout.fillWidth: true
                            text: modelData.description !== ""
                                  ? "%1 (%2)".arg(modelData.name).arg(modelData.description)
                                  : modelData.name
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            color: isDisabled ? theme.colors.muted : theme.foreground
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.Wrap
                        }

                        Label {
                            Layout.fillWidth: true
                            text: {
                                void translator.language
                                if (isDisabled)
                                    return qsTr("Display turned off")
                                return qsTr("%1 × %2 @ %3 Hz")
                                    .arg(Number(modelData.width).toLocaleString(Qt.locale(), "f", 0))
                                    .arg(Number(modelData.height).toLocaleString(Qt.locale(), "f", 0))
                                    .arg(Number(modelData.refreshRate).toLocaleString(Qt.locale(), "f", 0))
                            }
                            font.pixelSize: 12
                            color: theme.colors.muted
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.Wrap
                        }
                    }

                    StatusBadge {
                        text: isPrimary ? qsTr("Primary") : qsTr("Secondary")
                        tone: isPrimary ? "accent" : "muted"
                    }

                    StatusBadge {
                        visible: isMirrored || isDisabled
                        text: isMirrored ? qsTr("Mirrored") : qsTr("Off")
                        tone: isMirrored ? "cyan" : "muted"
                    }
                }
            }

            SettingsRow {
                visible: modelData.availableModes && modelData.availableModes.length > 0
                enabled: !isDisabled
                opacity: isDisabled ? 0.45 : 1.0
                title: qsTr("Resolution & Refresh Rate")
                subtitle: qsTr("Choose a supported display mode and refresh rate.")

                ComboBox {
                    id: modeCombo
                    implicitWidth: 220
                    Material.roundedScale: theme.radius
                    model: {
                        let labels = []
                        const modes = modelData.availableModes || []
                        for (let i = 0; i < modes.length; ++i)
                            labels.push(modes[i].label)
                        return labels
                    }
                    currentIndex: {
                        const modes = modelData.availableModes || []
                        for (let i = 0; i < modes.length; ++i) {
                            if (modes[i].mode === modelData.currentMode)
                                return i
                        }
                        return 0
                    }
                    focusPolicy: Qt.TabFocus
                    onActivated: function(idx) {
                        const modes = modelData.availableModes || []
                        if (idx >= 0 && idx < modes.length)
                            backend.setMonitorMode(modelData.name, modes[idx].mode)
                    }
                }
            }

            SettingsRow {
                enabled: !isDisabled
                opacity: isDisabled ? 0.45 : 1.0
                title: qsTr("Scale")
                subtitle: qsTr("Adjust logical UI scaling on this monitor.")

                ComboBox {
                    id: scaleCombo
                    readonly property var scaleValues: {
                        let base = [1.0, 1.25, 1.33, 1.5, 1.6, 1.75, 2.0, 2.5]
                        const cur = Number(Number(modelData.scale).toFixed(2))
                        if (cur > 0 && base.indexOf(cur) < 0)
                            base.push(cur)
                        base.sort(function(a, b) { return a - b })
                        return base
                    }
                    implicitWidth: 140
                    Material.roundedScale: theme.radius
                    model: {
                        let labels = []
                        for (let i = 0; i < scaleValues.length; ++i)
                            labels.push(scaleValues[i] + "×")
                        return labels
                    }
                    currentIndex: {
                        const cur = Number(Number(modelData.scale).toFixed(2))
                        for (let i = 0; i < scaleValues.length; ++i) {
                            if (Math.abs(scaleValues[i] - cur) < 0.015)
                                return i
                        }
                        return 0
                    }
                    focusPolicy: Qt.TabFocus
                    onActivated: function(idx) {
                        if (idx >= 0 && idx < scaleValues.length)
                            backend.setMonitorScale(modelData.name, scaleValues[idx])
                    }
                }
            }

            SettingsRow {
                enabled: !isDisabled
                opacity: isDisabled ? 0.45 : 1.0
                title: qsTr("Rotation")
                subtitle: qsTr("Rotate the display orientation.")

                SegmentedBar {
                    currentValue: String(modelData.rotation)
                    options: [
                        { value: "0", label: "0°" },
                        { value: "90", label: "90°" },
                        { value: "180", label: "180°" },
                        { value: "270", label: "270°" }
                    ]
                    onSelected: function(v) { backend.setMonitorRotation(modelData.name, Number(v)) }
                }
            }
        }
    }

    SectionHeader { text: qsTr("BRIGHTNESS & COLOR") }

    SettingsCard {
        SettingsRow {
            visible: backend.brightnessAvailable
            topDivider: false
            title: qsTr("Screen Brightness")
            subtitle: {
                void translator.language
                return qsTr("%1%").arg(Number(Math.round(brightnessSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: brightnessSlider
                objectName: "brightnessSlider"
                implicitWidth: 220
                from: 5
                to: 100
                stepSize: 1
                boundValue: backend.brightness
                onCommitted: function(v) { backend.setBrightness(Math.round(v)) }
            }
        }

        SettingsRow {
            topDivider: backend.brightnessAvailable
            title: qsTr("Night Light")
            subtitle: qsTr("Shift display colors warmer to reduce eye strain at night.")

            Switch {
                objectName: "nightLightSwitch"
                checked: backend.nightLightEnabled
                focusPolicy: Qt.TabFocus
                onToggled: backend.setNightLightEnabled(checked)
            }
        }

        SettingsRow {
            title: qsTr("Night Light Intensity")
            subtitle: {
                void translator.language
                const kelvin = Math.round(5500 - nightLightSlider.value)
                const pct = Math.round((nightLightSlider.value / 3500.0) * 100)
                return backend.nightLightEnabled
                       ? qsTr("%1% • %2 K (active)")
                           .arg(Number(pct).toLocaleString(Qt.locale(), "f", 0))
                           .arg(Number(kelvin).toLocaleString(Qt.locale(), "f", 0))
                       : qsTr("%1% • %2 K (applies when enabled)")
                           .arg(Number(pct).toLocaleString(Qt.locale(), "f", 0))
                           .arg(Number(kelvin).toLocaleString(Qt.locale(), "f", 0))
            }

            Label {
                text: qsTr("Mild")
                font.pixelSize: 11
                color: theme.colors.muted
            }

            DebouncedSlider {
                id: nightLightSlider
                objectName: "nightLightIntensitySlider"
                implicitWidth: 180
                from: 0
                to: 3500
                stepSize: 100
                boundValue: 5500 - backend.nightLightTemperature
                onCommitted: function(v) { backend.setNightLightTemperature(Math.round(5500 - v)) }
            }

            Label {
                text: qsTr("Warm")
                font.pixelSize: 11
                color: theme.colors.muted
            }
        }

        SettingsRow {
            title: qsTr("Variable Refresh Rate (VRR)")
            subtitle: qsTr("Reduce screen tearing on adaptive-sync / FreeSync / G-Sync displays.")

            SegmentedBar {
                currentValue: String(backend.vrrMode)
                options: [
                    { value: "0", label: qsTr("Off") },
                    { value: "2", label: qsTr("Fullscreen") },
                    { value: "1", label: qsTr("Always") }
                ]
                onSelected: function(v) { backend.setVrrMode(Number(v)) }
            }
        }
    }

    SectionHeader { text: qsTr("TEXT SCALING") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Desktop Text Size")
            subtitle: {
                void translator.language
                return qsTr("%1 px across shell, GTK apps, and terminals")
                    .arg(Number(Math.round(textSizeSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: textSizeSlider
                implicitWidth: 180
                from: 9
                to: 20
                stepSize: 1
                snapMode: Slider.SnapAlways
                boundValue: backend.textSize
                debounceMs: 120
                onCommitted: function(v) { backend.setTextSize(Math.round(v)) }
            }

            AccentButton {
                text: qsTr("Reset")
                enabled: backend.textSize !== 12
                onClicked: backend.resetTextSize()
            }
        }
    }
}
