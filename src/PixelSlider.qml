import QtQuick
import QtQuick.Controls.Material

Slider {
    id: slider

    property string key: ""

    implicitHeight: ui.u * 16
    value: settings[key]
    onMoved: settings[key] = value
    onPressedChanged: if (!pressed) game.sound("tap")

    background: Rectangle {
        x: slider.leftPadding
        y: (slider.height - height) / 2
        width: slider.availableWidth
        height: ui.u * 3
        color: ui.surface
        border.color: ui.line
        border.width: ui.u / 2
        Rectangle {
            height: parent.height
            x: slider.mirrored ? parent.width - width : 0
            width: slider.position * parent.width
            color: theme.accent
        }
    }
    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: (slider.height - height) / 2
        width: ui.u * 7
        height: ui.u * 13
        radius: Math.min(4, theme.radius)
        color: slider.pressed ? theme.accent : theme.foreground
    }
}
