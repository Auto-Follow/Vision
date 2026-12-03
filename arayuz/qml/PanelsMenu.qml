// "☰ Paneller" menu (Unity / Unreal Window menu): every panel as a tick box, "yalnız sim" tags, then
// "Gazebo penceresini aç" (sim), "Varsayılan düzene dön" (this mode only) and "Ayarlar…". In real flight the sim-only
// rows are hidden, not greyed.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: m
    property var root
    width: 330
    padding: 6
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }

    contentItem: Column {
        spacing: 0
        Text {
            leftPadding: 8
            topPadding: 4
            bottomPadding: 6
            text: "Paneller · " + m.root.viewLabel(m.root.view) + " (tıkla: aç / kapat)"
            color: Theme.textMuted
            font.pixelSize: 14
        }
        Repeater {
            model: m.root.panelList
            Rectangle {
                objectName: "menu_" + modelData.name
                // only this view's panels (spec 3b); sim-only ones not in real flight
                visible: (m.root.sim || !modelData.simOnly) && m.root.inView(modelData.name)
                width: 318
                height: visible ? 30 : 0
                radius: 3
                color: rowArea.containsMouse ? "#3a3a3a" : "transparent"
                Rectangle {
                    id: box
                    x: 8
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16
                    height: 16
                    radius: 3
                    color: m.root.isOpen[modelData.name] ? Theme.accent : "transparent"
                    border.color: m.root.isOpen[modelData.name] ? Theme.accent : "#777"
                    Text {
                        anchors.centerIn: parent
                        visible: m.root.isOpen[modelData.name]
                        text: "✓"
                        color: "white"
                        font.pixelSize: 14
                        font.bold: true
                    }
                }
                Text {
                    id: name
                    anchors { left: box.right; leftMargin: 10; verticalCenter: parent.verticalCenter }
                    text: modelData.label
                    color: Theme.textPrimary
                    font.pixelSize: 14
                }
                Rectangle {
                    visible: modelData.simOnly
                    anchors { left: name.right; leftMargin: 8; verticalCenter: parent.verticalCenter }
                    width: label.implicitWidth + 10
                    height: 17
                    radius: 2
                    color: "#203a20"
                    Text { id: label; anchors.centerIn: parent; text: "yalnız sim"; color: "#7fdc7f"; font.pixelSize: 13 }
                }
                Text {
                    visible: modelData.name === "metrics"
                    anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                    text: "Ctrl+D"
                    color: Theme.textMuted
                    font.pixelSize: 14
                }
                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: m.root.setPanelOpen(modelData.name, !m.root.isOpen[modelData.name])
                }
            }
        }
        Rectangle { width: 318; height: 1; color: Theme.line; y: 4 }
        Item { width: 1; height: 6 }
        Repeater {
            model: [
                { name: "gazebo", message: "⧉  Gazebo penceresini aç", simOnly: true },
                { name: "default", message: "↺  Varsayılan düzene dön (bu görünüm)", simOnly: false },
                { name: "settings", message: "⚙  Ayarlar (Kurulum)", simOnly: false }
            ]
            Rectangle {
                objectName: "menu_" + modelData.name
                visible: m.root.sim || !modelData.simOnly
                width: 318
                height: visible ? 30 : 0
                radius: 3
                color: actionArea.containsMouse ? "#3a3a3a" : "transparent"
                Text {
                    anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                    text: modelData.message
                    color: Theme.textPrimary
                    font.pixelSize: 14
                }
                MouseArea {
                    id: actionArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: {
                        if (modelData.name === "default") m.root.resetToDefaultLayout()
                        else if (modelData.name === "settings") m.root.openSettings()
                        else m.root.openGazebo()
                        m.close()
                    }
                }
            }
        }
    }
}
