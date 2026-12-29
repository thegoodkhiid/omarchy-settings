import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    RowLayout {
        Layout.fillWidth: true

        SectionHeader {
            Layout.topMargin: 0
            Layout.bottomMargin: 0
            text: qsTr("MOUSE & POINTER")
        }

        AccentButton {
            objectName: "resetPointerButton"
            text: qsTr("Reset Defaults")
            onClicked: backend.resetPointerSettings()
        }
    }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Pointer Speed & Sensitivity")
            subtitle: {
                void translator.language
                const v = backend.pointerSensitivity
                const formatted = v.toLocaleString(Qt.locale(), "f", 2)
                return v > 0.001
                       ? qsTr("+%1 (faster)").arg(formatted)
                       : (v < -0.001
                          ? qsTr("%1 (slower)").arg(formatted)
                          : qsTr("%1 (default)").arg(formatted))
            }

            Slider {
                objectName: "pointerSensitivitySlider"
                implicitWidth: 210
                from: -1.0
                to: 1.0
                stepSize: 0.05
                value: backend.pointerSensitivity
                focusPolicy: Qt.NoFocus
                onMoved: backend.setPointerSensitivity(value)
            }
        }

        SettingsRow {
            title: qsTr("Pointer Acceleration")
            subtitle: qsTr("Adaptive scales speed with movement; Flat disables acceleration for 1:1 input.")

            SegmentedBar {
                objectName: "accelProfileBar"
                currentValue: backend.accelProfile
                options: [
                    { value: "adaptive", label: qsTr("Adaptive") },
                    { value: "flat", label: qsTr("Flat") }
                ]
                onSelected: function(v) { backend.setAccelProfile(v) }
            }
        }

        SettingsRow {
            title: qsTr("Mouse Scroll Speed")
            subtitle: {
                void translator.language
                return qsTr("%1× scroll multiplier").arg(backend.mouseScrollFactor.toLocaleString(Qt.locale(), "f", 1))
            }

            Slider {
                objectName: "mouseScrollSlider"
                implicitWidth: 210
                from: 0.2
                to: 3.0
                stepSize: 0.1
                value: backend.mouseScrollFactor
                focusPolicy: Qt.NoFocus
                onMoved: backend.setMouseScrollFactor(value)
            }
        }

        SettingsRow {
            title: qsTr("Mouse Scroll Direction")
            subtitle: qsTr("Choose classic wheel scrolling or inverted (natural) scrolling.")

            SegmentedBar {
                objectName: "mouseScrollDirectionBar"
                currentValue: backend.mouseNaturalScroll ? "inverted" : "classic"
                options: [
                    { value: "classic", label: qsTr("Classic") },
                    { value: "inverted", label: qsTr("Inverted") }
                ]
                onSelected: function(v) { backend.setMouseNaturalScroll(v === "inverted") }
            }
        }

        SettingsRow {
            title: qsTr("Left-Handed Mouse")
            subtitle: qsTr("Swap the primary left and right mouse buttons.")

            Switch {
                checked: backend.mouseLeftHanded
                focusPolicy: Qt.NoFocus
                onToggled: backend.setMouseLeftHanded(checked)
            }
        }
    }

    SectionHeader { text: qsTr("TOUCHPAD & TOUCH") }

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
            enabled: backend.touchpadEnabled
            opacity: backend.touchpadEnabled ? 1.0 : 0.45
            title: qsTr("Touchpad Scroll Speed")
            subtitle: {
                void translator.language
                return qsTr("%1× scroll multiplier").arg(backend.touchpadScrollFactor.toLocaleString(Qt.locale(), "f", 1))
            }

            Slider {
                objectName: "touchpadScrollSlider"
                implicitWidth: 210
                from: 0.1
                to: 2.0
                stepSize: 0.1
                value: backend.touchpadScrollFactor
                focusPolicy: Qt.NoFocus
                onMoved: backend.setTouchpadScrollFactor(value)
            }
        }

        SettingsRow {
            enabled: backend.touchpadEnabled
            opacity: backend.touchpadEnabled ? 1.0 : 0.45
            title: qsTr("Touchpad Scroll Direction")
            subtitle: qsTr("Choose classic scrolling or inverted (natural) finger-direction scrolling.")

            SegmentedBar {
                objectName: "touchpadScrollDirectionBar"
                currentValue: backend.touchpadNaturalScroll ? "inverted" : "classic"
                options: [
                    { value: "classic", label: qsTr("Classic") },
                    { value: "inverted", label: qsTr("Inverted") }
                ]
                onSelected: function(v) { backend.setTouchpadNaturalScroll(v === "inverted") }
            }
        }

        SettingsRow {
            enabled: backend.touchpadEnabled
            opacity: backend.touchpadEnabled ? 1.0 : 0.45
            title: qsTr("Tap to Click")
            subtitle: qsTr("Tap the touchpad lightly instead of pressing down to click.")

            Switch {
                checked: backend.touchpadTapToClick
                focusPolicy: Qt.NoFocus
                onToggled: backend.setTouchpadTapToClick(checked)
            }
        }

        SettingsRow {
            enabled: backend.touchpadEnabled
            opacity: backend.touchpadEnabled ? 1.0 : 0.45
            title: qsTr("Disable While Typing")
            subtitle: qsTr("Ignore accidental palm touches on the touchpad while typing.")

            Switch {
                checked: backend.touchpadDisableWhileTyping
                focusPolicy: Qt.NoFocus
                onToggled: backend.setTouchpadDisableWhileTyping(checked)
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
