// The side bar (QGC tool strip, VS Code activity bar): one click opens or closes a panel. Open panels have a blue
// bar and a lighter tile; closed ones stay visible, dimmer, so that a closed panel is never lost (a4 §2.2).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: c
    property var root
    width: 64
    color: Theme.strip

    Column {
        anchors { top: parent.top; topMargin: 10; horizontalCenter: parent.horizontalCenter }
        spacing: 4
        Repeater {
            // the first four are open by default, then a gap, then the ones that are closed by default
            model: ["pipeline", "camera", "numbers", "topView", "route", "", "blocks", "records", "events", "keyboard"]
            Item {
                readonly property var def: {
                    for (var i = 0; i < c.root.panelList.length; i++)
                        if (c.root.panelList[i].name === modelData) return c.root.panelList[i]
                    return null
                }
                readonly property bool shown: modelData === "" || c.root.sim || !def.simOnly
                readonly property bool isOpenNow: def !== null && c.root.isOpen[modelData]
                width: 56
                height: !shown ? 0 : modelData === "" ? 14 : 50
                visible: shown

                Rectangle {
                    visible: modelData === ""
                    anchors.centerIn: parent
                    width: 36
                    height: 1
                    color: Theme.line
                }
                Rectangle {
                    objectName: "side_" + modelData
                    visible: modelData !== ""
                    anchors.fill: parent
                    radius: 4
                    color: isOpenNow ? (area.containsMouse ? "#33536b" : "#2a4357") : area.containsMouse ? "#2c2c2c" : "transparent"
                    Rectangle {
                        visible: isOpenNow
                        x: -4
                        width: 3
                        height: parent.height
                        radius: 1
                        color: Theme.accent
                    }
                    Image {
                        anchors { top: parent.top; topMargin: 6; horizontalCenter: parent.horizontalCenter }
                        source: modelData !== "" ? "qrc:/resources/icons/" + modelData + ".svg" : ""
                        sourceSize: Qt.size(22, 22)
                        opacity: isOpenNow ? 1 : 0.55
                    }
                    Text {
                        anchors { bottom: parent.bottom; bottomMargin: 5; horizontalCenter: parent.horizontalCenter }
                        text: def ? def.shortName : ""
                        color: isOpenNow ? Theme.textPrimary : Theme.textMuted
                        font.pixelSize: 11
                    }
                    MouseArea {
                        id: area
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: c.root.setPanelOpen(modelData, !isOpenNow)
                    }
                    ToolTip.visible: area.containsMouse
                    ToolTip.text: def ? (isOpenNow ? def.label + " (kapatmak için tıkla)" : def.label + " (açmak için tıkla)") : ""
                    ToolTip.delay: 600
                }
            }
        }
    }
}
