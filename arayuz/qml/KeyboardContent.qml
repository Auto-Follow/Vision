// "İnsanı klavyeyle yönet" (sim only; panel.md "Klavyeyle yönetme"): an on / off switch, the keys held down, the
// walking and running speeds, "Rotaya dön". W A S D are read by their place on the keyboard; the direction is taken
// from the drone's heading when the keys change and kept in the world; the command repeats 10 times a second while a
// key is down, a zero command goes when they are let go or the window loses the keyboard. A key stops the route (the
// plugin does that); "Rotaya dön" starts the route again from the section it was in.
import QtQuick 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: k
    property var root
    property string lastRoute: ""
    property string lastSection: ""
    Connections {
        target: scene
        function onChanged() { if (scene.route !== "") { k.lastRoute = scene.route; k.lastSection = scene.section } }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 16

        ColumnLayout {
            spacing: 6
            AfButton {
                objectName: "keyboard_toggle"
                text: k.root.keyboardOn ? "Klavye açık" : "Klavye kapalı"
                chosen: k.root.keyboardOn
                enabled: simStatus.running || !appInfo.gz
                tip: "Açıkken W A S D insanı yürütür, Shift ile koşar"
                onClicked: k.root.setKeyboardOn(!k.root.keyboardOn)
            }
            AfButton {
                objectName: "keyboard_back_to_route"
                text: "Rotaya dön"
                enabled: k.lastRoute !== "" && simStatus.running
                tip: k.lastRoute !== "" ? "sim_rota " + k.lastRoute + " " + k.lastSection : "henüz rota yürünmedi"
                onClicked: { scene.startRoute(k.lastRoute, k.lastSection); k.root.logEvent("Rotaya dönüldü: " + k.lastRoute + " " + k.lastSection, 1) }
            }
        }

        // the keys held down, in their keyboard places
        Grid {
            columns: 3
            spacing: 4
            Repeater {
                model: ["", "w", "", "a", "s", "d"]
                Rectangle {
                    width: 34; height: 30; radius: 3
                    opacity: modelData !== "" ? 1 : 0 // an empty place keeps its room (Grid skips invisible items)
                    color: modelData !== "" && k.root.keysDown[modelData] ? Theme.accent : "#2e2e2e"
                    border.color: Theme.line
                    Text { anchors.centerIn: parent; text: modelData.toUpperCase(); color: Theme.textPrimary; font.bold: true }
                }
            }
        }
        Rectangle {
            width: 70; height: 30; radius: 3
            color: k.root.keysDown.shift ? Theme.accent : "#2e2e2e"
            border.color: Theme.line
            Text { anchors.centerIn: parent; text: "Shift"; color: Theme.textPrimary; font.bold: true }
        }

        ColumnLayout {
            spacing: 2
            Text {
                text: k.root.keyCommand.speed > 0 ? "insan " + Theme.num(k.root.keyCommand.speed, 1) + " m/s " + (k.root.keysDown.shift ? "koşuyor" : "yürüyor")
                      : "insan duruyor"
                color: Theme.textPrimary
                font.pixelSize: 14
            }
            Row {
                spacing: 16
                Repeater {
                    model: [{ run: false, name: "yürüme", id: "walk", step: 0.1 }, { run: true, name: "koşu (Shift)", id: "run", step: 0.5 }]
                    Row {
                        spacing: 4
                        readonly property real now: modelData.run ? k.root.keyRun : k.root.keyWalk
                        AfButton { objectName: "key_" + modelData.id + "_less"; text: "−"; implicitWidth: 24; implicitHeight: 22
                                   tip: modelData.run ? "en az 2,5 m/s" : "en az 0,3 m/s"; onClicked: k.root.setKeySpeed(modelData.run, parent.now - modelData.step) }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: modelData.name + " " + Theme.num(parent.now, 1) + " m/s"; color: Theme.textMuted; font.pixelSize: 14 }
                        AfButton { objectName: "key_" + modelData.id + "_more"; text: "+"; implicitWidth: 24; implicitHeight: 22
                                   tip: modelData.run ? "en çok 6 m/s" : "en çok 2 m/s (üstünde koşar)"; onClicked: k.root.setKeySpeed(modelData.run, parent.now + modelData.step) }
                    }
                }
                Text { anchors.verticalCenter: parent.verticalCenter; text: "tuş rotayı keser"; color: Theme.textMuted; font.pixelSize: 14 }
            }
            Text {
                text: !k.root.keyboardOn ? "tuşlar için önce \"Klavye kapalı\"ya tıkla"
                      : "gönderilen komut: " + scene.directionCommands + " (/model/insan/cmd_yon)"
                color: Theme.textMuted
                font.pixelSize: 14
            }
        }
        Item { Layout.fillWidth: true }
    }
}
