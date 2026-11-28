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
    subtitle: (p.root.chainRunning ? "zincir çalışıyor · " + (p.root.chainActive ? "active mode: yön PX4'e gidiyor · " : "shadow mode · ") : "zincir çalışmıyor · ")
              + "bir kutuya tıkla: içi açılır, kamerada yalnız onun çıktısı"
    bodyMargin: 8
    buttons: [
        AfButton {
            id: presetButton
            objectName: "pipeline_presets"
            text: p.root.chainRunning ? "Preset: " + p.root.runningPreset + " ▾" : "Preset ▾"
            fontSize: 12; implicitHeight: 24
            chosen: presetMenu.opened
            tip: "Bütün blokların seçeneklerinin adlı listesi; seçince önce ne değişeceği görünür"
            onClicked: presetMenu.opened ? presetMenu.close() : presetMenu.open()
            Popup {
                id: presetMenu
                objectName: "preset_menu"
                property var chosen: null
                y: presetButton.height + 6
                x: presetButton.width - width
                width: 520
                padding: 8
                margins: 8
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                onClosed: chosen = null
                background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
                contentItem: Column {
                    spacing: 2
                    Text { text: presets.presets.length + " preset" + (presets.problems.length > 0 ? " · " + presets.problems[0] : ""); color: Theme.textMuted; font.pixelSize: 11 }
                    Repeater {
                        model: presets.presets
                        Rectangle {
                            objectName: "preset_" + modelData.name
                            width: 504; height: 36; radius: 3
                            color: presetArea.containsMouse || presetMenu.chosen === modelData ? "#3a3a3a" : "transparent"
                            Column {
                                anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                                Text {
                                    text: (p.root.runningPreset === modelData.name ? "● " : "") + modelData.name
                                          + (modelData.profile === "pi" ? " (Pi)" : "") + " · " + (modelData.mode === "etkin" ? "active" : "shadow") + " mode'da başlar"
                                    color: Theme.textPrimary; font.pixelSize: 12; font.bold: p.root.runningPreset === modelData.name
                                }
                                Text { width: 490; elide: Text.ElideRight; text: modelData.description; color: Theme.textMuted; font.pixelSize: 11 }
                            }
                            MouseArea { id: presetArea; anchors.fill: parent; hoverEnabled: true; onClicked: presetMenu.chosen = modelData }
                        }
                    }
                    // what choosing it changes (design §4.7)
                    Column {
                        visible: presetMenu.chosen !== null
                        spacing: 2
                        topPadding: 6
                        readonly property var changes: presetMenu.chosen ? presets.changes(presetMenu.chosen, vision.packet) : []
                        Text {
                            text: presetMenu.chosen ? (p.root.chainRunning ? presetMenu.chosen.name + " seçilirse ne değişir:" : presetMenu.chosen.name + ": zincir bununla başlar") : ""
                            color: Theme.textSecondary; font.pixelSize: 12; font.bold: true
                        }
                        Repeater {
                            model: p.root.chainRunning ? parent.changes : []
                            Text {
                                text: "· " + pipeline.slotNameOf(modelData.slot) + ": " + modelData.now + " → " + modelData.then
                                      + ((catalog.cards[modelData.slot] || {}).swap === "live" ? " (canlı)" : " (yeniden başlar ~1–2 sn)")
                                color: Theme.textPrimary; font.pixelSize: 12
                            }
                        }
                        Text { visible: p.root.chainRunning && parent.changes.length === 0; text: "blokların seçenekleri aynı kalır"; color: Theme.textMuted; font.pixelSize: 12 }
                        AfButton {
                            objectName: "preset_apply"
                            text: p.root.chainRunning ? "Zinciri bununla yeniden başlat" : "Başlat"
                            primary: true
                            enabled: !p.root.lockedNow
                            onClicked: { var c = presetMenu.chosen; presetMenu.close(); p.root.switchPreset(c) }
                        }
                    }
                }
            }
        },
        AfButton {
            objectName: "pipeline_stop"
            visible: p.root.chainRunning
            enabled: !p.root.lockedNow
            text: "Durdur"; danger: true; fontSize: 12; implicitHeight: 24
            tip: "Zincire Ctrl+C (SIGINT): vision_zinciri'yi terminalde durdurmakla aynı"
            onClicked: p.root.stopChain()
        }
    ]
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

    // SİM row (sim only) and the position line: each one opens its own card (m06's catalogue); the loop line last
    Row {
        visible: p.root.sim
        anchors { left: parent.left; right: parent.right; top: grid.bottom; topMargin: 6 }
        spacing: 10
        Text { text: "SİM"; color: Theme.textMuted; font.pixelSize: 11; font.bold: true }
        Repeater {
            model: ["dunya_insan", "rota", "ground_truth", "kayit", "konum_kaynagi"]
            Text {
                objectName: "sim_" + modelData
                text: (catalog.cards[modelData] ? catalog.cards[modelData].name : modelData) + ": " + p.root.simRowText(modelData)
                color: modelData === "konum_kaynagi" && mavlink.flightMode !== "Follow Target" ? Theme.textMuted
                       : chipArea.containsMouse ? Theme.textPrimary : Theme.textSecondary
                font.pixelSize: 11
                font.underline: chipArea.containsMouse
                MouseArea { id: chipArea; anchors.fill: parent; hoverEnabled: true; onClicked: p.root.openBlock(modelData) }
            }
        }
        Text { text: "↺ dron dönünce görüntü de döner"; color: Theme.textMuted; font.pixelSize: 11 }
    }
}
