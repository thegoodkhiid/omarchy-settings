import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    signal requestWifiPassword(string ssid)

    Layout.fillWidth: true
    spacing: 12

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Wi-Fi")
            subtitle: backend.wifiAvailable
                      ? (backend.wifiEnabled
                         ? (backend.activeNetworkSummary !== ""
                            ? backend.activeNetworkSummary
                            : qsTr("Enabled — not connected"))
                         : qsTr("Off"))
                      : qsTr("NetworkManager (nmcli) was not found")

            Switch {
                objectName: "wifiSwitch"
                enabled: backend.wifiAvailable
                checked: backend.wifiEnabled
                focusPolicy: Qt.NoFocus
                onToggled: backend.setWifiEnabled(checked)
            }
        }
    }

    SectionHeader {
        text: qsTr("CONNECTIONS")
        visible: backend.networkDevices.length > 0
    }

    SettingsCard {
        visible: backend.networkDevices.length > 0

        Repeater {
            model: backend.networkDevices
            delegate: SettingsRow {
                required property int index
                required property var modelData
                readonly property bool isConnected: modelData.state === "connected"

                topDivider: index > 0
                title: modelData.connection !== "" ? modelData.connection : modelData.device
                subtitle: "%1 • %2".arg(modelData.device).arg(modelData.state)

                Rectangle {
                    implicitWidth: stateLabel.implicitWidth + 16
                    implicitHeight: 24
                    radius: Math.min(4, theme.radius)
                    color: isConnected
                           ? Qt.alpha(theme.colors.green || theme.accent, 0.20)
                           : Qt.alpha(theme.foreground, 0.08)

                    Label {
                        id: stateLabel
                        anchors.centerIn: parent
                        text: isConnected ? qsTr("Connected") : qsTr("Disconnected")
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: isConnected ? (theme.colors.green || theme.accent) : theme.colors.muted
                    }
                }

                AccentButton {
                    visible: isConnected
                    text: qsTr("Disconnect")
                    onClicked: backend.disconnectDevice(modelData.device)
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 10
        visible: backend.wifiAvailable && backend.wifiEnabled

        SectionHeader {
            Layout.topMargin: 0
            Layout.bottomMargin: 0
            text: qsTr("AVAILABLE NETWORKS")
        }

        AccentButton {
            text: backend.scanningWifi ? qsTr("Scanning…") : qsTr("Rescan")
            enabled: !backend.scanningWifi
            onClicked: backend.scanWifi()
        }
    }

    SettingsCard {
        visible: backend.wifiAvailable && backend.wifiEnabled

        SettingsRow {
            visible: backend.wifiNetworks.length === 0
            topDivider: false
            title: qsTr("No Wi-Fi networks found")
            subtitle: qsTr("Press Rescan to search for nearby wireless networks.")
        }

        Repeater {
            model: backend.wifiNetworks
            delegate: SettingsRow {
                required property int index
                required property var modelData
                readonly property bool isCurrent: modelData.inUse === true

                topDivider: index > 0
                title: modelData.ssid
                subtitle: {
                    void translator.language
                    return qsTr("%1 • Signal %2%")
                        .arg(modelData.security)
                        .arg(Number(modelData.signal).toLocaleString(Qt.locale(), "f", 0))
                }

                Rectangle {
                    visible: isCurrent
                    implicitWidth: curLbl.implicitWidth + 16
                    implicitHeight: 24
                    radius: Math.min(4, theme.radius)
                    color: Qt.alpha(theme.colors.green || theme.accent, 0.20)

                    Label {
                        id: curLbl
                        anchors.centerIn: parent
                        text: qsTr("Connected")
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: theme.colors.green || theme.accent
                    }
                }

                AccentButton {
                    visible: !isCurrent
                    highlighted: true
                    text: qsTr("Connect")
                    onClicked: {
                        if (modelData.secured)
                            page.requestWifiPassword(modelData.ssid)
                        else
                            backend.connectWifi(modelData.ssid, "")
                    }
                }
            }
        }
    }

    SectionHeader { text: qsTr("PREFERENCES") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("DNS Provider")
            subtitle: qsTr("Choose how domain names are resolved across the system.")

            SegmentedBar {
                currentValue: backend.dnsMode
                options: [
                    { value: "DHCP", label: qsTr("Automatic") },
                    { value: "Cloudflare", label: "Cloudflare" },
                    { value: "Google", label: "Google" }
                ]
                onSelected: function(v) { backend.setDnsMode(v) }
            }
        }

        SettingsRow {
            title: qsTr("Wi-Fi Band")
            subtitle: qsTr("Pin wireless connections to a specific frequency band.")

            SegmentedBar {
                currentValue: backend.wifiBand
                options: [
                    { value: "auto", label: qsTr("Auto") },
                    { value: "2.4", label: "2.4 GHz" },
                    { value: "5", label: "5 GHz" },
                    { value: "6", label: "6 GHz" }
                ]
                onSelected: function(v) { backend.setWifiBand(v) }
            }
        }

        SettingsRow {
            title: qsTr("Restart Wi-Fi")
            subtitle: qsTr("Reset the wireless stack if networks stop responding.")

            AccentButton {
                text: qsTr("Restart")
                onClicked: backend.restartService("wifi")
            }
        }
    }
}
