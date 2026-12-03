// A one-line text field in the dark style; red frame when its value was refused.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

TextField {
    id: f
    property bool refused: false
    implicitHeight: 28
    font.pixelSize: 14
    color: Theme.textPrimary
    selectionColor: Theme.accentDark
    selectByMouse: true
    leftPadding: 8
    background: Rectangle {
        radius: 3
        color: "#1e1e1e"
        border.color: f.refused ? Theme.bad : f.activeFocus ? Theme.accent : Theme.line
    }
}
