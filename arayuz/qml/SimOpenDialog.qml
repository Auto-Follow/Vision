// "Simi aç" (spec 5; ▶ while the sim is closed, or the Sim row of Durum): the person's height and the Autopilot folder
// (a worktree may be chosen), then Ubuntu's terminal opens a window titled "PX4 SITL" with the standard command in it
// (make px4_sitl gz_x500_kamera_35_duz_alan, INSAN_BOYU=<m> in front when the height is not 1.72, KAMERA_BOYUTU=2304x1296
// when the camera is not 1920×1080). pxh> stays in that
// window, exactly as when the command is typed by hand (an interactive bash: ~/.bashrc's exports, e.g. the NVIDIA
// PRIME lines, reach the sim). The interface owns nothing: the terminal runs in a session of its own (setsid), and the
// window only watches what runs (process finder, Gazebo's topics).
// "Gazebo penceresi" (gp, 01.12): off at every opening, as the height is 1,72 at every opening: the sim opens without
// Gazebo's own window (HEADLESS=1, PX4's own switch; in Ahmet's trial B the window took ~1.4 cores). Paneller →
// "Gazebo penceresini aç" opens it later on the running sim.
// "Kamera çözünürlüğü" (k1080, 05.12): 1920×1080, the real camera (Pi 5 + Camera Module 3), at every opening, as the
// height: a choice of an earlier opening is not remembered, so a sim is never opened with the other camera by mistake
// and everyone's trials have the real camera's picture unless asked. 2304×1296 puts KAMERA_BOYUTU=2304x1296 in front
// (Autopilot's KameraBoyutu plugin). It cannot change while the sim runs (this window opens only when it is closed);
// the Vision chain learns the size from Gazebo's camera_info and takes that camera's profile by itself.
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
    width: 620
    padding: 18
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }

    property string heightText: "1,72"
    property string folder: settings.shortPath(settings.autopilotDir)
    property bool gazeboWindow: false
    property string cameraSize: "1920x1080"
    readonly property var cameraChoices: [
        { text: "1920×1080 (varsayılan, gerçek kamera)", value: "1920x1080" },
        { text: "2304×1296", value: "2304x1296" }
    ]
    readonly property string cameraChoiceText: cameraBox.currentText   // for the tests
    readonly property int cameraChoiceCount: cameraBox.count
    readonly property string line: simControl.commandLine(folder, heightText, gazeboWindow, cameraSize)
    readonly property string error: simControl.commandError(folder, heightText, cameraSize)
    onOpened: {
        heightText = "1,72"; folder = settings.shortPath(settings.autopilotDir); gazeboWindow = false
        cameraSize = "1920x1080"; cameraBox.currentIndex = 0
    }

    contentItem: Column {
        spacing: 10
        Text { text: "Simi aç"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 18 }
        Text {
            width: d.availableWidth
            wrapMode: Text.WordWrap
            text: "Ubuntu'nun terminalinde \"PX4 SITL\" başlıklı bir pencere açılır ve içinde simin standart komutu çalışır; "
                  + "pxh> o pencerede durur. Arayüzü kapatmak simi durdurmaz."
            color: Theme.textSecondary
            font.pixelSize: 14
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
            Text { anchors.verticalCenter: parent.verticalCenter; text: "1,50 – 2,00 · başta 1,72"; color: Theme.textMuted; font.pixelSize: 14 }
        }
        Row {
            spacing: 10
            Text { width: 150; anchors.verticalCenter: parent.verticalCenter; text: "Kamera çözünürlüğü"; color: Theme.textSecondary }
            AfComboBox {
                id: cameraBox
                objectName: "sim_camera"
                width: 290
                model: d.cameraChoices
                textRole: "text"
                onActivated: d.cameraSize = d.cameraChoices[index].value
                ToolTip.visible: hovered && !popup.visible
                ToolTip.text: "Gerçek kamera (Pi 5 + Camera Module 3) 1920×1080, 30 FPS, tam açı. Görüş açısı iki seçenekte de aynı "
                              + "(66°); yalnız piksel sayısı değişir. Vision zinciri kameranın boyunu simden öğrenir."
                ToolTip.delay: 400
            }
            Text { anchors.verticalCenter: parent.verticalCenter; text: "sim açıkken değişmez"; color: Theme.textMuted; font.pixelSize: 14 }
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
        Item {
            // the whole row is the box: a click on the words ticks it too
            objectName: "sim_gazebo_window"
            width: windowRow.width; height: 24
            Row {
                id: windowRow
                spacing: 10
                anchors.verticalCenter: parent.verticalCenter
                Text { width: 150; anchors.verticalCenter: parent.verticalCenter; text: "Gazebo penceresi"; color: Theme.textSecondary }
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14; height: 14; radius: 2
                    color: d.gazeboWindow ? Theme.accent : "transparent"
                    border.color: d.gazeboWindow ? Theme.accent : Theme.line
                    Text { anchors.centerIn: parent; text: d.gazeboWindow ? "✓" : ""; color: "white"; font.pixelSize: 13 }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "başta kapalı · sonra Paneller'den de açılır"
                    color: Theme.textMuted
                    font.pixelSize: 14
                }
            }
            MouseArea { id: windowArea; anchors.fill: parent; hoverEnabled: true; onClicked: d.gazeboWindow = !d.gazeboWindow }
            ToolTip.visible: windowArea.containsMouse
            ToolTip.text: "Gazebo'nun kendi penceresi işlemci ve ekran kartı harcar. Kapalıyken sim yine çalışır, kamera görüntüsü "
                          + "arayüzde görünür. Sonradan açmak için: Paneller → Gazebo penceresini aç."
            ToolTip.delay: 400
        }
        Text {
            objectName: "sim_line"
            width: d.availableWidth
            wrapMode: Text.WrapAnywhere
            text: d.error !== "" ? d.error : "Terminalde çalışacak:  " + d.line
            color: d.error !== "" ? Theme.bad : Theme.textPrimary
            font.family: d.error !== "" ? font.family : Theme.monoFont
            font.pixelSize: 14
        }
        Row {
            spacing: 8
            AfButton {
                objectName: "sim_open_yes"
                text: "Aç"
                primary: true
                enabled: d.error === "" && d.line !== ""
                onClicked: { d.root.openSim(d.folder, d.line, d.heightText, d.cameraSize); d.close() }
            }
            AfButton { objectName: "sim_open_no"; text: "Vazgeç"; onClicked: d.close() }
        }
    }
}
