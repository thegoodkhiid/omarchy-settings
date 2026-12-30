import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// Button that follows theme.radius, supports keyboard Tab navigation,
// and ensures legible text on any accent.
Button {
    id: btn
    property bool danger: false

    Material.roundedScale: theme.radius
    focusPolicy: Qt.TabFocus
    implicitHeight: 34
    topPadding: 0
    bottomPadding: 0
    leftPadding: 14
    rightPadding: 14

    Keys.onReturnPressed: if (enabled) clicked()
    Keys.onEnterPressed: if (enabled) clicked()

    contentItem: Label {
        text: btn.text
        font.pixelSize: 13
        font.weight: btn.highlighted ? Font.DemiBold : Font.Medium
        color: btn.highlighted
               ? theme.accentForeground
               : (btn.danger ? (theme.colors.red || "#f7768e") : theme.foreground)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    Rectangle {
        visible: btn.visualFocus
        anchors.fill: parent
        anchors.margins: -2
        radius: Math.min(7, theme.radius) + 2
        color: "transparent"
        border.width: 2
        border.color: theme.accent
    }
}
