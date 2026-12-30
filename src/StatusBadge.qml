import QtQuick
import QtQuick.Controls

// Compact rounded semantic status pill.
Rectangle {
    id: badge
    property string text: ""
    property string tone: "muted" // "accent" | "success" | "danger" | "info" | "muted"
    property bool small: false

    readonly property color fgColor: {
        if (tone === "accent") return theme.accent
        if (tone === "success") return theme.colors.green || theme.accent
        if (tone === "danger") return theme.colors.red || "#f7768e"
        if (tone === "info") return theme.colors.blue || theme.accent
        if (tone === "cyan") return theme.colors.cyan || theme.accent
        if (tone === "magenta") return theme.colors.magenta || theme.accent
        return theme.colors.muted
    }

    implicitWidth: lbl.implicitWidth + (small ? 12 : 16)
    implicitHeight: small ? 20 : 24
    radius: Math.min(4, theme.radius)
    color: tone === "muted"
           ? Qt.alpha(theme.foreground, 0.08)
           : Qt.alpha(fgColor, 0.18)

    Label {
        id: lbl
        anchors.centerIn: parent
        text: badge.text
        font.pixelSize: badge.small ? 10 : 11
        font.weight: Font.DemiBold
        color: badge.fgColor
    }
}
