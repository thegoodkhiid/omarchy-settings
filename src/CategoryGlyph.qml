import QtQuick

// Crisp vector category badge modeled on macOS System Settings icons, tinted
// with the active Omarchy theme palette so it renders sharply without relying
// on external icon fonts.
Rectangle {
    id: badge
    property string iconName: "about"
    property color badgeColor: theme.accent
    property bool active: false

    implicitWidth: 28
    implicitHeight: 28
    radius: Math.min(7, Math.max(2, theme.radius))
    color: active ? badgeColor : Qt.alpha(badgeColor, theme.light ? 0.16 : 0.22)

    onIconNameChanged: canvas.requestPaint()
    onBadgeColorChanged: canvas.requestPaint()
    onActiveChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)
            var c = badge.badgeColor
            var lightBadge = (0.299 * c.r + 0.587 * c.g + 0.114 * c.b) > 0.55
            var stroke = badge.active ? (lightBadge ? "#000000" : "#ffffff") : badge.badgeColor
            ctx.strokeStyle = stroke
            ctx.fillStyle = stroke
            ctx.lineWidth = 1.7
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            var cx = width / 2
            var cy = height / 2

            if (badge.iconName === "network") {
                ctx.beginPath()
                ctx.arc(cx, cy + 5, 1.5, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.arc(cx, cy + 5, 5.2, Math.PI * 1.22, Math.PI * 1.78)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx, cy + 5, 9.0, Math.PI * 1.22, Math.PI * 1.78)
                ctx.stroke()
            } else if (badge.iconName === "bluetooth") {
                ctx.beginPath()
                ctx.moveTo(cx - 3.5, cy - 3.5)
                ctx.lineTo(cx + 3.5, cy + 3.5)
                ctx.lineTo(cx, cy + 7)
                ctx.lineTo(cx, cy - 7)
                ctx.lineTo(cx + 3.5, cy - 3.5)
                ctx.lineTo(cx - 3.5, cy + 3.5)
                ctx.stroke()
            } else if (badge.iconName === "sound") {
                ctx.beginPath()
                ctx.moveTo(cx - 6.5, cy - 2.5)
                ctx.lineTo(cx - 3.2, cy - 2.5)
                ctx.lineTo(cx + 0.5, cy - 6)
                ctx.lineTo(cx + 0.5, cy + 6)
                ctx.lineTo(cx - 3.2, cy + 2.5)
                ctx.lineTo(cx - 6.5, cy + 2.5)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx + 1.5, cy, 4.2, -0.75, 0.75)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx + 1.5, cy, 7.0, -0.7, 0.7)
                ctx.stroke()
            } else if (badge.iconName === "display") {
                ctx.strokeRect(cx - 7.5, cy - 6, 15, 9.5)
                ctx.beginPath()
                ctx.moveTo(cx, cy + 3.5)
                ctx.lineTo(cx, cy + 6.5)
                ctx.moveTo(cx - 4, cy + 6.5)
                ctx.lineTo(cx + 4, cy + 6.5)
                ctx.stroke()
            } else if (badge.iconName === "appearance") {
                ctx.beginPath()
                ctx.arc(cx, cy, 6.8, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx, cy, 6.8, -Math.PI / 2, Math.PI / 2)
                ctx.fill()
            } else if (badge.iconName === "shell") {
                ctx.strokeRect(cx - 7.5, cy - 6.5, 15, 13)
                ctx.beginPath()
                ctx.moveTo(cx - 7.5, cy - 2.5)
                ctx.lineTo(cx + 7.5, cy - 2.5)
                ctx.moveTo(cx - 3.5, cy + 4)
                ctx.lineTo(cx + 3.5, cy + 4)
                ctx.stroke()
            } else if (badge.iconName === "notifications") {
                ctx.beginPath()
                ctx.arc(cx, cy - 1.5, 4.8, Math.PI, 0)
                ctx.lineTo(cx + 6.2, cy + 4)
                ctx.lineTo(cx - 6.2, cy + 4)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx, cy + 6.2, 1.4, 0, Math.PI * 2)
                ctx.fill()
            } else if (badge.iconName === "power") {
                ctx.beginPath()
                ctx.moveTo(cx + 1, cy - 7)
                ctx.lineTo(cx - 4.5, cy + 0.5)
                ctx.lineTo(cx + 0.5, cy + 0.5)
                ctx.lineTo(cx - 1, cy + 7)
                ctx.lineTo(cx + 4.5, cy - 0.5)
                ctx.lineTo(cx - 0.5, cy - 0.5)
                ctx.closePath()
                ctx.stroke()
            } else if (badge.iconName === "input") {
                ctx.strokeRect(cx - 7.5, cy - 4.5, 15, 9)
                for (let x = -4.5; x <= 4.5; x += 3) {
                    ctx.beginPath()
                    ctx.moveTo(cx + x, cy - 1.5)
                    ctx.lineTo(cx + x + 0.8, cy - 1.5)
                    ctx.stroke()
                }
                ctx.beginPath()
                ctx.moveTo(cx - 3.5, cy + 1.8)
                ctx.lineTo(cx + 3.5, cy + 1.8)
                ctx.stroke()
            } else if (badge.iconName === "language") {
                ctx.beginPath()
                ctx.arc(cx, cy, 7, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(cx - 7, cy)
                ctx.lineTo(cx + 7, cy)
                ctx.moveTo(cx, cy - 7)
                ctx.lineTo(cx, cy + 7)
                ctx.stroke()
                ctx.beginPath()
                ctx.ellipse(cx - 3.5, cy - 7, 7, 14)
                ctx.stroke()
            } else if (badge.iconName === "defaults" || badge.iconName === "apps") {
                ctx.strokeRect(cx - 6.5, cy - 6.5, 5.2, 5.2)
                ctx.strokeRect(cx + 1.3, cy - 6.5, 5.2, 5.2)
                ctx.strokeRect(cx - 6.5, cy + 1.3, 5.2, 5.2)
                ctx.strokeRect(cx + 1.3, cy + 1.3, 5.2, 5.2)
            } else if (badge.iconName === "users") {
                ctx.beginPath()
                ctx.arc(cx, cy - 3.2, 3.3, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx, cy + 8.5, 6.8, Math.PI * 1.18, Math.PI * 1.82)
                ctx.stroke()
            } else if (badge.iconName === "windows") {
                ctx.strokeRect(cx - 7, cy - 6.5, 9.5, 8.5)
                ctx.strokeRect(cx - 2.5, cy - 2, 9.5, 8.5)
            } else if (badge.iconName === "storage") {
                ctx.strokeRect(cx - 7, cy - 5.5, 14, 11)
                ctx.beginPath()
                ctx.moveTo(cx - 7, cy + 1.5)
                ctx.lineTo(cx + 7, cy + 1.5)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx + 3.8, cy + 3.5, 1.0, 0, Math.PI * 2)
                ctx.fill()
            } else {
                // about: info circle
                ctx.beginPath()
                ctx.arc(cx, cy, 7, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(cx, cy - 3.2, 1.0, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.moveTo(cx, cy - 0.5)
                ctx.lineTo(cx, cy + 4)
                ctx.stroke()
            }
        }
    }
}
