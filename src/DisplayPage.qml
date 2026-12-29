import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("BRIGHTNESS & COLOR")
    }

    SettingsCard {
        SettingsRow {
            visible: backend.brightnessAvailable
            topDivider: false
            title: qsTr("Screen Brightness")
            subtitle: {
                void translator.language
                return qsTr("%1%").arg(Number(backend.brightness).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                objectName: "brightnessSlider"
                implicitWidth: 220
                from: 5
                to: 100
                stepSize: 1
                value: backend.brightness
                focusPolicy: Qt.NoFocus
                onMoved: backend.setBrightness(Math.round(value))
            }
        }

        SettingsRow {
            topDivider: backend.brightnessAvailable
            title: qsTr("Night Light")
            subtitle: qsTr("Shift display colors warmer to reduce eye strain at night.")

            Switch {
                objectName: "nightLightSwitch"
                checked: backend.nightLightEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setNightLightEnabled(checked)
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
                    .arg(Number(backend.textSize).toLocaleString(Qt.locale(), "f", 0))
            }

            Slider {
                implicitWidth: 180
                from: 9
                to: 20
                stepSize: 1
                snapMode: Slider.SnapAlways
                value: backend.textSize
                focusPolicy: Qt.NoFocus
                onMoved: backend.setTextSize(Math.round(value))
            }

            AccentButton {
                text: qsTr("Reset")
                enabled: backend.textSize !== 12
                onClicked: backend.resetTextSize()
            }
        }
    }

    SectionHeader {
        text: qsTr("DISPLAYS")
        visible: backend.monitors.length > 0
    }

    Repeater {
        model: backend.monitors
        delegate: SettingsCard {
            required property var modelData
            readonly property string scaleKey: Number(modelData.scale).toFixed(2)

            SettingsRow {
                topDivider: false
                title: modelData.description !== ""
                       ? "%1 (%2)".arg(modelData.name).arg(modelData.description)
                       : modelData.name
                subtitle: {
                    void translator.language
                    return qsTr("%1 × %2 @ %3 Hz")
                        .arg(Number(modelData.width).toLocaleString(Qt.locale(), "f", 0))
                        .arg(Number(modelData.height).toLocaleString(Qt.locale(), "f", 0))
                        .arg(Number(modelData.refreshRate).toLocaleString(Qt.locale(), "f", 0))
                }
            }

            SettingsRow {
                title: qsTr("Scale")
                subtitle: qsTr("Adjust logical UI scaling on this monitor.")

                SegmentedBar {
                    currentValue: scaleKey
                    options: [
                        { value: "1.00", label: "1.0×" },
                        { value: "1.25", label: "1.25×" },
                        { value: "1.50", label: "1.5×" },
                        { value: "2.00", label: "2.0×" }
                    ]
                    onSelected: function(v) { backend.setMonitorScale(modelData.name, Number(v)) }
                }
            }

            SettingsRow {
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
}
