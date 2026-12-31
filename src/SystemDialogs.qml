import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root
    property bool rightToLeft: false

    property string pendingConfirmKind: ""
    property string pendingConfirmTitle: ""
    property string pendingConfirmPrompt: ""
    property string pendingConfirmArg1: ""
    property string pendingConfirmArg2: ""
    property string pendingConfirmArg3: ""

    readonly property bool anyOpened: addBindingDialog.visible
                                      || installThemeDialog.visible
                                      || installPluginDialog.visible
                                      || confirmActionDialog.visible
                                      || displayRevertDialog.visible

    function openAddBinding() { addBindingDialog.open() }
    function openInstallTheme() { installThemeDialog.open() }
    function openInstallPlugin() { installPluginDialog.open() }

    function openConfirm(kind, title, prompt, arg1, arg2, arg3) {
        pendingConfirmKind = kind
        pendingConfirmTitle = title
        pendingConfirmPrompt = prompt
        pendingConfirmArg1 = arg1 || ""
        pendingConfirmArg2 = arg2 || ""
        pendingConfirmArg3 = arg3 || ""
        deleteHomeCheck.checked = true
        confirmActionDialog.open()
    }

    Connections {
        target: backend
        function onDisplayRevertChanged() {
            if (backend.displayRevertSeconds > 0 && !displayRevertDialog.opened)
                displayRevertDialog.open()
            else if (backend.displayRevertSeconds <= 0 && displayRevertDialog.opened)
                displayRevertDialog.close()
        }
    }

    // Add Custom Keybinding Dialog (with interactive shortcut recorder)
    Dialog {
        id: addBindingDialog
        objectName: "addBindingDialog"
        property bool recording: false
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Add Keybinding")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            recording = false
            bindKeysField.text = ""
            bindDescField.text = ""
            bindCmdField.text = ""
            bindKeysField.forceActiveFocus()
        }
        onClosed: recording = false
        onAccepted: {
            backend.addCustomKeybinding(bindKeysField.text, bindDescField.text, bindCmdField.text)
        }

        function formatRecordedKey(event) {
            if (event.key === Qt.Key_Control || event.key === Qt.Key_Shift
                || event.key === Qt.Key_Alt || event.key === Qt.Key_Meta
                || event.key === Qt.Key_Super_L || event.key === Qt.Key_Super_R) {
                return ""
            }
            let parts = []
            if (event.modifiers & Qt.MetaModifier) parts.push("SUPER")
            if (event.modifiers & Qt.ControlModifier) parts.push("CTRL")
            if (event.modifiers & Qt.AltModifier) parts.push("ALT")
            if (event.modifiers & Qt.ShiftModifier) parts.push("SHIFT")

            let keyName = ""
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) keyName = "RETURN"
            else if (event.key === Qt.Key_Space) keyName = "SPACE"
            else if (event.key === Qt.Key_Tab) keyName = "TAB"
            else if (event.key === Qt.Key_Backspace) keyName = "BACKSPACE"
            else if (event.key === Qt.Key_Escape) keyName = "ESCAPE"
            else if (event.key >= Qt.Key_F1 && event.key <= Qt.Key_F12) keyName = "F" + (event.key - Qt.Key_F1 + 1)
            else if (event.key >= Qt.Key_A && event.key <= Qt.Key_Z) keyName = String.fromCharCode(event.key)
            else if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) keyName = String.fromCharCode(event.key)
            else if (event.text && event.text.trim() !== "") keyName = event.text.trim().toUpperCase()
            if (keyName === "")
                return ""
            parts.push(keyName)
            return parts.join(" + ")
        }

        ColumnLayout {
            implicitWidth: 420
            spacing: 10
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Appends a new o.bind(...) entry to ~/.config/hypr/bindings.lua and reloads Hyprland.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: bindKeysField
                    Layout.fillWidth: true
                    readOnly: addBindingDialog.recording
                    placeholderText: addBindingDialog.recording
                                     ? qsTr("Press key combination…")
                                     : qsTr("Keys (e.g. SUPER + SHIFT + S)")
                    Keys.onPressed: function(event) {
                        if (!addBindingDialog.recording)
                            return
                        if (event.key === Qt.Key_Escape && event.modifiers === Qt.NoModifier) {
                            addBindingDialog.recording = false
                            event.accepted = true
                            return
                        }
                        const combo = addBindingDialog.formatRecordedKey(event)
                        if (combo !== "") {
                            bindKeysField.text = combo
                            addBindingDialog.recording = false
                            bindDescField.forceActiveFocus()
                        }
                        event.accepted = true
                    }
                }

                AccentButton {
                    highlighted: addBindingDialog.recording
                    text: addBindingDialog.recording ? qsTr("Cancel") : qsTr("Record")
                    onClicked: {
                        addBindingDialog.recording = !addBindingDialog.recording
                        if (addBindingDialog.recording)
                            bindKeysField.forceActiveFocus()
                    }
                }
            }

            TextField {
                id: bindDescField
                Layout.fillWidth: true
                placeholderText: qsTr("Description (e.g. Settings)")
            }

            TextField {
                id: bindCmdField
                Layout.fillWidth: true
                placeholderText: qsTr("Command (e.g. settings)")
                onAccepted: addBindingDialog.accept()
            }
        }
    }

    // Install Theme Dialog
    Dialog {
        id: installThemeDialog
        objectName: "installThemeDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Install Theme")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            themeSourceField.text = ""
            themeSourceField.forceActiveFocus()
        }
        onAccepted: {
            if (themeSourceField.text.trim() !== "")
                backend.installTheme(themeSourceField.text.trim())
        }

        ColumnLayout {
            implicitWidth: 420
            spacing: 12
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Paste a GitHub repository link, owner/repo, or full omarchy theme install command.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 13
            }

            TextField {
                id: themeSourceField
                Layout.fillWidth: true
                placeholderText: "https://github.com/user/omarchy-theme"
                onAccepted: installThemeDialog.accept()
            }
        }
    }

    // Install Plugin Dialog
    Dialog {
        id: installPluginDialog
        objectName: "installPluginDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Install Shell Plugin")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            pluginUrlField.text = ""
            pluginUrlField.forceActiveFocus()
        }
        onAccepted: {
            if (pluginUrlField.text.trim() !== "")
                backend.installPluginFromGit(pluginUrlField.text.trim())
        }

        ColumnLayout {
            implicitWidth: 380
            spacing: 12
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Enter the Git repository URL of the Omarchy shell plugin to install.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 13
            }

            TextField {
                id: pluginUrlField
                Layout.fillWidth: true
                placeholderText: "https://github.com/user/plugin-repo"
                onAccepted: installPluginDialog.accept()
            }
        }
    }

    // Confirmation Dialog for destructive actions
    Dialog {
        id: confirmActionDialog
        objectName: "confirmActionDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: root.pendingConfirmTitle
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (root.pendingConfirmKind === "systemAction")
                backend.systemAction(root.pendingConfirmArg1)
            else if (root.pendingConfirmKind === "removePlugin")
                backend.removePlugin(root.pendingConfirmArg1)
            else if (root.pendingConfirmKind === "removeApp")
                backend.removeUserApp(root.pendingConfirmArg1, root.pendingConfirmArg2, root.pendingConfirmArg3)
            else if (root.pendingConfirmKind === "deleteUser")
                backend.deleteUserAccount(root.pendingConfirmArg1, deleteHomeCheck.checked)
            else if (root.pendingConfirmKind === "endProcess")
                backend.terminateProcess(Number(root.pendingConfirmArg1))
            else if (root.pendingConfirmKind === "switchChannel")
                backend.setUpdateChannel(root.pendingConfirmArg1)
            else if (root.pendingConfirmKind === "rebootWindows")
                backend.rebootToWindows()
            else if (root.pendingConfirmKind === "forgetWifi")
                backend.forgetWifiNetwork(root.pendingConfirmArg1)
            else if (root.pendingConfirmKind === "removeBluetooth")
                backend.removeBluetoothDevice(root.pendingConfirmArg1)
        }

        ColumnLayout {
            implicitWidth: 360
            spacing: 10
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: root.pendingConfirmPrompt
                wrapMode: Text.Wrap
                font.pixelSize: 14
                color: theme.foreground
            }

            CheckBox {
                id: deleteHomeCheck
                visible: root.pendingConfirmKind === "deleteUser"
                checked: true
                text: qsTr("Also delete home directory and files")
                focusPolicy: Qt.TabFocus
            }
        }
    }

    // Safe-apply Display Revert Countdown Dialog
    Dialog {
        id: displayRevertDialog
        objectName: "displayRevertDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        closePolicy: Popup.NoAutoClose
        title: qsTr("Keep Display Settings?")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            implicitWidth: 360
            spacing: 14
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: {
                    void translator.language
                    return qsTr("Reverting to previous display settings in %1 s.")
                        .arg(Number(backend.displayRevertSeconds).toLocaleString(Qt.locale(), "f", 0))
                }
                wrapMode: Text.Wrap
                font.pixelSize: 13
                color: theme.colors.muted
            }

            UsageBar {
                Layout.fillWidth: true
                fraction: backend.displayRevertSeconds / 15.0
                barHeight: 6
                animate: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Item { Layout.fillWidth: true }

                AccentButton {
                    text: qsTr("Revert Now")
                    onClicked: backend.revertDisplayChanges()
                }

                AccentButton {
                    highlighted: true
                    text: qsTr("Keep Changes")
                    onClicked: backend.confirmDisplayChanges()
                }
            }
        }
    }
}
