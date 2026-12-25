import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Panel {
    id: panel
    title: qsTr("Saved worlds")
    readonly property bool typing: opened && field.activeFocus
    onOpened: { field.text = ""; field.forceActiveFocus() }

    function keep() {
        if (game.save(field.text))
            field.text = ""
    }

    ColumnLayout {
        width: parent.width
        spacing: ui.u * 6

        RowLayout {
            Layout.fillWidth: true
            spacing: ui.u * 4
            PixelField {
                id: field
                Layout.fillWidth: true
                placeholder: qsTr("Name for this world")
                onAccepted: panel.keep()
            }
            PixelButton { text: qsTr("Save"); on: true; quiet: true; onClicked: panel.keep() }
        }

        Text {
            Layout.fillWidth: true
            visible: grid.count === 0
            wrapMode: Text.Wrap
            text: qsTr("Nothing saved yet. A saved world is a picture, so you can send it to someone and they can open it.")
            font.family: game.iconFont
            font.pixelSize: ui.font
            color: ui.faint
        }

        GridView {
            id: grid
            objectName: "saves"
            Layout.fillWidth: true
            Layout.preferredHeight: count === 0 ? 0 : Math.min(contentHeight, win.height * 0.42)
            visible: count > 0
            clip: true
            cellWidth: width / Math.max(1, Math.floor(width / (ui.u * 100)))
            cellHeight: ui.u * 74
            model: game.saves
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            delegate: Item {
                id: slot
                required property var modelData
                width: grid.cellWidth
                height: grid.cellHeight
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: ui.u * 2
                    color: ui.surface
                    border.color: over.hovered ? theme.accent : ui.line
                    border.width: ui.u / 2
                    Image {
                        anchors.fill: parent
                        anchors.margins: ui.u
                        anchors.bottomMargin: ui.u * 16
                        source: slot.modelData.image
                        fillMode: Image.PreserveAspectCrop
                        verticalAlignment: Image.AlignBottom
                        smooth: false
                        asynchronous: true
                    }
                    HoverHandler { id: over }
                    TapHandler { onTapped: if (game.load(slot.modelData.path)) panel.close() }
                    Text {
                        anchors.left: parent.left
                        anchors.right: bin.left
                        anchors.bottom: parent.bottom
                        anchors.leftMargin: ui.u * 4
                        height: ui.u * 16
                        verticalAlignment: Text.AlignVCenter
                        text: slot.modelData.name
                        elide: Text.ElideRight
                        font.family: game.iconFont
                        font.pixelSize: ui.font
                        color: theme.foreground
                    }
                    PixelButton {
                        id: bin
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        implicitWidth: ui.u * 16
                        implicitHeight: ui.u * 16
                        icon: "trash"
                        quiet: true
                        hint: qsTr("Move to the trash")
                        onClicked: game.removeSave(slot.modelData.path)
                    }
                }
            }
        }

        Text {
            text: qsTr("Scenes to play with")
            font.family: game.iconFont
            font.pixelSize: ui.font
            color: theme.accent
        }
        Flow {
            Layout.fillWidth: true
            spacing: ui.u * 3
            Repeater {
                model: game.scenes
                delegate: PixelButton {
                    required property var modelData
                    text: modelData.name
                    quiet: true
                    onClicked: if (game.openScene(modelData.key)) panel.close()
                }
            }
        }
    }
}
