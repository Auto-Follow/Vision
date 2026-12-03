// A small confirmation for the Durum rows' actions (Simi kapat, Gazebo'yu kapat): what will happen, what it equals by
// hand, and one button. ask(title, text, yesText, id) opens it; accepted(id) comes when the button is pressed.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: c
    objectName: "confirmDialog"
    property string title
    property string text
    property string yesText
    property string actionId
    signal accepted(string actionId)
    property var extra: null            // what the action needs (e.g. the preset name to write over)
    function ask(t, body, yes, id, more) { title = t; text = body; yesText = yes; actionId = id; extra = more === undefined ? null : more; open() }

    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 3)
    width: 460
    padding: 16
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }
    contentItem: Column {
        spacing: 10
        Text { text: c.title; color: Theme.textPrimary; font.bold: true; font.pixelSize: 15 }
        Text { width: c.availableWidth; wrapMode: Text.WordWrap; text: c.text; color: Theme.textSecondary }
        Row {
            spacing: 8
            AfButton { objectName: "confirm_dialog_yes"; text: c.yesText; danger: true; onClicked: { c.close(); c.accepted(c.actionId) } }
            AfButton { objectName: "confirm_dialog_no"; text: "Vazgeç"; onClicked: c.close() }
        }
    }
}
