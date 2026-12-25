import QtQuick

// A few answers side by side, one of them in force. On and off is the one
// with two.
Row {
    id: choice

    property string key: ""
    property var options: [{ value: true, label: qsTr("On") }, { value: false, label: qsTr("Off") }]
    spacing: ui.u * 2

    Repeater {
        model: choice.options
        delegate: PixelButton {
            required property var modelData
            implicitHeight: ui.u * 17
            text: modelData.label
            on: settings[choice.key] === modelData.value
            quiet: true
            onClicked: {
                if (on)
                    return
                game.sound(modelData.value === false ? "off" : "on")
                settings[choice.key] = modelData.value
            }
        }
    }
}
