// A slider in the dark style (blue filled part, white knob).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Slider {
    id: k
    implicitHeight: 24
    focusPolicy: Qt.NoFocus
    background: Rectangle {
        x: k.leftPadding
        y: k.topPadding + k.availableHeight / 2 - height / 2
        width: k.availableWidth
        height: 4
        radius: 2
        color: "#444"
        opacity: k.enabled ? 1 : 0.5
        Rectangle { width: k.visualPosition * parent.width; height: parent.height; radius: 2; color: Theme.accent }
    }
    handle: Rectangle {
        x: k.leftPadding + k.visualPosition * (k.availableWidth - width)
        y: k.topPadding + k.availableHeight / 2 - height / 2
        width: 14
        height: 14
        radius: 7
        color: k.pressed ? "#dddddd" : "white"
        visible: k.enabled
    }
}
