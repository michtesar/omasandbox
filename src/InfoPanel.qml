import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Panel {
    id: panel
    property string key: ""
    readonly property var about: translator.language && key !== "" ? game.describe(key) : ({})
    title: about.name || ""

    Flickable {
        width: parent.width
        height: Math.min(column.implicitHeight, win.height - ui.u * 60)
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }

        ColumnLayout {
            id: column
            width: parent.width - ui.u * 6
            spacing: ui.u * 3

            Image {
                Layout.fillWidth: true
                Layout.preferredHeight: ui.u * 32
                visible: panel.key !== ""
                source: panel.key !== "" ? "image://element/" + panel.key : ""
                sourceSize: Qt.size(Math.max(4, Math.round(width / (ui.u * 4))), 8)
                smooth: false
            }
            Repeater {
                model: panel.about.facts || []
                delegate: Text {
                    required property string modelData
                    Layout.fillWidth: true
                    text: modelData
                    wrapMode: Text.Wrap
                    font.family: game.iconFont
                    font.pixelSize: ui.font
                    color: theme.foreground
                }
            }
            Text {
                Layout.topMargin: ui.u * 5
                visible: (panel.about.reactions || []).length > 0
                text: qsTr("What it does to others")
                font.family: game.iconFont
                font.pixelSize: ui.font
                color: theme.accent
            }
            Repeater {
                model: panel.about.reactions || []
                delegate: Text {
                    required property string modelData
                    Layout.fillWidth: true
                    text: modelData
                    wrapMode: Text.Wrap
                    font.family: game.iconFont
                    font.pixelSize: ui.font
                    color: theme.foreground
                }
            }
            PixelButton {
                Layout.topMargin: ui.u * 5
                text: qsTr("Use this one")
                on: true
                onClicked: { game.element = panel.key; panel.close() }
            }
        }
    }
}
