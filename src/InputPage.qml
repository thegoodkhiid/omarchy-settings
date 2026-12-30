import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    signal requestAddBinding()

    property string activeTab: "pointer"
    property string bindingQuery: ""
    readonly property bool hasFocusInput: bindingSearchField.inputActiveFocus

    function clearFocus() {
        bindingSearchField.clearInputFocus()
    }

    readonly property var commonLayouts: [
        "us", "gb", "dk", "de", "fr", "es", "it", "pt", "se", "no", "fi", "nl", "pl",
        "ca", "ch", "be", "cz", "br", "latam", "ara", "ru", "ua", "tr", "gr", "il", "jp", "kr",
        "us,dk", "us,de", "us,fr", "us,ara", "us,ru"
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
                    const v = pointerSensitivitySlider.value
                    const formatted = v.toLocaleString(Qt.locale(), "f", 2)
                    return v > 0.001
                           ? qsTr("+%1 (faster)").arg(formatted)
                           : (v < -0.001
                              ? qsTr("%1 (slower)").arg(formatted)
                              : qsTr("%1 (default)").arg(formatted))
                }

                DebouncedSlider {
                    id: pointerSensitivitySlider
                    objectName: "pointerSensitivitySlider"
                    implicitWidth: 210
                    from: -1.0
                    to: 1.0
                    stepSize: 0.05
                    boundValue: backend.pointerSensitivity
                    onCommitted: function(v) { backend.setPointerSensitivity(v) }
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
                    return qsTr("%1× scroll multiplier").arg(mouseScrollSlider.value.toLocaleString(Qt.locale(), "f", 1))
                }

                DebouncedSlider {
                    id: mouseScrollSlider
                    objectName: "mouseScrollSlider"
                    implicitWidth: 210
                    from: 0.2
                    to: 3.0
                    stepSize: 0.1
                    boundValue: backend.mouseScrollFactor
                    onCommitted: function(v) { backend.setMouseScrollFactor(v) }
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
                    focusPolicy: Qt.TabFocus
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
                    focusPolicy: Qt.TabFocus
                    onToggled: backend.setTouchpadEnabled(checked)
                }
            }

            SettingsRow {
                enabled: backend.touchpadEnabled
                opacity: backend.touchpadEnabled ? 1.0 : 0.45
                title: qsTr("Touchpad Scroll Speed")
                subtitle: {
                    void translator.language
                    return qsTr("%1× scroll multiplier").arg(touchpadScrollSlider.value.toLocaleString(Qt.locale(), "f", 1))
                }

                DebouncedSlider {
                    id: touchpadScrollSlider
                    objectName: "touchpadScrollSlider"
                    implicitWidth: 210
                    from: 0.1
                    to: 2.0
                    stepSize: 0.1
                    boundValue: backend.touchpadScrollFactor
                    onCommitted: function(v) { backend.setTouchpadScrollFactor(v) }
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
                    focusPolicy: Qt.TabFocus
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
                    focusPolicy: Qt.TabFocus
                    onToggled: backend.setTouchpadDisableWhileTyping(checked)
                }
            }

            SettingsRow {
                title: qsTr("Touchscreen")
                subtitle: qsTr("Enable or disable touch input on supported displays.")

                Switch {
                    checked: backend.touchscreenEnabled
                    focusPolicy: Qt.TabFocus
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
                    focusPolicy: Qt.TabFocus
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
                    focusPolicy: Qt.TabFocus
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
                    return qsTr("%1 keys per second").arg(Number(Math.round(repeatRateSlider.value)).toLocaleString(Qt.locale(), "f", 0))
                }

                DebouncedSlider {
                    id: repeatRateSlider
                    implicitWidth: 210
                    from: 15
                    to: 80
                    stepSize: 5
                    boundValue: backend.repeatRate
                    onCommitted: function(v) { backend.setRepeatRate(Math.round(v)) }
                }
            }

            SettingsRow {
                title: qsTr("Key Repeat Delay")
                subtitle: {
                    void translator.language
                    return qsTr("%1 ms before repeating").arg(Number(Math.round(repeatDelaySlider.value)).toLocaleString(Qt.locale(), "f", 0))
                }

                DebouncedSlider {
                    id: repeatDelaySlider
                    implicitWidth: 210
                    from: 150
                    to: 600
                    stepSize: 25
                    boundValue: backend.repeatDelay
                    onCommitted: function(v) { backend.setRepeatDelay(Math.round(v)) }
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

            SettingsSearchField {
                id: bindingSearchField
                placeholderText: qsTr("Search keybindings…")
                onTextChanged: page.bindingQuery = text
            }

            AccentButton {
                objectName: "addBindingButton"
                highlighted: true
                text: qsTr("Add Binding…")
                onClicked: page.requestAddBinding()
            }
        }

        SectionHeader {
            visible: backend.customKeybindings.length > 0 && page.bindingQuery.trim() === ""
            text: qsTr("CUSTOM KEYBINDINGS")
        }

        SettingsCard {
            visible: backend.customKeybindings.length > 0 && page.bindingQuery.trim() === ""

            Repeater {
                model: backend.customKeybindings
                delegate: SettingsRow {
                    required property int index
                    required property var modelData

                    topDivider: index > 0
                    title: modelData.description
                    subtitle: modelData.command

                    Rectangle {
                        implicitWidth: customKeyCapLbl.implicitWidth + 16
                        implicitHeight: 26
                        radius: Math.min(5, theme.radius)
                        color: theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.08)
                        border.width: 1
                        border.color: theme.light ? Qt.rgba(0, 0, 0, 0.12) : Qt.rgba(1, 1, 1, 0.12)

                        Label {
                            id: customKeyCapLbl
                            anchors.centerIn: parent
                            text: modelData.keys
                            font.pixelSize: 11
                            font.family: "monospace"
                            font.weight: Font.DemiBold
                            color: theme.accent
                        }
                    }

                    AccentButton {
                        danger: true
                        text: qsTr("Remove")
                        onClicked: backend.removeCustomKeybinding(modelData.lineIndex)
                    }
                }
            }
        }

        SectionHeader {
            visible: backend.customKeybindings.length > 0 && page.bindingQuery.trim() === ""
            text: qsTr("ALL KEYBINDINGS")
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
