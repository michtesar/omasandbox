import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Omasandbox 1.0

ApplicationWindow {
    id: win
    width: 1280
    height: 860
    minimumWidth: 480
    minimumHeight: 420
    visible: true
    title: "Omasandbox"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property int category: 0
    property bool bare: false // just the sand, no buttons
    readonly property bool busy: searchPanel.opened || savesPanel.opened || settingsPanel.opened || infoPanel.opened || helpPanel.opened

    // A pixel of the interface is a whole number of real ones, so the pixel
    // font stays sharp on scaled displays too.
    Binding { target: ui; property: "u"; value: Math.max(1, Math.round(2 * Screen.devicePixelRatio)) / Screen.devicePixelRatio }
    Binding { target: ui; property: "font"; value: Math.round(ui.u * 12) }
    Binding { target: ui; property: "surface"; value: theme.light ? Qt.darker(theme.background, 1.06) : Qt.lighter(theme.background, 1.25) }
    Binding { target: ui; property: "raised"; value: theme.light ? Qt.darker(theme.background, 1.14) : Qt.lighter(theme.background, 1.7) }
    Binding { target: ui; property: "line"; value: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.28)) }
    Binding { target: ui; property: "faint"; value: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.65)) }

    readonly property color backdrop: settings.backdrop === "black" ? "#000000"
        : settings.backdrop === "day" ? "#79b4dc"
        : theme.light ? Qt.darker(theme.background, 1.04) : Qt.darker(theme.background, 1.7)
    onBackdropChanged: game.setBackdrop(backdrop)
    Component.onCompleted: game.setBackdrop(backdrop)

    function look(key) {
        infoPanel.key = key
        infoPanel.open()
    }
    function turn(by) {
        const count = game.categories.length
        category = (category + by + count) % count
        game.sound("tap")
    }
    function say(message) {
        toast.text = message
        toast.opacity = 1
        toastTimer.restart()
    }

    component Key: Shortcut { enabled: !win.busy }
    Key { sequences: ["Space", "P"]; onActivated: game.paused = !game.paused }
    Key { sequences: [".", ">"]; onActivated: game.step() }
    Key { sequences: ["+", "=", "]"]; onActivated: game.brush += 2 }
    Key { sequences: ["-", "["]; onActivated: game.brush -= 2 }
    Key { sequence: "Left"; onActivated: win.turn(-1) }
    Key { sequence: "Right"; onActivated: win.turn(1) }
    Key { sequences: [StandardKey.Undo]; onActivated: game.undo() }
    Key { sequences: ["Ctrl+Shift+Z", "Ctrl+Y"]; onActivated: game.redo() }
    Key { sequence: "E"; onActivated: searchPanel.open() }
    Key { sequences: ["I", "/"]; onActivated: win.look(game.element) }
    Key { sequence: "R"; onActivated: game.clear() }
    Key { sequence: ";"; onActivated: game.replace = !game.replace }
    Key { sequence: "1"; onActivated: game.view = 0 }
    Key { sequence: "2"; onActivated: game.view = 1 }
    Key { sequence: "3"; onActivated: game.view = 2 }
    Key { sequence: "4"; onActivated: game.view = 3 }
    Key { sequence: "L"; onActivated: savesPanel.open() }
    Key { sequence: "Ctrl+S"; onActivated: savesPanel.open() }
    Key { sequences: ["C", "F2"]; onActivated: game.capture() }
    Key { sequences: ["S", "\\"]; onActivated: settingsPanel.open() }
    Key { sequence: "M"; onActivated: win.mute() }
    Key { sequences: ["F", "F11"]; onActivated: win.visibility = win.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen }
    Key { sequence: "F1"; onActivated: win.bare = !win.bare }
    Key { sequence: "Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut {
        sequence: "?"
        enabled: !win.busy || helpPanel.opened
        onActivated: helpPanel.opened ? helpPanel.close() : helpPanel.open()
    }

    property real quietEffects: 0.8
    property real quietAmbience: 0.6
    readonly property bool muted: settings.effects === 0 && settings.ambience === 0
    function mute() {
        if (muted) {
            settings.effects = quietEffects
            settings.ambience = quietAmbience
            game.sound("on")
        } else {
            quietEffects = settings.effects
            quietAmbience = settings.ambience
            settings.effects = 0
            settings.ambience = 0
        }
    }

    onClosing: game.keep()

    Connections {
        target: game
        function onLookedUp(key) { win.look(key) }
        function onSaid(message) { win.say(message) }
        function onBoom(radius) {
            if (!settings.shake)
                return
            shake.reach = Math.min(10, radius / 4) * ui.u / 2
            shake.restart()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            Canvas {
                id: canvas
                objectName: "canvas"
                game: theGame
                width: parent.width
                height: parent.height
                focus: true

                SequentialAnimation {
                    id: shake
                    property real reach: 0
                    NumberAnimation { target: canvas; property: "y"; to: shake.reach; duration: 35 }
                    NumberAnimation { target: canvas; property: "x"; to: -shake.reach * 0.6; duration: 45 }
                    NumberAnimation { target: canvas; property: "y"; to: -shake.reach * 0.5; duration: 50 }
                    NumberAnimation { target: canvas; property: "x"; to: 0; duration: 60 }
                    NumberAnimation { target: canvas; property: "y"; to: 0; duration: 80 }
                }

                // The brush, outlined in dark and light so it shows on anything.
                Rectangle {
                    visible: canvas.hovering
                    x: canvas.brushRect.x
                    y: canvas.brushRect.y
                    width: canvas.brushRect.width
                    height: canvas.brushRect.height
                    color: "transparent"
                    border.color: "#90000000"
                    border.width: 2
                    Rectangle {
                        anchors.fill: parent
                        color: "transparent"
                        border.color: "#e0ffffff"
                        border.width: 1
                    }
                }
                Rectangle {
                    visible: canvas.lining
                    readonly property real dx: canvas.brushRect.x + canvas.brushRect.width / 2 - canvas.lineStart.x
                    readonly property real dy: canvas.brushRect.y + canvas.brushRect.height / 2 - canvas.lineStart.y
                    x: canvas.lineStart.x
                    y: canvas.lineStart.y - 1
                    width: Math.hypot(dx, dy)
                    height: 2
                    transformOrigin: Item.Left
                    rotation: Math.atan2(dy, dx) * 180 / Math.PI
                    color: "#e0ffffff"
                }
            }

            Text {
                id: status
                objectName: "status"
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: ui.u * 5
                visible: !win.bare
                text: game.hover !== "" ? game.hover : qsTr("%Ln pixels", "", game.pixels)
                font.family: game.iconFont
                font.pixelSize: ui.font
                color: "#ffffff"
                style: Text.Outline
                styleColor: "#c0000000"
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.margins: ui.u * 5
                visible: game.paused && !win.bare
                text: qsTr("Paused")
                font.family: game.iconFont
                font.pixelSize: ui.font
                color: theme.accent
                style: Text.Outline
                styleColor: "#c0000000"
            }
            Rectangle {
                id: toast
                property alias text: toastText.text
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: ui.u * 8
                width: Math.min(parent.width - ui.u * 16, toastText.implicitWidth + ui.u * 14)
                height: toastText.implicitHeight + ui.u * 8
                color: ui.raised
                border.color: ui.line
                border.width: ui.u / 2
                radius: Math.min(4, theme.radius)
                opacity: 0
                visible: opacity > 0
                Behavior on opacity { NumberAnimation { duration: 140 } }
                Timer { id: toastTimer; interval: 3200; onTriggered: toast.opacity = 0 }
                Text {
                    id: toastText
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, win.width - ui.u * 30)
                    elide: Text.ElideMiddle
                    font.family: game.iconFont
                    font.pixelSize: ui.font
                    color: theme.foreground
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: ui.u
            color: ui.line
            visible: !win.bare
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: ui.u * 3
            spacing: ui.u * 2
            visible: !win.bare

            // The buttons for running things, in two rows when there is no
            // room for one.
            Item {
                id: bar
                readonly property bool roomy: width > running.width + brushes.width + panels.width + ui.u * 12
                Layout.fillWidth: true
                Layout.preferredHeight: roomy ? ui.u * 20 : ui.u * 42
                Row {
                    id: running
                    anchors.left: parent.left
                    spacing: ui.u * 2
                    PixelButton { objectName: "pause"; icon: game.paused ? "play" : "pause"; on: game.paused; hint: qsTr("Pause or carry on"); quiet: true; onClicked: game.paused = !game.paused }
                    PixelButton { icon: "step"; hint: qsTr("One step"); onClicked: game.step() }
                    PixelButton { icon: "undo"; hint: qsTr("Undo"); enabled: game.canUndo; quiet: true; onClicked: game.undo() }
                    PixelButton { icon: "redo"; hint: qsTr("Redo"); enabled: game.canRedo; quiet: true; onClicked: game.redo() }
                    PixelButton { icon: "trash"; hint: qsTr("Clear everything"); quiet: true; onClicked: game.clear() }
                }
                Row {
                    id: brushes
                    // In the middle, as far as its neighbours allow.
                    readonly property real before: (win.rightToLeft ? panels.width : running.width) + ui.u * 6
                    readonly property real after: parent.width - width - (win.rightToLeft ? running.width : panels.width) - ui.u * 6
                    x: bar.roomy ? Math.round(Math.max(before, Math.min((parent.width - width) / 2, after))) : win.rightToLeft ? 0 : parent.width - width
                    spacing: ui.u * 2
                    PixelButton { text: "-"; hint: qsTr("Smaller brush"); onClicked: game.brush -= 2 }
                    Text {
                        width: ui.u * 18
                        height: parent.height
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        text: translator.language ? game.brush.toLocaleString(Qt.locale(), "f", 0) : ""
                        font.family: game.iconFont
                        font.pixelSize: ui.font
                        color: theme.foreground
                    }
                    PixelButton { text: "+"; hint: qsTr("Bigger brush"); onClicked: game.brush += 2 }
                    PixelButton { icon: "shift"; on: game.intense; hint: qsTr("Stronger tools"); onClicked: game.intense = !game.intense }
                    PixelButton { icon: "replace"; on: game.replace; hint: qsTr("Place over other things"); quiet: true; onClicked: game.replace = !game.replace }
                }
                Row {
                    id: panels
                    anchors.right: parent.right
                    y: bar.roomy ? 0 : ui.u * 22
                    spacing: ui.u * 2
                    PixelButton { icon: "search"; hint: qsTr("Find an element"); quiet: true; onClicked: searchPanel.open() }
                    PixelButton { icon: "eye"; on: game.view !== 0; hint: qsTr("Normal, heat, plain and electric view"); quiet: true; onClicked: game.view = (game.view + 1) % 4 }
                    PixelButton { icon: "camera"; hint: qsTr("Take a picture"); quiet: true; onClicked: game.capture() }
                    PixelButton { icon: "save"; hint: qsTr("Saved worlds and scenes"); quiet: true; onClicked: savesPanel.open() }
                    PixelButton { icon: win.muted ? "mute" : "sound"; hint: qsTr("Sound on or off"); quiet: true; onClicked: win.mute() }
                    PixelButton { icon: "gear"; hint: qsTr("Settings"); quiet: true; onClicked: settingsPanel.open() }
                    PixelButton { icon: "help"; hint: qsTr("How to play"); quiet: true; onClicked: helpPanel.open() }
                }
            }

            // The tools, and the colours when there is something to paint with.
            Flickable {
                Layout.fillWidth: true
                Layout.preferredHeight: ui.u * 20
                contentWidth: toolRow.implicitWidth
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                Row {
                    id: toolRow
                    spacing: ui.u
                    Repeater { model: game.tools; delegate: ElementButton { } }
                    Repeater {
                        model: game.element === "paint" ? ["#f25a5a", "#f29a4a", "#f2d94a", "#6ad85a", "#4ad8d0", "#4a8af2", "#9a5af2", "#f25ac0", "#f4f0e8", "#8a8a90", "#101014"] : []
                        delegate: Rectangle {
                            required property string modelData
                            width: ui.u * 16
                            height: ui.u * 20
                            color: modelData
                            border.width: game.paint === modelData ? ui.u * 1.5 : ui.u / 2
                            border.color: game.paint === modelData ? theme.accent : ui.line
                            TapHandler { onTapped: { game.paint = modelData; game.sound("tap") } }
                        }
                    }
                }
            }

            // The groups.
            Flickable {
                id: tabs
                Layout.fillWidth: true
                Layout.preferredHeight: ui.u * 18
                contentWidth: tabRow.implicitWidth
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                Row {
                    id: tabRow
                    Repeater {
                        model: game.categories
                        delegate: Item {
                            id: tab
                            required property var modelData
                            required property int index
                            readonly property bool chosen: win.category === index
                            onChosenChanged: if (chosen) {
                                if (x < tabs.contentX) tabs.contentX = x
                                else if (x + width > tabs.contentX + tabs.width) tabs.contentX = x + width - tabs.width
                            }
                            width: tabName.implicitWidth + ui.u * 12
                            height: ui.u * 18
                            Accessible.role: Accessible.PageTab
                            Accessible.name: modelData.name
                            Text {
                                id: tabName
                                anchors.centerIn: parent
                                text: tab.modelData.name
                                font.family: game.iconFont
                                font.pixelSize: ui.font
                                color: tab.chosen ? theme.accent : tabOver.hovered ? theme.foreground : ui.faint
                            }
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: ui.u
                                color: tab.chosen ? theme.accent : ui.line
                            }
                            HoverHandler { id: tabOver }
                            TapHandler { onTapped: { win.category = tab.index; game.sound("tap") } }
                        }
                    }
                }
            }

            // The elements of the chosen group.
            Flickable {
                id: shelf
                objectName: "shelf"
                readonly property var group: game.categories[win.category]
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(ui.u * 20 * 4 + ui.u * 6, win.height * 0.3)
                contentHeight: flow.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                onGroupChanged: contentY = 0
                ScrollBar.vertical: ScrollBar { }
                Flow {
                    id: flow
                    width: parent.width - ui.u * 5
                    spacing: ui.u
                    Repeater {
                        model: shelf.group ? game.elementsIn(shelf.group.key) : []
                        delegate: ElementButton { }
                    }
                }
            }
        }
    }

    SearchPanel { id: searchPanel; objectName: "searchPanel" }
    SavesPanel { id: savesPanel; objectName: "savesPanel" }
    SettingsPanel { id: settingsPanel; objectName: "settingsPanel" }
    InfoPanel { id: infoPanel; objectName: "infoPanel" }
    HelpPanel { id: helpPanel; objectName: "helpPanel" }

    // A world dropped on the window is opened.
    DropArea {
        anchors.fill: parent
        onDropped: drop => { if (drop.hasUrls) game.load(drop.urls[0].toString()) }
    }
}
