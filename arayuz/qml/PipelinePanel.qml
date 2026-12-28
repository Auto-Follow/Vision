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
    readonly property int boxHeight: 92
    readonly property var ownerColors: ({ sim: "#3A9BDC", vision: "#e8c34a", follow: "#e8833a", px4: "#8c8c8c" })

    heading: "Pipeline"
    subtitle: p.root.replaying ? "kayıttan oynatma: " + (p.root.replay.deneme || "") + " · zincir kayıtlı kareleri yeniden işliyor (üstü mavi çizgili kutular) · PX4'e hiçbir şey gitmez"
            : (p.root.chainRunning ? "zincir çalışıyor · " + (p.root.chainActive ? "active mode: yön PX4'e gidiyor · " : "shadow mode · ") : p.root.chainFailed ? "zincir açılamadı: nedeni Olaylar'da · " : "zincir çalışmıyor · ")
              + "bir kutuya tıkla: içi açılır, kamerada yalnız onun çıktısı"
    bodyMargin: 8
    buttons: [
        // the preset that runs: its name, "ortak" / "kişisel" / ..., and "değişti" as an editor's title shows an
        // unsaved file (spec 12); hovering lists what changed
        Rectangle {
            objectName: "preset_badge"
            readonly property var st: p.root.presetState
            visible: st !== null
            width: badgeRow.implicitWidth + 16
            height: 24
            radius: 3
            color: badgeArea.containsMouse ? "#3a3a3a" : "#2e2e2e"
            border.color: st && st.degisti ? Theme.warn : Theme.line
            Row {
                id: badgeRow
                anchors.centerIn: parent
                spacing: 6
                Text { text: parent.parent.st ? parent.parent.st.ad : ""; color: Theme.textPrimary; font.pixelSize: 14; font.bold: true }
                Text { text: parent.parent.st ? parent.parent.st.etiket : ""; color: Theme.textMuted; font.pixelSize: 13; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    objectName: "preset_changed"
                    visible: parent.parent.st !== null && parent.parent.st.degisti === true
                    text: "● değişti"
                    color: Theme.warn
                    font.pixelSize: 13
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            MouseArea { id: badgeArea; anchors.fill: parent; hoverEnabled: true }
            ToolTip.visible: badgeArea.containsMouse
            ToolTip.text: !st ? "" : (st.degisti ? "Değişen:\n" + (st.degisen || []).map(function (d) {
                                          return d.ad + ": " + d.once + " → " + d.simdi + (d.tur === "canli" ? " (Geri al: canlı)" : " (Geri al: yeniden başlar)") }).join("\n")
                                      : "Preset dosyadaki gibi") + (st.yol ? "\n" + st.yol : "")
        },
        AfButton {
            objectName: "preset_save"
            visible: p.root.presetState !== null
            text: "Kaydet"
            fontSize: 14; implicitHeight: 24
            enabled: p.root.presetState !== null && p.root.presetState.kaydet === true
            tip: p.root.presetState && p.root.presetState.kaydet ? "Senin preset'inin üstüne yaz (Ctrl+S)" : (p.root.presetState ? p.root.presetState.kaydet_neden || "" : "")
            onClicked: p.root.savePreset()
        },
        AfButton {
            objectName: "preset_save_as"
            visible: p.root.presetState !== null
            text: "Farklı kaydet…"
            fontSize: 14; implicitHeight: 24
            tip: "Kendi adınla ~/auto-follow-kayitlar/tarifler/'e (Ctrl+Shift+S)"
            onClicked: p.root.askSaveAs()
        },
        AfButton {
            objectName: "preset_revert"
            visible: p.root.presetState !== null
            text: p.root.reverting ? "Geri alınıyor…" : "Geri al"
            fontSize: 14; implicitHeight: 24
            enabled: p.root.presetState !== null && p.root.presetState.degisti === true && !p.root.reverting && !p.root.lockedNow
            tip: "Preset'in kaydedilmiş hâline dön (değişen bloklar; yeniden başlayanlarda yön ~1–2 sn gelmeyebilir)"
            onClicked: p.root.revertPreset()
        },
        AfButton {
            id: presetButton
            objectName: "pipeline_presets"
            text: p.root.chainRunning ? "Preset: " + p.root.runningPreset + " ▾" : "Preset ▾"
            fontSize: 14; implicitHeight: 24
            chosen: presetMenu.opened
            menuOpen: presetMenu.opened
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
                    Text { text: presets.presets.length + " preset" + (presets.problems.length > 0 ? " · " + presets.problems[0] : ""); color: Theme.textMuted; font.pixelSize: 13 }
                    Repeater {
                        model: presets.presets
                        Column {
                            // the two groups (spec 12): git's presets ("ortak"), then one's own ("kişisel")
                            readonly property bool firstOfGroup: index === 0 || presets.presets[index - 1].source !== modelData.source
                            Text {
                                visible: parent.firstOfGroup
                                topPadding: index === 0 ? 2 : 8
                                text: modelData.source === "git" ? "Ortak (repoda)" : "Kişisel (~/auto-follow-kayitlar/tarifler/)"
                                color: Theme.textSecondary; font.pixelSize: 13; font.bold: true
                            }
                        Rectangle {
                            objectName: "preset_" + modelData.name
                            opacity: modelData.hidden ? 0.5 : 1
                            width: 504; height: 36; radius: 3
                            color: presetArea.containsMouse || presetMenu.chosen === modelData ? "#3a3a3a" : "transparent"
                            Column {
                                anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                                Text {
                                    text: (p.root.runningPreset === modelData.name ? "● " : "") + modelData.name
                                          + (modelData.profile === "pi" ? " (Pi)" : "")
                                          // a playback has no mode: nothing goes to PX4
                                          + (p.root.replaying ? "" : " · " + (modelData.mode === "etkin" ? "active" : "shadow") + " mode'da başlar")
                                    color: Theme.textPrimary; font.pixelSize: 14; font.bold: p.root.runningPreset === modelData.name
                                }
                                Text { width: 490; elide: Text.ElideRight; text: modelData.hidden ? "git'teki aynı adlı preset açılır (bu dosya: " + modelData.file + ")" : modelData.description; color: Theme.textMuted; font.pixelSize: 13 }
                            }
                            MouseArea { id: presetArea; anchors.fill: parent; hoverEnabled: true; onClicked: presetMenu.chosen = modelData }
                        }
                        }
                    }
                    // what choosing it changes (design §4.7)
                    Column {
                        visible: presetMenu.chosen !== null
                        spacing: 2
                        topPadding: 6
                        // in a playback the frames stay the recording's and nothing is sent: those two slots do not change
                        readonly property var changes: (presetMenu.chosen ? presets.changes(presetMenu.chosen, vision.packet) : [])
                                                       .filter(function (c) { return !p.root.replaying || (c.slot !== "kare_kaynagi" && c.slot !== "gonderici") })
                        Text {
                            objectName: "preset_heading"
                            text: !presetMenu.chosen ? "" : p.root.replaying ? presetMenu.chosen.name + " ile aynı kayıt aynı kareden oynatılır; ne değişir:"
                                  : p.root.chainRunning ? presetMenu.chosen.name + " seçilirse ne değişir:" : presetMenu.chosen.name + ": zincir bununla başlar"
                            color: Theme.textSecondary; font.pixelSize: 14; font.bold: true
                        }
                        Repeater {
                            model: p.root.chainRunning ? parent.changes : []
                            Text {
                                text: "· " + pipeline.slotNameOf(modelData.slot) + ": " + modelData.now + " → " + modelData.then
                                      + (p.root.replaying ? "" : (catalog.cards[modelData.slot] || {}).swap === "live" ? " (canlı)" : " (yeniden başlar ~1–2 sn)")
                                color: Theme.textPrimary; font.pixelSize: 14
                            }
                        }
                        Text { visible: p.root.chainRunning && parent.changes.length === 0; text: "blokların seçenekleri aynı kalır"; color: Theme.textMuted; font.pixelSize: 14 }
                        AfButton {
                            objectName: "preset_apply"
                            text: p.root.replaying ? "Kaydı bununla oynat" : p.root.chainRunning ? "Zinciri bununla yeniden başlat" : "Başlat"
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
            text: "Durdur"; danger: true; fontSize: 14; implicitHeight: 24
            tip: "Zincire Ctrl+C (SIGINT): vision_zinciri'yi terminalde durdurmakla aynı"
            onClicked: p.root.stopChain()
        }
    ]
    implicitHeight: 36 + (twoRows ? 2 * boxHeight + 4 : boxHeight) + (root.sim ? 30 : 0) + bodyMargin + 2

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
                    // the owner's colour at the left edge (blue us, yellow Vision's team, orange follow mode, grey PX4)
                    Rectangle { width: 4; height: parent.height; radius: 2; color: parent.b ? p.ownerColors[parent.b.owner] || "#8c8c8c" : "transparent" }
                    // a playback: the chain's own blocks run again on the recorded frames (spec 8b)
                    Rectangle { visible: parent.b !== undefined && parent.b !== null && parent.b.rerun === true; x: 4; width: parent.width - 8; height: 2; color: Theme.accent }
                    Column {
                        anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 8; rightMargin: 3; topMargin: 5 }
                        spacing: 1
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: parent.parent.b ? parent.parent.b.order + " · " + parent.parent.b.name : ""
                            color: Theme.textPrimary; font.bold: true; font.pixelSize: 14
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: parent.parent.b ? parent.parent.b.optionText : ""
                            color: Theme.textSecondary; font.pixelSize: 13
                        }
                        Row {
                            spacing: 5
                            width: parent.width
                            Rectangle {
                                y: 4; width: 8; height: 8; radius: 4
                                color: parent.parent.parent.b ? Theme.levelColor(parent.parent.parent.b.level) : Theme.grey
                            }
                            Text {
                                id: liveLine
                                objectName: parent.parent.parent.b ? "box_live_" + parent.parent.parent.b.slot : ""
                                width: parent.width - 13
                                elide: Text.ElideRight
                                text: parent.parent.parent.b ? parent.parent.parent.b.brief || parent.parent.parent.b.live : ""
                                color: Theme.textPrimary; font.pixelSize: 13
                            }
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            text: parent.parent.b ? parent.parent.b.metrics : ""
                            color: parent.parent.b && parent.parent.b.metricsWarning ? Theme.warn
                                   : parent.parent.b && parent.parent.b.groundTruth ? "#c58cff" : Theme.textMuted
                            font.pixelSize: 13
                        }
                    }
                    MouseArea {
                        id: boxArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: p.root.openBlock(parent.b.slot)
                    }
                    // the reason of a stop, else the whole live line where the box shows it shortened
                    readonly property string tip: !parent.b ? "" : parent.b.reason ? parent.b.reason
                                                  : parent.b.live && (liveLine.truncated || liveLine.text !== parent.b.live) ? parent.b.live : ""
                    ToolTip.visible: boxArea.containsMouse && tip !== ""
                    ToolTip.text: tip
                    ToolTip.delay: 400
                }

                // an arrow: what flows from this box to the next
                Item {
                    visible: !parent.isBox
                    anchors.fill: parent
                    readonly property bool flowing: parent.a ? parent.a.flowing : false
                    // "hız isteği 3,4 m/s": the number is below the line (all of it does not fit above)
                    readonly property var speed: parent.a ? parent.a.text.match(/^(.*) (\S+ m\/s)$/) : null
                    Text {
                        anchors { horizontalCenter: parent.horizontalCenter; bottom: line.top; bottomMargin: 2 }
                        width: parent.width + 6
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        text: parent.speed ? parent.speed[1] : parent.parent.a ? parent.parent.a.text : ""
                        color: parent.flowing ? Theme.textSecondary : Theme.textMuted
                        font.pixelSize: 13
                    }
                    Text {
                        anchors { horizontalCenter: parent.horizontalCenter; top: line.bottom }
                        visible: parent.speed !== null
                        // one line: from 10 m/s on it has no decimal (Pipeline)
                        text: parent.speed ? parent.speed[2] : ""
                        color: parent.flowing ? Theme.textSecondary : Theme.textMuted
                        font.pixelSize: 13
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
                        Text { text: "▸"; color: line.parent.flowing ? Theme.accent : "#666"; font.pixelSize: 13 }
                    }
                    // does what this arrow carries arrive at the next block? green coming, orange late,
                    // grey missing (BlockIo: the next block's input as it reports it, else this block's output); the
                    // tooltip says the expected and the measured rate and how old it is
                    readonly property int fresh: parent.a && parent.a.fresh !== undefined ? parent.a.fresh : -1
                    Rectangle {
                        objectName: parent.parent.isBox ? "" : "arrow_lamp_" + (index - 1) / 2
                        visible: parent.fresh >= 0
                        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 4 }
                        width: 8; height: 8; radius: 4
                        color: parent.fresh === 0 ? Theme.good : parent.fresh === 1 ? Theme.warn : Theme.grey
                    }
                    // what it carries, as the cards name it (20.12: "hedef yönü (AF_LOS) · MAVLink 2 DEBUG_FLOAT_ARRAY,
                    // UDP 14540"; the real flight's carrier off the sim); an arrow no card names keeps its text
                    readonly property string label: !parent.a || !parent.a.label ? ""
                                                    : !p.root.sim && parent.a.labelReal ? parent.a.labelReal : parent.a.label
                    MouseArea { id: arrowArea; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                    ToolTip.visible: arrowArea.containsMouse && (fresh >= 0 || label !== "")
                    ToolTip.text: !parent.a ? "" : (label !== "" ? label : parent.a.text)
                                                   + (fresh >= 0 ? (label !== "" ? "\n" : " · ") + parent.a.freshText + (parent.a.freshTip ? "\n" + parent.a.freshTip : "") : "")
                    ToolTip.delay: 300
                }
            }
        }
    }

    // SİM row (sim only) and the position line (m06 Adım 51; spec requirement 6): every box is a chip — status dot,
    // name, live summary (SimBlocks, five times a second); one click opens its card. The position line (Konum kaynağı →
    // Follow Target) is faint unless the flight mode is Follow Target. The loop line last, when there is room.
    component SimChip: Rectangle {
        id: chip
        property var c: null
        property real maxWidth: 220
        readonly property real want: 18 + 13 + 5 + chipName.implicitWidth + chipLive.implicitWidth   // with its whole text
        readonly property bool chosen: c !== null && p.root.isShown("blocks") && p.root.selectedBlock === c.slot
        objectName: c ? "sim_" + c.slot : ""
        height: 22
        radius: 11
        width: Math.min(chipRow.implicitWidth + 18, maxWidth)
        color: chipArea.containsMouse ? "#333" : "#2b2b2b"
        border.width: chosen ? 2 : 1
        border.color: chosen ? Theme.accent : c && c.truthSource ? "#8a5fc0" : "#3a3a3a"
        Row {
            id: chipRow
            x: 9
            spacing: 5
            // one baseline for all chips: "◆" comes from another font, whose taller line moved the words beside it
            Rectangle { y: 7; width: 8; height: 8; radius: 4; color: chip.c ? Theme.levelColor(chip.c.level) : Theme.grey }
            Text {
                id: chipName
                y: 15 - baselineOffset
                text: chip.c ? (chip.c.truthSource ? "◆ " : "") + chip.c.chipName : ""
                color: chip.c && chip.c.truthSource ? "#c58cff" : Theme.textSecondary
                font.pixelSize: 13
                font.bold: true
            }
            Text {
                id: chipLive
                objectName: chip.c ? "sim_live_" + chip.c.slot : ""
                y: 15 - baselineOffset
                width: Math.max(0, Math.min(implicitWidth, chip.maxWidth - 18 - 13 - chipName.implicitWidth - 5))
                elide: Text.ElideRight
                text: chip.c ? chip.c.live : ""
                color: chip.c && chip.c.groundTruth ? "#c58cff" : Theme.textPrimary
                font.pixelSize: 13
            }
        }
        MouseArea {
            id: chipArea
            anchors.fill: parent
            hoverEnabled: true
            onClicked: p.root.openBlock(chip.c.slot === "follow_target" ? "takip_modu" : chip.c.slot)
        }
        ToolTip.visible: chipArea.containsMouse && c !== null
        ToolTip.delay: 400
        ToolTip.text: c ? c.name + (c.order ? " · " + c.order : "") + "\n" + c.live + (c.metrics ? "\n" + c.metrics : "")
                          + (c.reason && c.reason !== "" && c.live.indexOf(c.reason) < 0 ? "\n" + c.reason : "")
                          + (c.program ? "\nkomut: " + c.program : "") : ""
    }
    Item {
        id: simRow
        visible: p.root.sim
        anchors { left: parent.left; right: parent.right; top: grid.bottom; topMargin: 6 }
        height: 22
        readonly property var chips: p.root.simChips
        readonly property bool showLoop: !p.twoRows
        // six chips share what the labels leave; the room a short chip does not need goes to the long ones
        readonly property real chipMax: {
            var left = width - simLabel.implicitWidth - lineLabel.implicitWidth - arrowLabel.implicitWidth
                       - (showLoop ? loopLabel.implicitWidth + 8 : 0) - 10 * 6
            var wants = [chipSource.want, chipTarget.want]
            for (var i = 0; i < simChipRepeater.count; i++) { var it = simChipRepeater.itemAt(i); if (it) wants.push(it.want) }
            wants.sort(function (a, b) { return a - b })
            for (var n = wants.length; n > 1 && wants[wants.length - n] <= left / n; n--) left -= wants[wants.length - n]
            return Math.max(110, left / n)
        }
        function chipOf(slot) {
            for (var i = 0; i < chips.length; i++) { if (chips[i].slot === slot) return chips[i] }
            return null
        }
        Row {
            spacing: 6
            Text { id: simLabel; y: 4; text: "SİM"; color: Theme.textMuted; font.pixelSize: 13; font.bold: true }
            Repeater {
                id: simChipRepeater
                model: ["dunya_insan", "rota", "ground_truth", "kayit"]
                SimChip { c: simRow.chipOf(modelData); maxWidth: simRow.chipMax }
            }
            Text { id: lineLabel; y: 4; leftPadding: 6; text: "Konum hattı"; color: Theme.textMuted; font.pixelSize: 13 }
            SimChip {
                id: chipSource
                readonly property bool faint: c !== null && simRow.chipOf("follow_target") !== null && simRow.chipOf("follow_target").level === 1
                c: simRow.chipOf("konum_kaynagi"); maxWidth: simRow.chipMax; opacity: faint ? 0.6 : 1
            }
            Text {
                id: arrowLabel
                y: 3; text: "→"; color: Theme.textMuted; font.pixelSize: 14
                // the position line's arrow: what Konum kaynağı sends, as its card names it (none: no tip)
                readonly property var names: (catalog.cards, blockIo.endLabelOf("konum_kaynagi", "output"))
                readonly property string tip: !names.label ? "" : !p.root.sim && names.labelReal ? names.labelReal : names.label
                MouseArea { id: lineArrowArea; anchors.fill: parent; anchors.margins: -4; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                ToolTip.visible: lineArrowArea.containsMouse && tip !== ""
                ToolTip.text: tip
                ToolTip.delay: 300
            }
            SimChip {
                id: chipTarget
                c: simRow.chipOf("follow_target"); maxWidth: simRow.chipMax; opacity: c !== null && c.level === 1 ? 0.6 : 1
            }
            Text {
                id: loopLabel
                visible: simRow.showLoop
                y: 4; leftPadding: 8
                text: "↺ dron dönünce görüntü de döner"
                color: Theme.textMuted; font.pixelSize: 13
            }
        }
    }
}
