import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// Button that follows theme.radius and ensures legible text on any accent.
Button {
    id: btn
    property bool danger: false

    Material.roundedScale: theme.radius
    focusPolicy: Qt.NoFocus
    implicitHeight: 34
    topPadding: 0
    bottomPadding: 0
    leftPadding: 14
    rightPadding: 14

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
}
