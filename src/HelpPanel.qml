import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Panel {
    id: panel
    title: qsTr("How to play")

    Flickable {
        width: parent.width
        height: Math.min(grid.implicitHeight, win.height - ui.u * 60)
        contentHeight: grid.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }

        GridLayout {
            id: grid
            width: parent.width - ui.u * 6
            columns: 2
            rowSpacing: ui.u * 2
            columnSpacing: ui.u * 8

            Repeater {
                model: [
                    [qsTr("Click or touch"), qsTr("Place, with as many fingers as you like")],
                    [qsTr("Right button"), qsTr("Erase")],
                    [qsTr("Middle button"), qsTr("Pick up what is under the pointer")],
                    [qsTr("Shift and drag"), qsTr("Straight line, or a stronger tool")],
                    [qsTr("Wheel"), qsTr("Brush size") + "   + -"],
                    [qsTr("Hold a button"), qsTr("What an element does")],
                    ["Space", qsTr("Pause or carry on")],
                    [".", qsTr("One step")],
                    ["Ctrl+Z  Ctrl+Shift+Z", qsTr("Undo and redo")],
                    ["← →", qsTr("Next group of elements")],
                    ["E", qsTr("Find an element")],
                    ["I", qsTr("What the chosen element does")],
                    ["R", qsTr("Clear everything")],
                    [";", qsTr("Place over other things")],
                    ["1 2 3 4", qsTr("Normal, heat, plain and electric view")],
                    ["L  Ctrl+S", qsTr("Saved worlds and scenes")],
                    ["C", qsTr("Take a picture")],
                    ["S", qsTr("Settings")],
                    ["M", qsTr("Sound on or off")],
                    ["F", qsTr("Full screen")],
                    ["F1", qsTr("Hide or show the buttons")],
                    ["Q", qsTr("Quit")]
                ]
                delegate: Item {
                    required property var modelData
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    implicitHeight: Math.max(keys.implicitHeight, does.implicitHeight)
                    Text {
                        id: keys
                        width: parent.width * 0.38
                        anchors.left: parent.left
                        text: modelData[0]
                        wrapMode: Text.Wrap
                        font.family: game.iconFont
                        font.pixelSize: ui.font
                        color: theme.accent
                    }
                    Text {
                        id: does
                        anchors.left: keys.right
                        anchors.right: parent.right
                        text: modelData[1]
                        wrapMode: Text.Wrap
                        font.family: game.iconFont
                        font.pixelSize: ui.font
                        color: theme.foreground
                    }
                }
            }
        }
    }
}
