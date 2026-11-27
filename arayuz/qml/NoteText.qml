// A grey explanatory line (wraps) inside the Bloklar settings.
import QtQuick 2.15
import QtQuick.Layouts 1.15
import "."

Text {
    property string message
    property color tint: Theme.textMuted
    Layout.fillWidth: true
    text: message
    color: tint
    font.pixelSize: 12
    wrapMode: Text.WordWrap
}
