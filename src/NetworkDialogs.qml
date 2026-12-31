import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root
    property bool rightToLeft: false
    property string pendingWifiSsid: ""
    readonly property bool anyOpened: wifiPasswordDialog.visible || wifiShareDialog.visible

    function openWifiPassword(ssid) {
        pendingWifiSsid = ssid
        wifiPasswordDialog.open()
    }

    function openWifiShare(device, ssid) {
        backend.loadWifiShare(device, ssid)
        wifiShareDialog.open()
    }

    // Wi-Fi Password Dialog
    Dialog {
        id: wifiPasswordDialog
        objectName: "wifiPasswordDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Connect to %1").arg(root.pendingWifiSsid)
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            wifiPassField.text = ""
            wifiPassField.forceActiveFocus()
        }
        onAccepted: backend.connectWifi(root.pendingWifiSsid, wifiPassField.text)

        ColumnLayout {
            implicitWidth: 340
            spacing: 12
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: qsTr("Enter the Wi-Fi password for this network.")
                wrapMode: Text.Wrap
                color: theme.colors.muted
                font.pixelSize: 13
            }

            TextField {
                id: wifiPassField
                Layout.fillWidth: true
                placeholderText: qsTr("Password")
                echoMode: TextInput.Password
                onAccepted: wifiPasswordDialog.accept()
            }
        }
    }

    // Share Wi-Fi QR Code Dialog
    Dialog {
        id: wifiShareDialog
        objectName: "wifiShareDialog"
        property bool revealPassword: false
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Share Wi-Fi")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Close
        onOpened: revealPassword = false
        onClosed: {
            revealPassword = false
            backend.clearWifiShare()
        }

        ColumnLayout {
            implicitWidth: 340
            spacing: 14
            LayoutMirroring.enabled: root.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                text: {
                    void translator.language
                    if (backend.wifiShareLoading)
                        return qsTr("Loading Wi-Fi credentials…")
                    if (backend.wifiShareError !== "")
                        return qsTr("Could not generate QR code: %1").arg(backend.wifiShareError)
                    return qsTr("Scan this QR code with a phone or tablet to join %1.").arg(backend.wifiShareSsid)
                }
                wrapMode: Text.Wrap
                color: backend.wifiShareError !== "" ? (theme.colors.red || "#f7768e") : theme.colors.muted
                font.pixelSize: 13
            }

            BusyIndicator {
                visible: backend.wifiShareLoading
                running: backend.wifiShareLoading
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 36
                implicitHeight: 36
            }

            Rectangle {
                visible: !backend.wifiShareLoading && backend.wifiShareError === "" && backend.wifiShareQrUrl.toString() !== ""
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 236
                implicitHeight: 236
                radius: Math.min(12, Math.max(4, theme.radius))
                color: "#ffffff"

                Image {
                    objectName: "wifiShareQrImage"
                    anchors.centerIn: parent
                    width: 220
                    height: 220
                    source: backend.wifiShareQrUrl
                    sourceSize.width: 320
                    sourceSize.height: 320
                    fillMode: Image.PreserveAspectFit
                    smooth: false
                    cache: false
                }
            }

            Rectangle {
                visible: !backend.wifiShareLoading && backend.wifiShareError === "" && backend.wifiShareSsid !== ""
                Layout.fillWidth: true
                implicitHeight: shareInfoCol.implicitHeight + 20
                radius: Math.min(8, theme.radius)
                color: theme.light ? Qt.rgba(0, 0, 0, 0.035) : Qt.rgba(1, 1, 1, 0.04)
                border.width: 1
                border.color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.08)

                ColumnLayout {
                    id: shareInfoCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 12
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Network")
                            font.pixelSize: 12
                            color: theme.colors.muted
                        }

                        Label {
                            Layout.fillWidth: true
                            text: backend.wifiShareSsid
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            color: theme.foreground
                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideRight
                        }

                        StatusBadge {
                            visible: backend.wifiShareSecurity !== ""
                            small: true
                            tone: "accent"
                            text: backend.wifiShareSecurity === "Open" ? qsTr("Open") : backend.wifiShareSecurity
                        }
                    }

                    RowLayout {
                        visible: backend.wifiSharePassword !== ""
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Password")
                            font.pixelSize: 12
                            color: theme.colors.muted
                        }

                        Label {
                            objectName: "wifiSharePasswordLabel"
                            Layout.fillWidth: true
                            text: wifiShareDialog.revealPassword ? backend.wifiSharePassword : "••••••••••••"
                            font.pixelSize: 13
                            font.family: "monospace"
                            color: theme.foreground
                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideRight
                        }

                        AccentButton {
                            implicitHeight: 28
                            leftPadding: 10
                            rightPadding: 10
                            text: wifiShareDialog.revealPassword ? qsTr("Hide") : qsTr("Show")
                            onClicked: wifiShareDialog.revealPassword = !wifiShareDialog.revealPassword
                        }

                        AccentButton {
                            implicitHeight: 28
                            leftPadding: 10
                            rightPadding: 10
                            text: qsTr("Copy")
                            onClicked: backend.copyWifiPassword()
                        }
                    }
                }
            }
        }
    }
}
