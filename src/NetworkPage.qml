import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    signal requestWifiPassword(string ssid)
    signal requestShareWifi(string device, string ssid)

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
                    objectName: "shareWifiConnectionButton"
                    visible: isConnected && modelData.type === "wifi"
                    text: qsTr("Share QR")
                    onClicked: page.requestShareWifi(modelData.device, modelData.connection)
                }

                AccentButton {
                    visible: isConnected
                    text: qsTr("Disconnect")
                    onClicked: backend.disconnectDevice(modelData.device)
                }
            }
        }
    }

    function formatMetric(value) {
        void translator.language
        if (value < 0)
            return "—"
        return Number(value).toLocaleString(Qt.locale(), "f", value >= 100 ? 0 : 1)
    }

    SectionHeader {
        text: qsTr("SPEED TEST")
    }

    SettingsCard {
        id: speedTestCard

        SettingsRow {
            topDivider: false
            title: qsTr("Internet Speed Test")
            subtitle: {
                void translator.language
                if (backend.speedTestState === "ping")
                    return qsTr("Measuring latency…")
                if (backend.speedTestState === "download")
                    return qsTr("Testing download speed…")
                if (backend.speedTestState === "upload")
                    return qsTr("Testing upload speed…")
                if (backend.speedTestState === "done")
                    return backend.speedTestServer !== ""
                           ? qsTr("Server: %1").arg(backend.speedTestServer)
                           : qsTr("Test complete")
                if (backend.speedTestState === "error")
                    return qsTr("Speed test failed: %1").arg(backend.speedTestError)
                return qsTr("Measure download speed, upload speed, and latency.")
            }

            BusyIndicator {
                visible: backend.speedTestRunning
                running: backend.speedTestRunning
                implicitWidth: 24
                implicitHeight: 24
            }

            AccentButton {
                objectName: "speedTestButton"
                highlighted: !backend.speedTestRunning
                text: backend.speedTestRunning
                      ? qsTr("Cancel")
                      : (backend.speedTestState === "done" ? qsTr("Run Again") : qsTr("Run Test"))
                onClicked: {
                    if (backend.speedTestRunning)
                        backend.cancelSpeedTest()
                    else
                        backend.startSpeedTest()
                }
            }
        }

        // Animated progress bar while test is running
        Item {
            visible: backend.speedTestRunning
            Layout.fillWidth: true
            implicitHeight: 16

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                height: 4
                radius: 2
                color: theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.10)

                Rectangle {
                    height: parent.height
                    radius: 2
                    width: Math.max(0, Math.min(parent.width, parent.width * backend.speedTestProgress))
                    color: theme.accent
                    Behavior on width { NumberAnimation { duration: 140 } }
                }
            }
        }

        // Live & completed speed test metrics
        Item {
            objectName: "speedTestResults"
            visible: backend.speedTestRunning || backend.speedTestState === "done"
            Layout.fillWidth: true
            implicitHeight: metricsRow.implicitHeight + 28

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                height: 1
                color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
            }

            RowLayout {
                id: metricsRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                // Download tile
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: dlCol.implicitHeight + 20
                    radius: Math.min(8, theme.radius)
                    color: theme.light ? Qt.rgba(0, 0, 0, 0.03) : Qt.rgba(1, 1, 1, 0.035)
                    border.width: 1
                    border.color: backend.speedTestState === "download"
                                  ? theme.accent
                                  : (theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.07))

                    ColumnLayout {
                        id: dlCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 12
                        spacing: 2

                        RowLayout {
                            spacing: 5
                            Label {
                                text: "↓"
                                font.pixelSize: 12
                                font.weight: Font.Bold
                                color: theme.colors.green || theme.accent
                            }
                            Label {
                                text: qsTr("Download")
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: theme.colors.muted
                            }
                        }

                        RowLayout {
                            spacing: 4
                            Label {
                                objectName: "speedTestDownloadValue"
                                Layout.alignment: Qt.AlignBaseline
                                text: page.formatMetric(backend.speedTestDownloadMbps)
                                font.pixelSize: 22
                                font.weight: Font.Bold
                                color: theme.foreground
                            }
                            Label {
                                visible: backend.speedTestDownloadMbps >= 0
                                Layout.alignment: Qt.AlignBaseline
                                text: qsTr("Mbps")
                                font.pixelSize: 12
                                color: theme.colors.muted
                            }
                        }
                    }
                }

                // Upload tile
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: ulCol.implicitHeight + 20
                    radius: Math.min(8, theme.radius)
                    color: theme.light ? Qt.rgba(0, 0, 0, 0.03) : Qt.rgba(1, 1, 1, 0.035)
                    border.width: 1
                    border.color: backend.speedTestState === "upload"
                                  ? theme.accent
                                  : (theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.07))

                    ColumnLayout {
                        id: ulCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 12
                        spacing: 2

                        RowLayout {
                            spacing: 5
                            Label {
                                text: "↑"
                                font.pixelSize: 12
                                font.weight: Font.Bold
                                color: theme.colors.blue || theme.accent
                            }
                            Label {
                                text: qsTr("Upload")
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: theme.colors.muted
                            }
                        }

                        RowLayout {
                            spacing: 4
                            Label {
                                objectName: "speedTestUploadValue"
                                Layout.alignment: Qt.AlignBaseline
                                text: page.formatMetric(backend.speedTestUploadMbps)
                                font.pixelSize: 22
                                font.weight: Font.Bold
                                color: theme.foreground
                            }
                            Label {
                                visible: backend.speedTestUploadMbps >= 0
                                Layout.alignment: Qt.AlignBaseline
                                text: qsTr("Mbps")
                                font.pixelSize: 12
                                color: theme.colors.muted
                            }
                        }
                    }
                }

                // Ping & Jitter tile
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: Math.max(dlCol.implicitHeight, ulCol.implicitHeight, pingCol.implicitHeight) + 20
                    radius: Math.min(8, theme.radius)
                    color: theme.light ? Qt.rgba(0, 0, 0, 0.03) : Qt.rgba(1, 1, 1, 0.035)
                    border.width: 1
                    border.color: backend.speedTestState === "ping"
                                  ? theme.accent
                                  : (theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.07))

                    ColumnLayout {
                        id: pingCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 12
                        spacing: 2

                        RowLayout {
                            spacing: 6
                            Label {
                                text: qsTr("Ping")
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: theme.colors.muted
                            }
                            Label {
                                visible: backend.speedTestJitterMs >= 0
                                text: qsTr("Jitter %1 ms").arg(page.formatMetric(backend.speedTestJitterMs))
                                font.pixelSize: 11
                                color: theme.colors.muted
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            spacing: 4
                            Label {
                                objectName: "speedTestPingValue"
                                Layout.alignment: Qt.AlignBaseline
                                text: page.formatMetric(backend.speedTestPingMs)
                                font.pixelSize: 22
                                font.weight: Font.Bold
                                color: theme.foreground
                            }
                            Label {
                                visible: backend.speedTestPingMs >= 0
                                Layout.alignment: Qt.AlignBaseline
                                text: qsTr("ms")
                                font.pixelSize: 12
                                color: theme.colors.muted
                            }
                        }
                    }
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
                    objectName: "shareWifiNetworkButton"
                    visible: isCurrent
                    text: qsTr("Share QR")
                    onClicked: page.requestShareWifi("", modelData.ssid)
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
