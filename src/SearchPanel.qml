import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Panel {
    id: panel
    title: qsTr("Find an element")
    readonly property bool typing: opened
    onOpened: { field.text = ""; field.forceActiveFocus() }

    readonly property var found: translator.language ? game.search(field.text) : []
    function choose(key) {
        game.element = key
        panel.close()
    }

    ColumnLayout {
        width: parent.width
        spacing: ui.u * 6
        PixelField {
            id: field
            objectName: "searchField"
            Layout.fillWidth: true
            placeholder: qsTr("Water, gold, frog…")
            onAccepted: if (panel.found.length) panel.choose(panel.found[0].key)
        }
        Flickable {
            Layout.fillWidth: true
            Layout.preferredHeight: win.height * 0.5
            contentHeight: flow.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            Flow {
                id: flow
                width: parent.width - ui.u * 6
                spacing: ui.u
                Repeater {
                    model: panel.found.slice(0, 80)
                    delegate: ElementButton {
                        id: hit
                        // Choosing here also closes the panel.
                        TapHandler { onTapped: panel.choose(hit.modelData.key) }
                    }
                }
            }
            Text {
                visible: panel.found.length === 0
                text: qsTr("There is nothing like that here.")
                font.family: game.iconFont
                font.pixelSize: ui.font
                color: ui.faint
            }
        }
    }
}
