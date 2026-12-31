import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root
    property bool rightToLeft: false
    property string pendingEditUsername: ""
    property string pendingPasswordUser: ""
    property string passwordErrorText: ""
    property string addUserErrorText: ""
    readonly property bool anyOpened: editNameDialog.visible || changePasswordDialog.visible || addUserDialog.visible

    function openEditName(username, currentFullName) {
        pendingEditUsername = username
        editNameField.text = currentFullName
        editNameDialog.open()
    }

    function openChangePassword(username) {
        pendingPasswordUser = username
        newPassField.text = ""
        confirmPassField.text = ""
        passwordErrorText = ""
        changePasswordDialog.open()
    }

    function openAddUser() {
        addUsernameField.text = ""
        addFullNameField.text = ""
        addUserPassField.text = ""
        addUserConfirmField.text = ""
        addUserAdminSwitch.checked = false
        addUserErrorText = ""
        addUserDialog.open()
    }

    // Edit User Display Name Dialog
    Dialog {
        id: editNameDialog
        objectName: "editNameDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Edit Display Name")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: editNameField.forceActiveFocus()
        onAccepted: backend.updateUserFullName(root.pendingEditUsername, editNameField.text)

        ColumnLayout {
            implicitWidth: 340
            spacing: 12
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            TextField {
                id: editNameField
                Layout.fillWidth: true
                placeholderText: qsTr("Full Name")
                onAccepted: editNameDialog.accept()
            }
        }
    }

    // Change Password Dialog
    Dialog {
        id: changePasswordDialog
        objectName: "changePasswordDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Change Password for %1").arg(root.pendingPasswordUser)
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: newPassField.forceActiveFocus()
        onAccepted: {
            if (newPassField.text === "") {
                root.passwordErrorText = qsTr("Password cannot be empty.")
                changePasswordDialog.open()
                return
            }
            if (newPassField.text !== confirmPassField.text) {
                root.passwordErrorText = qsTr("Passwords do not match.")
                changePasswordDialog.open()
                return
            }
            backend.changeUserPassword(root.pendingPasswordUser, newPassField.text)
            newPassField.text = ""
            confirmPassField.text = ""
        }

        ColumnLayout {
            implicitWidth: 360
            spacing: 12
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("You will be asked to authorize with your current administrator password.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 12
            }

            TextField {
                id: newPassField
                Layout.fillWidth: true
                placeholderText: qsTr("New Password")
                echoMode: TextInput.Password
            }

            TextField {
                id: confirmPassField
                Layout.fillWidth: true
                placeholderText: qsTr("Confirm New Password")
                echoMode: TextInput.Password
                onAccepted: changePasswordDialog.accept()
            }

            Label {
                visible: root.passwordErrorText !== ""
                Layout.fillWidth: true
                text: root.passwordErrorText
                color: theme.colors.red || "#f7768e"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }
    }

    // Add User Dialog
    Dialog {
        id: addUserDialog
        objectName: "addUserDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Add User Account")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: addUsernameField.forceActiveFocus()
        onAccepted: {
            const uname = addUsernameField.text.trim()
            if (!/^[a-z_][a-z0-9_-]*$/.test(uname)) {
                root.addUserErrorText = qsTr("Use lowercase letters, digits, underscores, or hyphens")
                addUserDialog.open()
                return
            }
            if (addUserPassField.text !== addUserConfirmField.text) {
                root.addUserErrorText = qsTr("Passwords do not match.")
                addUserDialog.open()
                return
            }
            backend.createUserAccount(uname, addFullNameField.text.trim(),
                                      addUserAdminSwitch.checked, addUserPassField.text)
            addUserPassField.text = ""
            addUserConfirmField.text = ""
        }

        ColumnLayout {
            implicitWidth: 380
            spacing: 10
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            TextField {
                id: addUsernameField
                Layout.fillWidth: true
                placeholderText: qsTr("Username (lowercase)")
            }

            TextField {
                id: addFullNameField
                Layout.fillWidth: true
                placeholderText: qsTr("Full Name")
            }

            RowLayout {
                Layout.fillWidth: true

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Administrator (wheel group)")
                    font.pixelSize: 13
                    color: theme.foreground
                    horizontalAlignment: Text.AlignLeft
                }

                Switch {
                    id: addUserAdminSwitch
                    focusPolicy: Qt.TabFocus
                }
            }

            TextField {
                id: addUserPassField
                Layout.fillWidth: true
                placeholderText: qsTr("Initial Password")
                echoMode: TextInput.Password
            }

            TextField {
                id: addUserConfirmField
                Layout.fillWidth: true
                placeholderText: qsTr("Confirm Password")
                echoMode: TextInput.Password
                onAccepted: addUserDialog.accept()
            }

            Label {
                visible: root.addUserErrorText !== ""
                Layout.fillWidth: true
                text: root.addUserErrorText
                color: theme.colors.red || "#f7768e"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }
    }
}
