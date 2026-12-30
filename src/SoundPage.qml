import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    SectionHeader {
        Layout.topMargin: 0
        text: qsTr("OUTPUT")
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Output Volume")
            subtitle: {
                void translator.language
                return backend.outputMuted
                       ? qsTr("Muted")
                       : qsTr("%1%").arg(Number(Math.round(outputVolumeSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: outputVolumeSlider
                objectName: "outputVolumeSlider"
                implicitWidth: 210
                from: 0
                to: 100
                stepSize: 1
                boundValue: backend.outputVolume
                enabled: backend.audioAvailable
                onCommitted: function(v) { backend.setOutputVolume(Math.round(v)) }
            }

            AccentButton {
                text: backend.outputMuted ? qsTr("Unmute") : qsTr("Mute")
                highlighted: backend.outputMuted
                enabled: backend.audioAvailable
                onClicked: backend.setOutputMuted(!backend.outputMuted)
            }
        }

        SettingsRow {
            title: qsTr("Quick Switch Output")
            subtitle: qsTr("Cycle to the next available speaker or headphone output.")

            AccentButton {
                text: qsTr("Next Output")
                enabled: backend.audioAvailable
                onClicked: backend.switchAudioOutput()
            }
        }
    }

    SectionHeader {
        text: qsTr("OUTPUT DEVICES")
        visible: backend.audioOutputs.length > 0
    }

    SettingsCard {
        visible: backend.audioOutputs.length > 0

        Repeater {
            model: backend.audioOutputs
            delegate: SettingsRow {
                required property int index
                required property var modelData
                readonly property bool selected: modelData.isDefault === true

                topDivider: index > 0
                clickable: true
                title: modelData.description
                subtitle: selected ? qsTr("Active output") : ""
                onClicked: backend.setDefaultOutput(modelData.name)

                Rectangle {
                    Layout.preferredWidth: 18
                    Layout.preferredHeight: 18
                    radius: 9
                    color: selected ? theme.accent : "transparent"
                    border.width: 2
                    border.color: selected ? theme.accent : theme.colors.muted

                    Rectangle {
                        visible: selected
                        anchors.centerIn: parent
                        width: 6
                        height: 6
                        radius: 3
                        color: theme.accentForeground
                    }
                }
            }
        }
    }

    SectionHeader { text: qsTr("INPUT") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Microphone Volume")
            subtitle: {
                void translator.language
                return backend.inputMuted
                       ? qsTr("Muted")
                       : qsTr("%1%").arg(Number(Math.round(inputVolumeSlider.value)).toLocaleString(Qt.locale(), "f", 0))
            }

            DebouncedSlider {
                id: inputVolumeSlider
                implicitWidth: 210
                from: 0
                to: 100
                stepSize: 1
                boundValue: backend.inputVolume
                enabled: backend.audioAvailable
                onCommitted: function(v) { backend.setInputVolume(Math.round(v)) }
            }

            AccentButton {
                text: backend.inputMuted ? qsTr("Unmute") : qsTr("Mute")
                highlighted: backend.inputMuted
                enabled: backend.audioAvailable
                onClicked: backend.setInputMuted(!backend.inputMuted)
            }
        }
    }

    SectionHeader {
        text: qsTr("INPUT DEVICES")
        visible: backend.audioInputs.length > 0
    }

    SettingsCard {
        visible: backend.audioInputs.length > 0

        Repeater {
            model: backend.audioInputs
            delegate: SettingsRow {
                required property int index
                required property var modelData
                readonly property bool selected: modelData.isDefault === true

                topDivider: index > 0
                clickable: true
                title: modelData.description
                subtitle: selected ? qsTr("Active microphone") : ""
                onClicked: backend.setDefaultInput(modelData.name)

                Rectangle {
                    Layout.preferredWidth: 18
                    Layout.preferredHeight: 18
                    radius: 9
                    color: selected ? theme.accent : "transparent"
                    border.width: 2
                    border.color: selected ? theme.accent : theme.colors.muted

                    Rectangle {
                        visible: selected
                        anchors.centerIn: parent
                        width: 6
                        height: 6
                        radius: 3
                        color: theme.accentForeground
                    }
                }
            }
        }
    }
}
