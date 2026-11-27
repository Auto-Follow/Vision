// "Simi aç" (spec 5; ▶ while the sim is closed, or the Sim row of Durum): the person's height and the Autopilot folder
// (a worktree may be chosen), then Ubuntu's terminal opens a window titled "PX4 SITL" with the standard command in it
// (make px4_sitl gz_x500_kamera_35_duz_alan, INSAN_BOYU=<m> in front when the height is not 1.72). pxh> stays in that
// window, exactly as when the command is typed by hand. The interface owns nothing: the terminal runs in a session
// of its own (setsid), and the window only watches what runs (process finder, Gazebo's topics).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: d
    objectName: "simOpenDialog"
    property var root
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 3)
    width: 560
    padding: 18
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }

    property string heightText: "1,72"
    property string folder: settings.shortPath(settings.autopilotDir)
    readonly property string line: simControl.commandLine(folder, heightText)
    readonly property string error: simControl.commandError(folder, heightText)
    onOpened: { heightText = "1,72"; folder = settings.shortPath(settings.autopilotDir) }

    contentItem: Column {
        spacing: 10
        Text { text: "Simi aç"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 16 }
        Text {
            width: d.availableWidth
            wrapMode: Text.WordWrap
            text: "Ubuntu'nun terminalinde \"PX4 SITL\" başlıklı bir pencere açılır ve içinde simin standart komutu çalışır; "
                  + "pxh> o pencerede durur. Arayüzü kapatmak simi durdurmaz."
            color: Theme.textSecondary
            font.pixelSize: 12
        }
        Row {
            spacing: 10
            Text { width: 150; anchors.verticalCenter: parent.verticalCenter; text: "İnsanın boyu (m)"; color: Theme.textSecondary }
            AfTextField {
                objectName: "sim_height"
                width: 90
                text: d.heightText
                refused: d.error !== "" && d.error.indexOf("boyu") >= 0
                onTextEdited: d.heightText = text
            }
            Text { anchors.verticalCenter: parent.verticalCenter; text: "1,50 – 2,00 · başta 1,72"; color: Theme.textMuted; font.pixelSize: 12 }
        }
        Row {
            spacing: 10
            Text { width: 150; anchors.verticalCenter: parent.verticalCenter; text: "Autopilot klasörü"; color: Theme.textSecondary }
            AfTextField {
                objectName: "sim_folder"
                width: d.availableWidth - 160
                text: d.folder
                refused: d.error !== "" && d.error.indexOf("klasör") >= 0
                onTextEdited: d.folder = text
            }
        }
        Text {
            objectName: "sim_line"
            width: d.availableWidth
            wrapMode: Text.WrapAnywhere
            text: d.error !== "" ? d.error : "Terminalde çalışacak:  " + d.line
            color: d.error !== "" ? Theme.bad : Theme.textPrimary
            font.family: d.error !== "" ? font.family : Theme.monoFont
            font.pixelSize: 12
        }
        Row {
            spacing: 8
            AfButton {
                objectName: "sim_open_yes"
                text: "Aç"
                primary: true
                enabled: d.error === "" && d.line !== ""
                onClicked: { d.root.openSim(d.folder, d.line, d.heightText); d.close() }
            }
            AfButton { objectName: "sim_open_no"; text: "Vazgeç"; onClicked: d.close() }
        }
    }
}
