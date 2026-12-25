import QtQuick

// A square-cornered button that sinks a pixel when pressed. Shows an icon
// from the pixel font, or words.
Item {
    id: button

    property string icon: ""
    property string text: ""
    property string hint: ""
    property bool on: false
    property bool quiet: false // no sound of its own, the action has one
    signal clicked()

    implicitWidth: Math.max(ui.u * 22, label.implicitWidth + ui.u * (icon ? 10 : 14))
    implicitHeight: ui.u * 20
    opacity: enabled ? 1 : 0.35

    Accessible.role: Accessible.Button
    Accessible.name: hint || text
    Accessible.onPressAction: button.clicked()

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: tap.pressed ? ui.u : 0
        anchors.bottomMargin: tap.pressed ? 0 : ui.u
        radius: Math.min(4, theme.radius)
        color: button.on ? theme.accent : over.hovered ? ui.raised : ui.surface
        border.width: ui.u / 2
        border.color: button.on ? theme.accent : ui.line

        Text {
            id: label
            anchors.centerIn: parent
            text: button.icon ? game.icons[button.icon] : button.text
            font.family: game.iconFont
            font.pixelSize: ui.font
            color: button.on ? theme.accentForeground : theme.foreground
        }
    }

    HoverHandler { id: over }
    TapHandler {
        id: tap
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: {
            if (!button.quiet)
                game.sound("tap")
            button.clicked()
        }
    }
    Hint { text: button.hint; shown: over.hovered && !tap.pressed }
}
