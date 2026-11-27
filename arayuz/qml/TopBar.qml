// The top strip, made plain (kararlar K6, spec 2): name · mode · Durum · (sim) ▶ ❚❚ ▸| · Kalkış · İniş · Mod ▾ …
// (sim) Kayıt · ☰ Paneller · Yardım. Everything else is inside Durum (hover) or the Paneller menu. In real flight the
// sim-only buttons are hidden, not greyed (spec 9).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: s
    property var root
    // the two halves of the strip do not overlap (checked by the 1366 × 768 test)
    readonly property bool fits: leftRow.x + leftRow.width + 8 <= rightRow.x
    height: 52
    color: Theme.strip

    Row {
        id: leftRow
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 10

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "Auto-Follow"
            color: Theme.textPrimary
            font.pixelSize: 17
            font.bold: true
        }

        // Simülasyon | Gerçek uçuş
        Row {
            anchors.verticalCenter: parent.verticalCenter
            Repeater {
                model: [{ k: "sim", t: "Simülasyon" }, { k: "real", t: "Gerçek uçuş" }]
                Rectangle {
                    objectName: "mode_" + modelData.k
                    width: modeText.implicitWidth + 24
                    height: 30
                    color: s.root.mode === modelData.k ? Theme.accent : modeArea.containsMouse ? "#3b3b3b" : Theme.raised
                    border.color: s.root.mode === modelData.k ? Theme.accent : Theme.line
                    radius: 2
                    Text {
                        id: modeText
                        anchors.centerIn: parent
                        text: modelData.t
                        color: s.root.mode === modelData.k ? "white" : Theme.textSecondary
                        font.pixelSize: 13
                        font.bold: s.root.mode === modelData.k
                    }
                    MouseArea {
                        id: modeArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: s.root.setMode(modelData.k)
                    }
                }
            }
        }

        StatusLamp {
            objectName: "status"
            anchors.verticalCenter: parent.verticalCenter
            root: s.root
        }

        // ▶ ❚❚ ▸| : the simulation's own play / pause / step (Gazebo's world control), as in Unity
        Row {
            objectName: "simControls"
            visible: s.root.sim
            anchors.verticalCenter: parent.verticalCenter
            spacing: 0
            AfButton {
                objectName: "sim_play"
                text: "▶"
                implicitWidth: 38
                chosen: simStatus.running && !simStatus.paused
                enabled: simStatus.running
                tip: "Simi sürdür (P)"
                onClicked: simStatus.resume()
            }
            AfButton {
                objectName: "sim_pause"
                text: "❚❚"
                implicitWidth: 38
                chosen: simStatus.paused
                enabled: simStatus.running
                tip: "Simi duraklat (P)"
                onClicked: simStatus.pause()
            }
            AfButton {
                objectName: "sim_step"
                text: "▸|"
                implicitWidth: 38
                enabled: simStatus.running
                tip: "Duraklatıp tek adım ilerlet (N)"
                onClicked: simStatus.step()
            }
        }

        // take-off / landing / mode: sim only (K6); real flight stays with QGC and the RC (H6)
        Row {
            objectName: "flightButtons"
            visible: s.root.sim
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6
            AfButton {
                objectName: "takeoff"
                text: "Kalkış"
                enabled: px4.available && mavlink.connected
                tip: px4.available ? "pxh> satırında commander takeoff yazmakla aynı" : "px4-commander bulunamadı (PX4 derlenmiş mi?)"
                onClicked: { confirm.command = "takeoff"; confirm.open() }
            }
            AfButton {
                objectName: "land"
                text: "İniş"
                enabled: px4.available && mavlink.connected
                tip: "pxh> satırında commander land yazmakla aynı"
                onClicked: { confirm.command = "land"; confirm.open() }
            }
            AfButton {
                id: modeButton
                objectName: "flightMode"
                text: "Mod ▾"
                enabled: mavlink.connected
                tip: "Uçuş modunu seç (onaylı)"
                chosen: modeMenu.opened
                onClicked: modeMenu.opened ? modeMenu.close() : modeMenu.open()
                Popup {
                    id: modeMenu
                    y: modeButton.height + 6
                    width: 360
                    padding: 6
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
                    contentItem: Column {
                        spacing: 0
                        Repeater {
                            // the commands are PX4's own (px4-commander); Follow Target has no commander word in PX4
                            // v1.17 and comes from the interface's sim link in task group 4 (karar.md §5a)
                            model: [
                                { name: "AUTO FOLLOW", command: "mode ext1", note: "Kurt'un takip modu", ready: true },
                                { name: "Hold", command: "mode auto:loiter", note: "olduğu yerde bekler", ready: true },
                                { name: "Follow Target", command: "", note: "şimdilik QGC'nin mod listesinden seçin", ready: false }
                            ]
                            Rectangle {
                                objectName: "mode_item_" + index
                                width: 348
                                height: 40
                                radius: 3
                                color: itemArea.containsMouse && modelData.ready ? "#3a3a3a" : "transparent"
                                Column {
                                    anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: (mavlink.flightMode === modelData.name ? "● " : "") + modelData.name
                                        color: modelData.ready ? Theme.textPrimary : Theme.textMuted
                                        font.pixelSize: 13
                                        font.bold: mavlink.flightMode === modelData.name
                                    }
                                    Text { text: modelData.note; color: Theme.textMuted; font.pixelSize: 11 }
                                }
                                MouseArea {
                                    id: itemArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    enabled: modelData.ready
                                    onClicked: {
                                        modeMenu.close()
                                        confirm.command = modelData.command
                                        confirm.modeName = modelData.name
                                        confirm.open()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Row {
        id: rightRow
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        spacing: 8

        AfButton {
            objectName: "record"
            visible: s.root.sim   // spec 8: hidden in real flight (the ground station's record is m24/m26)
            text: s.root.recording ? "■ " + ("0" + Math.floor(s.root.recordSeconds / 60)).slice(-2) + ":"
                                       + ("0" + s.root.recordSeconds % 60).slice(-2)
                                    : "● Kayıt"
            danger: s.root.recording
            tip: "Denemeyi kaydet (sim_kayit; 6. görev grubunda bağlanır)"
            onClicked: s.root.toggleRecording()
        }
        AfButton {
            id: panelsButton
            objectName: "panels"
            text: "☰ Paneller ▾"
            chosen: menu.opened
            onClicked: menu.opened ? menu.close() : menu.open()
            PanelsMenu {
                id: menu
                root: s.root
                y: panelsButton.height + 6
                x: panelsButton.width - width
            }
        }
        AfButton {
            objectName: "help"
            text: "Yardım (F1)"
            onClicked: s.root.openHelp()
        }
    }

    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: "#111" }

    // confirmation of take-off / landing / a mode, with what it equals in pxh> (no long command is ever shown)
    Popup {
        id: confirm
        objectName: "confirm"
        property string command: "takeoff"
        property string modeName: ""
        readonly property bool isMode: command.indexOf("mode") === 0
        x: Math.min(leftRow.width - 200, 520)
        y: s.height + 6
        width: 440
        padding: 14
        modal: false
        background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
        contentItem: Column {
            spacing: 10
            Text {
                text: confirm.isMode ? confirm.modeName + " moduna geçilsin mi?"
                                     : confirm.command === "takeoff" ? "Kalkış yapılsın mı?" : "İniş yapılsın mı?"
                color: Theme.textPrimary
                font.bold: true
                font.pixelSize: 14
            }
            Text {
                width: 410
                wrapMode: Text.WordWrap
                text: "Simdeki PX4'e gider; pxh> satırında commander " + confirm.command + " yazmakla aynıdır."
                color: Theme.textSecondary
            }
            Row {
                spacing: 8
                AfButton {
                    objectName: "confirm_yes"
                    text: confirm.isMode ? confirm.modeName : confirm.command === "takeoff" ? "Kalkış" : "İniş"
                    primary: true
                    onClicked: {
                        px4.run(confirm.command)
                        s.root.logEvent("Komut gönderildi: commander " + confirm.command, 1)
                        confirm.close()
                    }
                }
                AfButton { objectName: "confirm_no"; text: "Vazgeç"; onClicked: confirm.close() }
            }
        }
    }
}
