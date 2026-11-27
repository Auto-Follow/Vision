// The pipeline (open blocks, kararlar K12; spec requirement 6): the whole process in eight boxes, left to right, on top
// of the window. Each box: order and name, the chosen option, a live line with its status dot, the metrics line
// (◆ = against the ground truth). The arrow between two boxes says what flows; dashed and grey when nothing does. One
// click on a box opens its details (and draws only its output on the camera). Below: the SİM row (sim only) and the
// loop line. Narrow windows (1366 × 768) get two rows of four. The boxes' lines come from Pipeline (C++), refreshed
// five times a second, so a fast status stream never rebuilds the panel.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Panel {
    id: p
    property var root
    readonly property var boxes: root.pipelineBoxes
    readonly property var arrows: root.pipelineArrows
    readonly property int arrowWidth: 44
    readonly property real singleBoxWidth: (width - 2 * bodyMargin - 7 * arrowWidth - 14 * 4) / 8
    readonly property bool twoRows: singleBoxWidth < 150
    readonly property real boxWidth: twoRows ? (width - 2 * bodyMargin - 4 * arrowWidth - 7 * 4) / 4 : singleBoxWidth
    readonly property int boxHeight: 76
    readonly property var ownerColors: ({ us: "#3A9BDC", ortatepe: "#e8c34a", kurt: "#e8833a", px4: "#8c8c8c" })

    heading: "Pipeline"
    subtitle: (vision.live && vision.version >= 2 ? "preset: " + (vision.packet.tarif || "—") + " · " : "")
              + "8 blok · bir kutuya tıkla: içi açılır, kamerada yalnız onun çıktısı"
    bodyMargin: 8
    implicitHeight: 36 + (twoRows ? 2 * boxHeight + 4 : boxHeight) + (root.sim ? 26 : 0) + 2 * bodyMargin

    Grid {
        id: grid
        columns: p.twoRows ? 8 : 15
        spacing: 4
        Repeater {
            model: 15  // box, arrow, box, ... (8 boxes, 7 arrows): the delegates stay, only their texts change
            Item {
                readonly property bool isBox: index % 2 === 0
                readonly property var b: isBox ? p.boxes[index / 2] : null
                readonly property var a: !isBox ? p.arrows[(index - 1) / 2] : null
                width: isBox ? p.boxWidth : p.arrowWidth
                height: p.boxHeight

                // a box
                Rectangle {
                    objectName: parent.isBox && parent.b ? "box_" + parent.b.slot : ""
                    visible: parent.isBox && parent.b !== undefined && parent.b !== null
                    anchors.fill: parent
                    radius: 3
                    color: boxArea.containsMouse ? "#333" : "#2b2b2b"
                    border.width: visible && p.root.selectedBlock === parent.b.slot && p.root.isShown("blocks") ? 2 : 1
                    border.color: visible && p.root.selectedBlock === parent.b.slot && p.root.isShown("blocks") ? Theme.accent : "#3a3a3a"
                    readonly property var b: parent.b
                    // the owner's colour at the left edge (blue us, yellow Ortatepe, orange Kurt, grey PX4)
                    Rectangle { width: 4; height: parent.height; radius: 2; color: parent.b ? p.ownerColors[parent.b.owner] || "#8c8c8c" : "transparent" }
                    Column {
                        anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 10; rightMargin: 6; topMargin: 5 }
                        spacing: 1
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: parent.parent.b ? parent.parent.b.order + " · " + parent.parent.b.name : ""
                            color: Theme.textPrimary; font.bold: true; font.pixelSize: 12
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: parent.parent.b ? parent.parent.b.optionText : ""
                            color: Theme.textSecondary; font.pixelSize: 11
                        }
                        Row {
                            spacing: 5
                            width: parent.width
                            Rectangle {
                                y: 4; width: 8; height: 8; radius: 4
                                color: parent.parent.parent.b ? Theme.levelColor(parent.parent.parent.b.level) : Theme.grey
                            }
                            Text {
                                width: parent.width - 14
                                elide: Text.ElideRight
                                text: parent.parent.parent.b ? parent.parent.parent.b.live : ""
                                color: Theme.textPrimary; font.pixelSize: 11
                            }
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: parent.parent.b ? parent.parent.b.metrics : ""
                            color: parent.parent.b && parent.parent.b.groundTruth ? "#c58cff" : Theme.textMuted
                            font.pixelSize: 11
                        }
                    }
                    MouseArea {
                        id: boxArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: p.root.openBlock(parent.b.slot)
                    }
                    ToolTip.visible: boxArea.containsMouse && parent.b !== null && parent.b.reason !== undefined && parent.b.reason !== null && parent.b.reason !== ""
                    ToolTip.text: parent.b && parent.b.reason ? parent.b.reason : ""
                    ToolTip.delay: 400
                }

                // an arrow: what flows from this box to the next
                Item {
                    visible: !parent.isBox
                    anchors.fill: parent
                    readonly property bool flowing: parent.a ? parent.a.flowing : false
                    Text {
                        anchors { horizontalCenter: parent.horizontalCenter; bottom: line.top; bottomMargin: 2 }
                        width: parent.width + 6
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        text: parent.parent.a ? parent.parent.a.text : ""
                        color: parent.flowing ? Theme.textSecondary : Theme.textMuted
                        font.pixelSize: 10
                    }
                    Row {
                        id: line
                        anchors.centerIn: parent
                        spacing: parent.flowing ? 0 : 3
                        Repeater {
                            model: parent.parent.flowing ? 1 : 5
                            Rectangle {
                                width: line.parent.flowing ? 30 : 4; height: 2; y: 4
                                color: line.parent.flowing ? Theme.accent : "#666"
                            }
                        }
                        Text { text: "▸"; color: line.parent.flowing ? Theme.accent : "#666"; font.pixelSize: 11 }
                    }
                }
            }
        }
    }

    // SİM row (sim only): the world and the person, the route, the ground truth, the recording; the position line; loop
    Row {
        visible: p.root.sim
        anchors { left: parent.left; right: parent.right; top: grid.bottom; topMargin: 6 }
        spacing: 14
        Repeater {
            model: [
                "SİM · Dünya: " + settings.world + (scene.personHeight > 0 ? " · insan " + Theme.num(scene.personHeight, 2) + " m" : ""),
                "Rota: " + (scene.route !== "" ? scene.route + " " + scene.section + (scene.percent >= 0 ? " %" + scene.percent : "") : "yok"),
                "Ground truth: " + (scene.boxLive ? "sim_kutu_paylas çalışıyor" : "yok (sim_kutu_paylas çalışmıyor)"),
                "Kayıt: " + (processes.isRunning("sim_kayit") ? "sürüyor" : "yok"),
                "Konum kaynağı → Follow Target" + (mavlink.flightMode === "Follow Target" ? "" : " (kullanılmıyor)"),
                "↺ dron dönünce görüntü de döner"
            ]
            Text {
                text: modelData
                color: index === 4 && mavlink.flightMode !== "Follow Target" ? Theme.textMuted : Theme.textSecondary
                font.pixelSize: 11
            }
        }
    }
}
