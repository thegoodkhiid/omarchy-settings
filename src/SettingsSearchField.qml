import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Unified search box with theme-reactive vector icon and clear button.
Rectangle {
    id: root
    property alias text: input.text
    property string placeholderText: ""
    property string inputObjectName: ""
    readonly property bool inputActiveFocus: input.activeFocus
    signal accepted()

    function forceInputFocus() {
        input.forceActiveFocus()
        input.selectAll()
    }
    function startTyping(text) {
        input.forceActiveFocus()
        input.text = text
        input.cursorPosition = input.text.length
    }
    function clearInputFocus() { input.focus = false }
    function clear() {
        input.text = ""
        input.focus = false
    }

    Layout.fillWidth: true
    implicitHeight: 34
    radius: Math.min(7, theme.radius)
    color: theme.light ? Qt.rgba(1, 1, 1, 0.85) : Qt.rgba(1, 1, 1, 0.065)
    border.width: 1
    border.color: input.activeFocus
                  ? theme.accent
                  : (theme.light ? Qt.rgba(0, 0, 0, 0.10) : Qt.rgba(1, 1, 1, 0.09))

    Behavior on border.color { ColorAnimation { duration: 110 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 8
        spacing: 8

        Canvas {
            id: iconCanvas
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            antialiasing: true
            Connections {
                target: theme
                function onChanged() { iconCanvas.requestPaint() }
            }
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.strokeStyle = theme.colors.muted
                ctx.lineWidth = 1.6
                ctx.lineCap = "round"
                ctx.beginPath()
                ctx.arc(6, 6, 4.3, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(9.3, 9.3)
                ctx.lineTo(12.8, 12.8)
                ctx.stroke()
            }
        }

        TextInput {
            id: input
            objectName: root.inputObjectName
            Layout.fillWidth: true
            color: theme.foreground
            selectionColor: theme.accent
            selectedTextColor: theme.accentForeground
            font.pixelSize: 13
            clip: true
            verticalAlignment: TextInput.AlignVCenter
            onAccepted: root.accepted()

            Label {
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                text: root.placeholderText
                font.pixelSize: 13
                color: theme.colors.muted
                visible: input.text === ""
                elide: Text.ElideRight
            }
        }

        Label {
            visible: input.text !== ""
            text: "×"
            font.pixelSize: 16
            color: theme.colors.muted

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.clear()
            }
        }
    }
}
