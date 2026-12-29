import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A single row inside a SettingsCard with title, optional description, and
// right-aligned control slot.
Item {
    id: row
    property string title: ""
    property string subtitle: ""
    property bool topDivider: true
    property bool clickable: false
    default property alias control: controlSlot.data
    signal clicked()

    Layout.fillWidth: true
    implicitHeight: Math.max(54, contentLayout.implicitHeight + 22)

    Rectangle {
        anchors.fill: parent
        radius: Math.max(0, theme.radius - 1)
        color: row.clickable && hoverArea.containsMouse
               ? (theme.light ? Qt.rgba(0, 0, 0, 0.045) : Qt.rgba(1, 1, 1, 0.06))
               : "transparent"
        Behavior on color { ColorAnimation { duration: 110 } }
    }

    Rectangle {
        visible: row.topDivider
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        height: 1
        color: theme.light ? Qt.rgba(0, 0, 0, 0.07) : Qt.rgba(1, 1, 1, 0.07)
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        enabled: row.clickable
        hoverEnabled: row.clickable
        cursorShape: row.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: row.clicked()
    }

    RowLayout {
        id: contentLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 16

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: row.title
                font.pixelSize: 14
                font.weight: Font.Medium
                color: theme.foreground
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }

            Label {
                visible: row.subtitle !== ""
                Layout.fillWidth: true
                text: row.subtitle
                font.pixelSize: 12
                color: theme.colors.muted || Qt.alpha(theme.foreground, 0.65)
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }
        }

        RowLayout {
            id: controlSlot
            Layout.alignment: Qt.AlignVCenter
            spacing: 8
        }
    }
}
