import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    signal requestAddBinding()

    property string activeTab: "pointer"
    property string bindingQuery: ""
    readonly property bool hasFocusInput: bindingSearchField.activeFocus

    function clearFocus() {
        bindingSearchField.focus = false
    }

    readonly property var commonLayouts: [
        "us", "gb", "dk", "de", "fr", "es", "it", "pt", "se", "no", "fi", "nl", "pl", "ca", "us,dk", "us,de", "us,fr"
    ]
    readonly property var commonVariants: ["", "intl", "colemak", "dvorak", "nodeadkeys"]

    function ensureLayout(current) {
        if (current !== "" && commonLayouts.indexOf(current) < 0)
            return [current].concat(commonLayouts)
        return commonLayouts
    }

    readonly property var filteredBindings: {
        const q = page.bindingQuery.trim().toLowerCase()
        let out = []
        for (let i = 0; i < backend.keybindings.length; ++i) {
            const b = backend.keybindings[i]
            if (q === ""
                || b.keys.toLowerCase().indexOf(q) >= 0
                || b.description.toLowerCase().indexOf(q) >= 0) {
                out.push(b)
            }
        }
        return out
    }

    Layout.fillWidth: true
    spacing: 12

    // Sub-tab switcher
    RowLayout {
        Layout.fillWidth: true
        spacing: 12

        SegmentedBar {
            objectName: "inputSubTabBar"
            currentValue: page.activeTab
            options: [
                { value: "pointer", label: qsTr("Mouse & Touchpad") },
                { value: "keyboard", label: qsTr("Keyboard") },
                { value: "bindings", label: qsTr("Keybindings") }
            ]
            onSelected: function(v) { page.activeTab = v }
        }

        Item { Layout.fillWidth: true }

        Label {
            visible: page.activeTab === "bindings"
            text: {
                void translator.language
                return qsTr("%Ln bindings", "", page.filteredBindings.length)
            }
            font.pixelSize: 12
            color: theme.colors.muted
        }
    }

    // --- Tab 1: Mouse & Touchpad ---
    ColumnLayout {
        visible: page.activeTab === "pointer"
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4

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

    // --- Tab 2: Keyboard Layouts & Repeat ---
    ColumnLayout {
        visible: page.activeTab === "keyboard"
        Layout.fillWidth: true
        spacing: 12

        SectionHeader {
            Layout.topMargin: 4
            text: qsTr("KEYBOARD LAYOUT")
        }

        SettingsCard {
            SettingsRow {
                topDivider: false
                title: qsTr("Keyboard Layout")
                subtitle: qsTr("Active XKB layout (comma-separated for multiple layouts).")

                ComboBox {
                    id: layoutCombo
                    objectName: "kbLayoutCombo"
                    implicitWidth: 190
                    Material.roundedScale: theme.radius
                    model: ensureLayout(backend.kbLayout)
                    currentIndex: Math.max(0, model.indexOf(backend.kbLayout))
                    focusPolicy: Qt.NoFocus
                    onActivated: function(idx) {
                        if (idx >= 0)
                            backend.setKeyboardLayout(layoutCombo.model[idx], backend.kbVariant)
                    }
                }
            }

            SettingsRow {
                title: qsTr("Layout Variant")
                subtitle: qsTr("Optional layout variant such as international or Colemak.")

                ComboBox {
                    id: variantCombo
                    implicitWidth: 190
                    Material.roundedScale: theme.radius
                    model: [qsTr("Default"), "intl", "colemak", "dvorak", "nodeadkeys"]
                    currentIndex: {
                        const idx = commonVariants.indexOf(backend.kbVariant)
                        return idx >= 0 ? idx : 0
                    }
                    focusPolicy: Qt.NoFocus
                    onActivated: function(idx) {
                        if (idx >= 0 && idx < commonVariants.length)
                            backend.setKeyboardLayout(backend.kbLayout, commonVariants[idx])
                    }
                }
            }
        }

        SectionHeader { text: qsTr("TYPING SPEED") }

        SettingsCard {
            SettingsRow {
                topDivider: false
                title: qsTr("Key Repeat Rate")
                subtitle: {
                    void translator.language
                    return qsTr("%1 keys per second").arg(Number(backend.repeatRate).toLocaleString(Qt.locale(), "f", 0))
                }

                Slider {
                    implicitWidth: 210
                    from: 15
                    to: 80
                    stepSize: 5
                    value: backend.repeatRate
                    focusPolicy: Qt.NoFocus
                    onMoved: backend.setRepeatRate(Math.round(value))
                }
            }

            SettingsRow {
                title: qsTr("Key Repeat Delay")
                subtitle: {
                    void translator.language
                    return qsTr("%1 ms before repeating").arg(Number(backend.repeatDelay).toLocaleString(Qt.locale(), "f", 0))
                }

                Slider {
                    implicitWidth: 210
                    from: 150
                    to: 600
                    stepSize: 25
                    value: backend.repeatDelay
                    focusPolicy: Qt.NoFocus
                    onMoved: backend.setRepeatDelay(Math.round(value))
                }
            }

            SettingsRow {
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
    }

    // --- Tab 3: Hyprland & Omarchy Keybindings ---
    ColumnLayout {
        visible: page.activeTab === "bindings"
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 34
                radius: Math.min(6, theme.radius)
                color: theme.light ? Qt.rgba(0, 0, 0, 0.05) : Qt.rgba(1, 1, 1, 0.06)
                border.width: 1
                border.color: bindingSearchField.activeFocus
                              ? theme.accent
                              : (theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.09))

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 8
                    spacing: 6

                    TextInput {
                        id: bindingSearchField
                        Layout.fillWidth: true
                        color: theme.foreground
                        selectionColor: theme.accent
                        selectedTextColor: theme.accentForeground
                        font.pixelSize: 13
                        clip: true
                        verticalAlignment: TextInput.AlignVCenter
                        onTextChanged: page.bindingQuery = text

                        Label {
                            anchors.fill: parent
                            verticalAlignment: Text.AlignVCenter
                            text: qsTr("Search keybindings…")
                            font.pixelSize: 13
                            color: theme.colors.muted
                            visible: bindingSearchField.text === ""
                        }
                    }

                    Label {
                        visible: bindingSearchField.text !== ""
                        text: "×"
                        font.pixelSize: 15
                        color: theme.colors.muted

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                bindingSearchField.text = ""
                                bindingSearchField.focus = false
                            }
                        }
                    }
                }
            }

            AccentButton {
                objectName: "addBindingButton"
                highlighted: true
                text: qsTr("Add Binding…")
                onClicked: page.requestAddBinding()
            }
        }

        SettingsCard {
            SettingsRow {
                visible: page.filteredBindings.length === 0
                topDivider: false
                title: qsTr("No matching keybindings")
                subtitle: qsTr("Clear the search filter or add a custom shortcut.")
            }

            Repeater {
                model: page.filteredBindings
                delegate: SettingsRow {
                    required property int index
                    required property var modelData

                    topDivider: index > 0
                    title: modelData.description

                    Rectangle {
                        implicitWidth: keyCapLbl.implicitWidth + 16
                        implicitHeight: 26
                        radius: Math.min(5, theme.radius)
                        color: theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.08)
                        border.width: 1
                        border.color: theme.light ? Qt.rgba(0, 0, 0, 0.12) : Qt.rgba(1, 1, 1, 0.12)

                        Label {
                            id: keyCapLbl
                            anchors.centerIn: parent
                            text: modelData.keys
                            font.pixelSize: 11
                            font.family: "monospace"
                            font.weight: Font.DemiBold
                            color: theme.accent
                        }
                    }
                }
            }
        }
    }
}
