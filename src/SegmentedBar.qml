import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Compact segmented selector styled after macOS and Windows 11 pill controls.
Rectangle {
    id: seg
    property var options: []
    property string currentValue: ""
    signal selected(string value)

    implicitWidth: row.implicitWidth + 6
    implicitHeight: 34
    radius: Math.min(7, theme.radius)
    color: theme.light ? Qt.rgba(0, 0, 0, 0.055) : Qt.rgba(1, 1, 1, 0.065)
    border.width: 1
    border.color: theme.light ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.08)

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: 3
        spacing: 2

        Repeater {
            model: seg.options
            delegate: Rectangle {
                required property var modelData
                readonly property bool active: modelData.value === seg.currentValue

                Layout.fillHeight: true
                implicitWidth: Math.max(52, lbl.implicitWidth + 20)
                radius: Math.min(5, theme.radius)
                color: active
                       ? theme.accent
                       : (mouse.containsMouse
                          ? (theme.light ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.08))
                          : "transparent")

                Behavior on color { ColorAnimation { duration: 110 } }

                Label {
                    id: lbl
                    anchors.centerIn: parent
                    text: modelData.label
                    font.pixelSize: 12
                    font.weight: active ? Font.DemiBold : Font.Normal
                    color: active ? theme.accentForeground : theme.foreground
                }

                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (!active)
                            seg.selected(modelData.value)
                    }
                }
            }
        }
    }
}
