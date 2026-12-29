import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Circular user profile avatar: renders the user's real ~/.face picture via
// AvatarImageProvider when available, or a clean theme-tinted monogram otherwise.
Item {
    id: avatar
    property string displayName: ""
    property url avatarUrl: ""
    property bool hasAvatar: false
    property int diameter: 40
    property bool accentRing: false

    Layout.preferredWidth: diameter
    Layout.preferredHeight: diameter
    implicitWidth: diameter
    implicitHeight: diameter

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: theme.accent
        border.width: avatar.accentRing ? 2 : 1
        border.color: avatar.accentRing
                      ? Qt.alpha(theme.accent, 0.55)
                      : (theme.light ? Qt.rgba(0, 0, 0, 0.10) : Qt.rgba(1, 1, 1, 0.12))

        Label {
            anchors.centerIn: parent
            visible: !(avatar.hasAvatar && img.status === Image.Ready)
            text: avatar.displayName !== "" ? avatar.displayName.charAt(0).toUpperCase() : "O"
            font.pixelSize: Math.max(13, Math.round(avatar.diameter * 0.42))
            font.weight: Font.Bold
            color: theme.accentForeground
        }

        Image {
            id: img
            anchors.fill: parent
            anchors.margins: avatar.accentRing ? 2 : 0
            visible: avatar.hasAvatar && status === Image.Ready
            source: avatar.hasAvatar ? avatar.avatarUrl : ""
            sourceSize.width: avatar.diameter * 2
            sourceSize.height: avatar.diameter * 2
            asynchronous: true
            smooth: true
            cache: false
        }
    }
}
