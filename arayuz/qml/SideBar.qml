// The side bar picks the view (spec 3b, kararlar K14; QGC's Fly / Plan / Analyze Tools / Vehicle Setup): Uçuş, Bloklar,
// Kayıtlar, Kurulum. Same place and look as before (the v2 design Ahmet liked): the current view has a blue bar and a
// lighter tile. Panels open and close from ☰ Paneller and their ×.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: c
    objectName: "sideBar"
    property var root
    width: 72
    color: Theme.strip

    Column {
        anchors { top: parent.top; topMargin: 10; horizontalCenter: parent.horizontalCenter }
        spacing: 6
        Repeater {
            model: c.root.viewList
            Rectangle {
                objectName: "view_" + modelData.name
                readonly property bool current: c.root.view === modelData.name
                width: 64
                height: 58
                radius: 4
                color: current ? (area.containsMouse ? "#33536b" : "#2a4357") : area.containsMouse ? "#2c2c2c" : "transparent"
                Rectangle {
                    visible: parent.current
                    x: -4
                    width: 3
                    height: parent.height
                    radius: 1
                    color: Theme.accent
                }
                Image {
                    anchors { top: parent.top; topMargin: 8; horizontalCenter: parent.horizontalCenter }
                    source: "qrc:/resources/icons/" + modelData.icon + ".svg"
                    sourceSize: Qt.size(24, 24)
                    opacity: parent.current ? 1 : 0.6
                }
                Text {
                    anchors { bottom: parent.bottom; bottomMargin: 6; horizontalCenter: parent.horizontalCenter }
                    text: modelData.label
                    color: parent.current ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 14
                    font.bold: parent.current
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: c.root.setView(modelData.name)
                }
                ToolTip.visible: area.containsMouse
                ToolTip.text: modelData.label + " (" + modelData.shortcut + ")"
                ToolTip.delay: 600
            }
        }
    }
}
