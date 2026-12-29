import QtQuick
import QtQuick.Layouts

// Modern grouped settings card inspired by macOS System Settings and Windows 11.
Rectangle {
    id: card
    default property alias content: inner.data

    Layout.fillWidth: true
    implicitHeight: inner.implicitHeight
    radius: Math.min(10, theme.radius)
    color: theme.light
           ? Qt.rgba(1, 1, 1, 0.78)
           : Qt.rgba(1, 1, 1, 0.042)
    border.width: 1
    border.color: theme.light
                  ? Qt.rgba(0, 0, 0, 0.085)
                  : Qt.rgba(1, 1, 1, 0.085)

    ColumnLayout {
        id: inner
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 0
    }
}
