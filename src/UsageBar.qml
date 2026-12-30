import QtQuick
import QtQuick.Layouts

// Horizontal rounded progress / capacity bar.
Rectangle {
    id: bar
    property real fraction: 0.0
    property color fillColor: theme.accent
    property int barHeight: 8
    property bool animate: false

    Layout.preferredHeight: barHeight
    implicitHeight: barHeight
    radius: Math.min(barHeight / 2, theme.radius)
    color: theme.light ? Qt.rgba(0, 0, 0, 0.09) : Qt.rgba(1, 1, 1, 0.10)

    Rectangle {
        height: parent.height
        width: parent.width * Math.max(0, Math.min(1, bar.fraction))
        radius: parent.radius
        color: bar.fillColor

        Behavior on width {
            enabled: bar.animate
            NumberAnimation { duration: 140 }
        }
    }
}
