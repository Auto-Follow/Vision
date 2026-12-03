// The frame of every panel: a title, a grey note, the panel's own buttons, and × which closes it (as in Unity,
// Unreal and Godot). A closed panel is not lost: its name stays in the side bar and in the Paneller menu.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: p
    property string heading
    property string subtitle
    property bool locked: false          // real flight, motors running: the panel cannot be changed (orange frame)
    property bool closable: true
    property int bodyMargin: 10
    default property alias content: body.data
    property alias buttons: buttonRow.data
    signal closeRequested()

    color: Theme.card
    radius: 4
    border.width: locked ? 2 : 1
    border.color: locked ? Theme.warn : "#303030"
    clip: true

    Item {
        id: headerItem
        height: 36
        anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 12; rightMargin: 6 }

        Text {
            id: headingText
            anchors.verticalCenter: parent.verticalCenter
            text: p.heading
            color: Theme.textPrimary
            font.bold: true
            font.pixelSize: 14
        }
        Text {
            anchors { verticalCenter: parent.verticalCenter; left: headingText.right; leftMargin: 8
                      right: buttonRow.left; rightMargin: 8 }
            text: p.subtitle
            color: Theme.textMuted
            font.pixelSize: 13
            elide: Text.ElideRight
        }
        Row {
            id: buttonRow
            anchors { verticalCenter: parent.verticalCenter; right: closeButton.left; rightMargin: 4 }
            spacing: 6
        }
        Text {
            id: closeButton
            objectName: "close_" + p.objectName
            visible: p.closable
            width: visible ? 22 : 0
            anchors { verticalCenter: parent.verticalCenter; right: parent.right }
            text: "×"
            font.pixelSize: 19
            horizontalAlignment: Text.AlignHCenter
            color: closeArea.containsMouse ? Theme.textPrimary : Theme.textMuted
            MouseArea {
                id: closeArea
                anchors.fill: parent
                anchors.margins: -4
                hoverEnabled: true
                onClicked: p.closeRequested()
            }
            ToolTip.visible: closeArea.containsMouse
            ToolTip.text: "Paneli kapat (Paneller menüsünden yeniden açılır)"
            ToolTip.delay: 500
        }
    }
    Item {
        id: body
        anchors { top: headerItem.bottom; left: parent.left; right: parent.right; bottom: parent.bottom
                  leftMargin: p.bodyMargin; rightMargin: p.bodyMargin; bottomMargin: p.bodyMargin }
    }
}
