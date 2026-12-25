import QtQuick
import QtQuick.Controls.Basic

TextField {
    id: field
    property string placeholder: ""
    implicitHeight: ui.u * 20
    leftPadding: ui.u * 5
    rightPadding: ui.u * 5
    font.family: game.iconFont
    font.pixelSize: ui.font
    color: theme.foreground
    selectionColor: theme.accent
    selectedTextColor: theme.accentForeground
    verticalAlignment: TextInput.AlignVCenter
    background: Rectangle {
        color: ui.surface
        border.color: field.activeFocus ? theme.accent : ui.line
        border.width: ui.u / 2
        radius: Math.min(4, theme.radius)
        Text {
            anchors.fill: parent
            anchors.leftMargin: ui.u * 5
            anchors.rightMargin: ui.u * 5
            verticalAlignment: Text.AlignVCenter
            visible: field.text === ""
            text: field.placeholder
            elide: Text.ElideRight
            font: field.font
            color: ui.faint
        }
    }
}
