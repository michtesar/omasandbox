import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Panel {
    id: panel
    title: qsTr("Settings")

    component Heading: Text {
        Layout.columnSpan: 2
        Layout.topMargin: ui.u * 5
        font.family: game.iconFont
        font.pixelSize: ui.font
        color: theme.accent
    }
    component Name: Text {
        Layout.fillWidth: true
        Layout.minimumWidth: ui.u * 90
        wrapMode: Text.Wrap
        font.family: game.iconFont
        font.pixelSize: ui.font
        color: theme.foreground
    }
    component Amount: RowLayout {
        id: amount
        property alias key: slider.key
        property alias from: slider.from
        property alias to: slider.to
        property alias step: slider.stepSize
        property string shown: ""
        Layout.preferredWidth: panel.room * 0.52
        PixelSlider { id: slider; Layout.fillWidth: true }
        Text {
            Layout.preferredWidth: ui.u * 32
            horizontalAlignment: Text.AlignRight
            text: amount.shown
            font.family: game.iconFont
            font.pixelSize: ui.font
            color: theme.foreground
        }
    }

    // Rebuilt when the language changes, like every binding that formats a number.
    function percent(value) { return translator.language ? Math.round(value * 100).toLocaleString(Qt.locale(), "f", 0) + " %" : "" }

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
            rowSpacing: ui.u * 3
            columnSpacing: ui.u * 6

            Heading { text: qsTr("Picture"); Layout.topMargin: 0 }
            Name { text: qsTr("Light and shadow") }
            PixelChoice { key: "lighting" }
            Name { text: qsTr("Daylight") }
            Amount { key: "ambient"; from: 0.05; to: 1; shown: panel.percent(settings.ambient) }
            Name { text: qsTr("Old television") }
            PixelChoice { key: "crt" }
            Name { text: qsTr("Shimmer above hot things") }
            PixelChoice { key: "haze" }
            Name { text: qsTr("Explosions shake the picture") }
            PixelChoice { key: "shake" }
            Name { text: qsTr("Background") }
            PixelChoice {
                key: "backdrop"
                options: [{ value: "theme", label: qsTr("Theme") }, { value: "black", label: qsTr("Black") }, { value: "day", label: qsTr("Sky") }]
            }

            Heading { text: qsTr("World") }
            Name { text: qsTr("Pixel size") }
            Amount { key: "pixelSize"; from: 3; to: 12; step: 1; shown: translator.language ? settings.pixelSize.toLocaleString(Qt.locale(), "f", 0) : "" }
            Name { text: qsTr("Speed") }
            Amount { key: "speed"; from: 10; to: 240; step: 10; shown: translator.language ? settings.speed.toLocaleString(Qt.locale(), "f", 0) : "" }
            Name { text: qsTr("Air temperature") }
            Amount { key: "airTemp"; from: -100; to: 200; step: 5; shown: translator.language ? game.degrees(settings.airTemp, settings.units) : "" }
            Name { text: qsTr("Gravity") }
            PixelChoice {
                key: "gravity"
                options: [{ value: 1, label: qsTr("Down") }, { value: 0, label: qsTr("None") }, { value: -1, label: qsTr("Up") }]
            }
            Name { text: qsTr("Edges") }
            PixelChoice {
                key: "edge"
                options: [{ value: 0, label: qsTr("Walls") }, { value: 1, label: qsTr("Open") }, { value: 2, label: qsTr("Around") }]
            }

            Heading { text: qsTr("Sound") }
            Name { text: qsTr("Effects") }
            Amount { key: "effects"; from: 0; to: 1; shown: panel.percent(settings.effects) }
            Name { text: qsTr("Fire, water and sand") }
            Amount { key: "ambience"; from: 0; to: 1; shown: panel.percent(settings.ambience) }

            Heading { text: qsTr("The rest") }
            Name { text: qsTr("Degrees") }
            PixelChoice { key: "units"; options: [{ value: "C", label: "°C" }, { value: "F", label: "°F" }, { value: "K", label: "K" }] }
            Name { text: qsTr("Start where I left off") }
            PixelChoice { key: "resume" }
            Item { Layout.fillWidth: true }
            PixelButton { text: qsTr("Back to the defaults"); onClicked: settings.reset() }
        }
    }
}
