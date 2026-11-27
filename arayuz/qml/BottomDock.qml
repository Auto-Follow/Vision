// The bottom dock under the camera. Every open panel of it is a tab (as panels docked together in Unity, Unreal and
// Godot); × on the tab closes that panel. Rota and Klavye exist only in the sim.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import Qt.labs.folderlistmodel 2.15
import "."

Rectangle {
    id: dock
    property var root
    color: Theme.card
    radius: 4
    border.color: "#303030"
    clip: true

    readonly property var tabs: {
        var s = []
        var names = { route: "Rota", records: "Kayıtlar", events: "Olaylar", keyboard: "Klavye" }
        var order = ["route", "records", "events", "keyboard"]
        for (var i = 0; i < order.length; i++) if (root.isShown(order[i])) s.push({ name: order[i], label: names[order[i]] })
        return s
    }

    Row {
        id: tabRow
        x: 8
        y: 6
        height: 28
        spacing: 2
        Repeater {
            model: dock.tabs
            Rectangle {
                objectName: "tab_" + modelData.name
                readonly property bool inFront: dock.root.bottomTab === modelData.name
                width: tabText.implicitWidth + 44
                height: 28
                radius: 3
                color: inFront ? Theme.raised : tabArea.containsMouse ? "#2f2f2f" : "transparent"
                Rectangle { visible: parent.inFront; anchors.bottom: parent.bottom; width: parent.width; height: 2; color: Theme.accent }
                Text {
                    id: tabText
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label
                    color: parent.inFront ? Theme.textPrimary : Theme.textSecondary
                    font.bold: parent.inFront
                    font.pixelSize: 13
                }
                MouseArea { id: tabArea; anchors.fill: parent; hoverEnabled: true; onClicked: dock.root.setBottomTab(modelData.name) }
                Text {
                    objectName: "tabclose_" + modelData.name
                    anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    text: "×"
                    color: closeArea.containsMouse ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 15
                    MouseArea { id: closeArea; anchors.fill: parent; anchors.margins: -4; hoverEnabled: true
                                onClicked: dock.root.setPanelOpen(modelData.name, false) }
                }
            }
        }
    }

    StackLayout {
        anchors { top: tabRow.bottom; left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8; topMargin: 6 }
        currentIndex: ["route", "records", "events", "keyboard"].indexOf(dock.root.bottomTab)

        RouteContent { root: dock.root }

        // Kayıtlar: the trial folders (kararlar K5); open and compare come with k1's scripts (m17)
        Item {
            FolderListModel {
                id: trials
                folder: "file://" + appInfo.home + "/auto_follow_kayitlar/denemeler"
                showFiles: false
                sortReversed: true
            }
            RowLayout {
                anchors.fill: parent
                spacing: 10
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: trials
                    delegate: Text { text: "▸ " + fileName; color: Theme.textPrimary; font.pixelSize: 13; height: 22 }
                    Text {
                        visible: trials.count === 0
                        width: parent.width
                        wrapMode: Text.WordWrap
                        text: "Henüz kayıt yok: ~/auto_follow_kayitlar/denemeler/ boş ya da yok. Her deneme orada tek klasör olur "
                              + "(deneme.yaml, px4.ulg, kamera.mkv, CSV'ler, ozet.json; kararlar K5)."
                        color: Theme.textMuted
                        font.pixelSize: 13
                    }
                }
                Column {
                    spacing: 6
                    AfButton { text: "Klasörde göster"; enabled: false; tip: "m17: kayıt klasörü" }
                    AfButton { text: "İki kaydı karşılaştır"; enabled: false; tip: "k1'in karsilastir.py betiği (m17)" }
                }
            }
        }

        // Olaylar: what happened, newest first
        ListView {
            clip: true
            model: dock.root.events
            delegate: Row {
                spacing: 10
                height: 20
                Text { width: 76; text: clockText; color: Theme.textMuted; font.family: Theme.monoFont; font.pixelSize: 12 }
                Rectangle { y: 6; width: 8; height: 8; radius: 4; color: Theme.levelColor(kind === 1 ? 1 : kind) }
                Text { text: message; color: Theme.textPrimary; font.pixelSize: 13 }
            }
        }

        // Klavye (sim): the person walked with W A S D (panel.md); not in this skeleton
        Text {
            wrapMode: Text.WordWrap
            text: "İnsanı klavyeyle yönet: W A S D yön, Shift koşu, tuş bırakılınca durur (panel.md). "
                  + "Bu iskelette yok; m20'de /model/insan/cmd_yon ile gelir."
            color: Theme.textMuted
            font.pixelSize: 13
        }
    }
}
