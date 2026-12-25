import QtQuick

// An element's button is a patch of the element itself.
Item {
    id: button

    required property var modelData
    readonly property bool chosen: game.element === modelData.key

    implicitWidth: Math.max(ui.u * 30, label.implicitWidth + ui.u * 14)
    implicitHeight: ui.u * 20

    Accessible.role: Accessible.Button
    Accessible.name: modelData.name
    Accessible.onPressAction: game.element = modelData.key

    Rectangle {
        anchors.fill: parent
        anchors.margins: ui.u / 2
        radius: Math.min(4, theme.radius)
        color: button.chosen ? theme.accent : over.hovered ? theme.foreground : ui.line

        Image {
            readonly property int cell: ui.u * 2
            anchors.fill: parent
            anchors.margins: button.chosen ? ui.u * 1.5 : ui.u / 2
            source: "image://element/" + button.modelData.key
            sourceSize: Qt.size(Math.max(4, Math.round(width / cell)), Math.max(4, Math.round(height / cell)))
            fillMode: Image.Stretch
            smooth: false
        }
        Text {
            id: label
            anchors.centerIn: parent
            text: button.modelData.name
            font.family: game.iconFont
            font.pixelSize: ui.font
            color: button.modelData.bright ? "#17130f" : "#ffffff"
            style: Text.Outline
            styleColor: button.modelData.bright ? "#70ffffff" : "#a0000000"
        }
    }
    HoverHandler { id: over }
    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: game.element = button.modelData.key
        onLongPressed: win.look(button.modelData.key)
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: win.look(button.modelData.key)
    }
}
