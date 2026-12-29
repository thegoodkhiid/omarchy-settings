import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ColumnLayout {
    Layout.fillWidth: true
    spacing: 12

    SettingsCard {
        SettingsRow {
            topDivider: false
            title: qsTr("Bluetooth")
            subtitle: backend.bluetoothAvailable
                      ? (backend.bluetoothPowered
                         ? (backend.bluetoothControllerName !== ""
                            ? qsTr("On — discoverable as %1").arg(backend.bluetoothControllerName)
                            : qsTr("On"))
                         : qsTr("Off"))
                      : qsTr("BlueZ (bluetoothctl) was not found")

            Switch {
                objectName: "bluetoothSwitch"
                enabled: backend.bluetoothAvailable
                checked: backend.bluetoothPowered
                focusPolicy: Qt.NoFocus
                onToggled: backend.setBluetoothPowered(checked)
            }
        }

        SettingsRow {
            visible: backend.bluetoothAvailable && backend.bluetoothPowered
            title: qsTr("Discoverable")
            subtitle: qsTr("Allow nearby devices to find this computer.")

            Switch {
                checked: backend.bluetoothDiscoverable
                focusPolicy: Qt.NoFocus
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
            subtitle: qsTr("Pair headphones, mice, or keyboards with Super+Ctrl+B.")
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
