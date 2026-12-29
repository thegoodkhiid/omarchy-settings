import QtQuick
import QtQuick.Layouts

// Modern grouped settings card inspired by macOS System Settings and Windows 11.
Rectangle {
    id: card
    default property alias content: inner.data

    Layout.fillWidth: true
    implicitHeight: inner.implicitHeight
    radius: theme.radius
    color: theme.light
           ? Qt.rgba(0, 0, 0, 0.035)
           : Qt.rgba(1, 1, 1, 0.045)
    border.width: 1
    border.color: theme.light
                  ? Qt.rgba(0, 0, 0, 0.09)
                  : Qt.rgba(1, 1, 1, 0.09)

    ColumnLayout {
        id: inner
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 0
    }
}
