import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    id: page
    signal requestRemoveBluetooth(string address, string name)

    Layout.fillWidth: true
    spacing: 12

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Bluetooth")
            subtitle: backend.bluetoothAvailable
                      ? (backend.bluetoothPowered
                         ? (backend.bluetoothControllerName !== ""
                            ? (backend.bluetoothDiscoverable
                               ? qsTr("On — discoverable as %1").arg(backend.bluetoothControllerName)
                               : qsTr("On — %1").arg(backend.bluetoothControllerName))
                            : qsTr("On"))
                         : qsTr("Off"))
                      : qsTr("BlueZ (bluetoothctl) was not found")

            Switch {
                objectName: "bluetoothSwitch"
                enabled: backend.bluetoothAvailable
                checked: backend.bluetoothPowered
                focusPolicy: Qt.TabFocus
                onToggled: backend.setBluetoothPowered(checked)
            }
        }

        SettingsRow {
            visible: backend.bluetoothAvailable && backend.bluetoothPowered
            title: qsTr("Discoverable")
            subtitle: qsTr("Allow nearby devices to find this computer.")

            Switch {
                checked: backend.bluetoothDiscoverable
                focusPolicy: Qt.TabFocus
                onToggled: backend.setBluetoothDiscoverable(checked)
            }
        }
    }

    SectionHeader {
        text: qsTr("MY DEVICES")
        visible: backend.bluetoothAvailable
    }

    SettingsCard {
        visible: backend.bluetoothAvailable

        SettingsRow {
            visible: backend.bluetoothDevices.length === 0
            topDivider: false
            title: qsTr("No paired devices")
            subtitle: qsTr("Scan for nearby devices below to pair headphones, mice, or keyboards.")
        }

        Repeater {
            model: backend.bluetoothDevices
            delegate: SettingsRow {
                required property int index
                required property var modelData
                readonly property bool isConnected: modelData.connected === true

                topDivider: index > 0
                title: modelData.name
                subtitle: isConnected
                          ? qsTr("Connected • %1").arg(modelData.address)
                          : qsTr("Not connected • %1").arg(modelData.address)

                AccentButton {
                    highlighted: !isConnected
                    enabled: backend.bluetoothPowered
                    text: isConnected ? qsTr("Disconnect") : qsTr("Connect")
                    onClicked: {
                        if (isConnected)
                            backend.disconnectBluetoothDevice(modelData.address)
                        else
                            backend.connectBluetoothDevice(modelData.address)
                    }
                }

                AccentButton {
                    danger: true
                    text: qsTr("Forget")
                    onClicked: page.requestRemoveBluetooth(modelData.address, modelData.name)
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 10
        visible: backend.bluetoothAvailable && backend.bluetoothPowered

        SectionHeader {
            Layout.topMargin: 0
            Layout.bottomMargin: 0
            text: qsTr("NEARBY DEVICES")
        }

        BusyIndicator {
            visible: backend.scanningBluetooth
            running: backend.scanningBluetooth
            implicitWidth: 20
            implicitHeight: 20
        }

        AccentButton {
            objectName: "scanBluetoothButton"
            text: backend.scanningBluetooth ? qsTr("Scanning…") : qsTr("Scan")
            enabled: !backend.scanningBluetooth
            onClicked: backend.scanBluetooth()
        }
    }

    SettingsCard {
        visible: backend.bluetoothAvailable && backend.bluetoothPowered

        SettingsRow {
            visible: backend.discoveredBluetoothDevices.length === 0
            topDivider: false
            title: qsTr("No nearby devices found")
            subtitle: qsTr("Put your accessory in pairing mode and click Scan.")
        }

        Repeater {
            model: backend.discoveredBluetoothDevices
            delegate: SettingsRow {
                required property int index
                required property var modelData

                topDivider: index > 0
                title: modelData.name
                subtitle: modelData.address

                AccentButton {
                    highlighted: true
                    text: qsTr("Pair")
                    onClicked: backend.pairBluetoothDevice(modelData.address)
                }
            }
        }
    }

    SectionHeader { text: qsTr("TROUBLESHOOTING") }

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Restart Bluetooth")
            subtitle: qsTr("Restart the Bluetooth service if a device refuses to reconnect.")

            AccentButton {
                text: qsTr("Restart")
                onClicked: backend.restartService("bluetooth")
            }
        }
    }
}
