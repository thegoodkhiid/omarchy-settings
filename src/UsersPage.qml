import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Users & Accounts page modeled after macOS Users & Groups and Windows 11 Accounts.
ColumnLayout {
    id: page
    signal requestEditName(string username, string currentFullName)
    signal requestChangePassword(string username)
    signal requestAddUser()
    signal requestDeleteUser(string username)

    Layout.fillWidth: true
    spacing: 12

    // Current User Hero Profile Card
    SettingsCard {
        Item {
            Layout.fillWidth: true
            implicitHeight: profileHero.implicitHeight + 36

            RowLayout {
                id: profileHero
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 18
                spacing: 18

                UserAvatar {
                    displayName: backend.userFullName !== "" ? backend.userFullName : backend.userName
                    avatarUrl: backend.userAvatarUrl
                    hasAvatar: backend.hasUserAvatar
                    diameter: 72
                    accentRing: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: backend.userFullName !== "" ? backend.userFullName : backend.userName
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            color: theme.foreground
                            horizontalAlignment: Text.AlignLeft
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            implicitWidth: roleBadgeLbl.implicitWidth + 16
                            implicitHeight: 22
                            radius: Math.min(4, theme.radius)
                            color: backend.userIsAdmin
                                   ? Qt.alpha(theme.accent, 0.20)
                                   : Qt.alpha(theme.foreground, 0.08)

                            Label {
                                id: roleBadgeLbl
                                anchors.centerIn: parent
                                text: backend.userIsAdmin ? qsTr("Administrator") : qsTr("Standard")
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: backend.userIsAdmin ? theme.accent : theme.colors.muted
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: "@%1 • %2".arg(backend.userName).arg(backend.userHomeDir)
                        font.pixelSize: 12
                        color: theme.colors.muted
                        horizontalAlignment: Text.AlignLeft
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        Layout.topMargin: 6
                        spacing: 8

                        AccentButton {
                            objectName: "changeAvatarButton"
                            highlighted: true
                            text: qsTr("Change Picture…")
                            onClicked: backend.chooseUserAvatar(qsTr("Choose Profile Picture"))
                        }

                        AccentButton {
                            visible: backend.hasUserAvatar
                            text: qsTr("Remove Picture")
                            onClicked: backend.removeUserAvatar()
                        }

                        AccentButton {
                            text: qsTr("Edit Name…")
                            onClicked: page.requestEditName(backend.userName, backend.userFullName)
                        }
                    }
                }
            }
        }
    }

    SectionHeader { text: qsTr("SIGN-IN & SECURITY") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Account Password")
            subtitle: qsTr("Update your Linux login and sudo password securely.")

            AccentButton {
                objectName: "changePasswordButton"
                highlighted: true
                text: qsTr("Change Password…")
                onClicked: page.requestChangePassword(backend.userName)
            }
        }

        SettingsRow {
            title: qsTr("Fingerprint Sign-In")
            subtitle: qsTr("Enroll fingerprints for the lock screen, sudo, and polkit prompts.")

            AccentButton {
                text: qsTr("Set Up…")
                onClicked: backend.launchSecuritySetup("fingerprint")
            }
        }

        SettingsRow {
            title: qsTr("Security Key (FIDO2)")
            subtitle: qsTr("Pair a hardware security key for authentication.")

            AccentButton {
                text: qsTr("Set Up…")
                onClicked: backend.launchSecuritySetup("fido2")
            }
        }

        SettingsRow {
            title: qsTr("Disk Encryption Password")
            subtitle: qsTr("Change the passphrase used to unlock this drive at boot.")

            AccentButton {
                text: qsTr("Change…")
                onClicked: backend.launchSecuritySetup("drive")
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 10

        SectionHeader {
            Layout.topMargin: 0
            Layout.bottomMargin: 0
            text: qsTr("USER ACCOUNTS")
        }

        AccentButton {
            objectName: "addUserButton"
            highlighted: true
            text: qsTr("Add User…")
            onClicked: page.requestAddUser()
        }
    }

    SettingsCard {
        SettingsRow {
            visible: backend.userAccounts.length === 0
            topDivider: false
            title: qsTr("No user accounts found")
            subtitle: qsTr("User accounts from /etc/passwd appear here.")
        }

        Repeater {
            model: backend.userAccounts
            delegate: Item {
                required property int index
                required property var modelData
                readonly property bool isCurrent: modelData.isCurrent === true
                readonly property bool isAdmin: modelData.isAdmin === true

                Layout.fillWidth: true
                implicitHeight: Math.max(64, userRowLayout.implicitHeight + 22)

                Rectangle {
                    visible: index > 0
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    height: 1
                    color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
                }

                RowLayout {
                    id: userRowLayout
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 12

                    UserAvatar {
                        displayName: modelData.fullName
                        avatarUrl: modelData.avatarUrl
                        hasAvatar: modelData.hasAvatar === true
                        diameter: 38
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            spacing: 8

                            Label {
                                text: modelData.fullName
                                font.pixelSize: 14
                                font.weight: Font.Medium
                                color: theme.foreground
                                horizontalAlignment: Text.AlignLeft
                            }

                            Rectangle {
                                implicitWidth: acctRoleLbl.implicitWidth + 14
                                implicitHeight: 20
                                radius: Math.min(4, theme.radius)
                                color: isAdmin
                                       ? Qt.alpha(theme.accent, 0.18)
                                       : Qt.alpha(theme.foreground, 0.08)

                                Label {
                                    id: acctRoleLbl
                                    anchors.centerIn: parent
                                    text: isAdmin ? qsTr("Administrator") : qsTr("Standard")
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                    color: isAdmin ? theme.accent : theme.colors.muted
                                }
                            }

                            Rectangle {
                                visible: isCurrent
                                implicitWidth: curUserLbl.implicitWidth + 14
                                implicitHeight: 20
                                radius: Math.min(4, theme.radius)
                                color: Qt.alpha(theme.colors.green || theme.accent, 0.18)

                                Label {
                                    id: curUserLbl
                                    anchors.centerIn: parent
                                    text: qsTr("Current")
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                    color: theme.colors.green || theme.accent
                                }
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            text: "@%1 • %2".arg(modelData.username).arg(modelData.shell)
                            font.pixelSize: 12
                            color: theme.colors.muted
                            horizontalAlignment: Text.AlignLeft
                            elide: Text.ElideRight
                        }
                    }

                    AccentButton {
                        text: qsTr("Password")
                        onClicked: page.requestChangePassword(modelData.username)
                    }

                    AccentButton {
                        visible: !isCurrent
                        text: isAdmin ? qsTr("Make Standard") : qsTr("Make Admin")
                        onClicked: backend.setUserAdmin(modelData.username, !isAdmin)
                    }

                    AccentButton {
                        visible: !isCurrent
                        danger: true
                        text: qsTr("Remove")
                        onClicked: page.requestDeleteUser(modelData.username)
                    }
                }
            }
        }
    }
}
