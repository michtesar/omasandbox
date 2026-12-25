import QtQuick
import QtQuick.Controls.Material

// What every dialog is made of: a title, a way out and room for the rest.
Popup {
    id: panel

    property string title: ""
    default property alias content: body.data

    readonly property int room: Math.min(ui.u * 330, win.width - ui.u * 16)

    anchors.centerIn: Overlay.overlay
    width: room
    height: Math.min(implicitHeight, win.height - ui.u * 16)
    modal: true
    focus: true
    padding: 0
    onOpened: game.sound("open")
    onClosed: { game.sound("close"); canvas.forceActiveFocus() }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 90 } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 70 } }
    Overlay.modal: Rectangle { color: "#90000000" }

    background: Rectangle {
        color: theme.background
        border.color: ui.line
        border.width: ui.u
        radius: theme.radius
    }

    contentItem: Item {
        implicitHeight: header.height + body.implicitHeight + ui.u * 14
        // A popup is not an Item and doesn't inherit the window's mirroring.
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        Item {
            id: header
            width: parent.width
            height: ui.u * 26
            Text {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: ui.u * 8
                anchors.right: closer.left
                text: panel.title
                elide: Text.ElideRight
                font.family: game.iconFont
                font.pixelSize: ui.font * 1.5
                color: theme.accent
            }
            PixelButton {
                id: closer
                anchors.right: parent.right
                anchors.rightMargin: ui.u * 4
                anchors.verticalCenter: parent.verticalCenter
                icon: "close"
                hint: qsTr("Close")
                quiet: true
                onClicked: panel.close()
            }
        }
        Item {
            id: body
            implicitHeight: childrenRect.height
            anchors.top: header.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: ui.u * 8
            anchors.rightMargin: ui.u * 8
            anchors.bottomMargin: ui.u * 8
        }
    }
}
