import QtQuick
import QtQuick.Controls.Material

// A few words over whatever the mouse rests on.
ToolTip {
    id: hint
    property bool shown: false
    visible: shown && text !== ""
    delay: 450
    padding: ui.u * 4
    contentItem: Text {
        text: hint.text
        font.family: game.iconFont
        font.pixelSize: ui.font
        color: theme.foreground
    }
    background: Rectangle {
        color: ui.raised
        border.color: ui.line
        border.width: ui.u / 2
        radius: Math.min(4, theme.radius)
    }
}
