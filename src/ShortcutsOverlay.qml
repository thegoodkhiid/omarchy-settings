import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: help
    objectName: "help"
    property bool rightToLeft: false

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 24
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection
        radius: theme.radius
    }

    ColumnLayout {
        spacing: 10
        LayoutMirroring.enabled: help.rightToLeft
        LayoutMirroring.childrenInherit: true

        Label {
            text: qsTr("Keyboard Shortcuts")
            font.pixelSize: 16
            font.weight: Font.Bold
            color: theme.foreground
            Layout.bottomMargin: 4
        }

        Repeater {
            model: [
                { keys: "Up / Down", action: qsTr("Switch settings category") },
                { keys: "J / K", action: qsTr("Next or previous category") },
                { keys: "1 / 2 / 3", action: qsTr("Switch tabs inside a page") },
                { keys: "Tab", action: qsTr("Move focus across controls") },
                { keys: "/ or Ctrl+F", action: qsTr("Search settings") },
                { keys: "R", action: qsTr("Refresh current page") },
                { keys: "Escape", action: qsTr("Clear search or close dialog") },
                { keys: "? or F1", action: qsTr("Show or hide the shortcuts") },
                { keys: "Q", action: qsTr("Quit") }
            ]
            delegate: RowLayout {
                required property var modelData
                spacing: 24

                Label {
                    Layout.preferredWidth: 104
                    text: modelData.keys
                    color: theme.accent
                    font.bold: true
                }
                Label {
                    text: modelData.action
                    color: theme.foreground
                }
            }
        }
    }
}
