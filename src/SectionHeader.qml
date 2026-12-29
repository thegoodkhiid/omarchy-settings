import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Label {
    Layout.fillWidth: true
    Layout.topMargin: 10
    Layout.bottomMargin: 4
    Layout.leftMargin: 4
    font.pixelSize: 12
    font.weight: Font.DemiBold
    font.letterSpacing: 0.5
    color: theme.colors.muted || Qt.alpha(theme.foreground, 0.65)
    horizontalAlignment: Text.AlignLeft
    elide: Text.ElideRight
}
