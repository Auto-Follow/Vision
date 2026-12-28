// Kayıtlar (spec 8, task group 6): the trial folders sim_kayit wrote, newest first, read on a worker thread (Records).
// A click selects one trial, Ctrl+click or the box adds one more (as in a file manager); the buttons act on the
// selection. Opening uses the desktop's own programs; the interface deletes, moves and writes nothing in these folders.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: rc
    property var root
    property var selected: []          // trial folders, in the order they were selected
    // one trial chosen: a recorded comparison in a block's card runs on it (spec 8b)
    onSelectedChanged: rc.root.chosenTrial = selected.length === 1 ? selected[0] : ""
    readonly property var first: selected.length > 0 ? records.trial(selected[0]) : ({})
    readonly property int count: selected.length
    // the comparison of the selected trials: the newest one made here, else one made before
    // the buttons only for files that are there: the listed folder's own pdf / html / video / plot flags
    readonly property var comparison: {
        var r = rc.root.compareResult
        var listed = records.comparisons          // the list's changes re-evaluate this
        if (r.folder && r.folders && r.folders.length === count && r.folders.every(function (f) { return rc.selected.indexOf(f) >= 0 })) {
            var made = records.comparisonAt(r.folder)
            return made.path ? made : { path: r.folder, pdf: false, html: false, video: false, plot: false }
        }
        return count >= 2 && listed.length >= 0 ? records.comparisonOf(selected) : ({})
    }
    readonly property bool comparing: records.jobs.indexOf("sim_karsilastir") >= 0
    property int tick: 0
    Timer { interval: 1000; repeat: true; running: rc.comparing; onTriggered: rc.tick++ }

    function isSelected(folder) { return selected.indexOf(folder) >= 0 }
    function select(folder, add) {
        var s = add ? selected.slice() : []
        var i = s.indexOf(folder)
        if (add && i >= 0) s.splice(i, 1); else if (i < 0) s.push(folder)
        selected = s
    }
    // a vanished folder leaves the selection
    Connections {
        target: records
        function onChanged() { rc.selected = rc.selected.filter(function (f) { return records.trial(f).folder !== undefined }) }
    }
    function num(x, digits, unit) { return x === undefined || x < 0 ? "—" : Theme.num(x, digits) + unit }
    function duration(s) {
        if (s === undefined || s < 0) return "—"
        var m = Math.floor(s / 60)
        return m + ":" + ("0" + Math.floor(s % 60)).slice(-2)
    }
    // on a narrow window the last column (a note; its whole text is in its tooltip) gives way first, down to 165
    // ("özet yok (Özeti aç yazar)" whole), then "Yön kaynağı · model" down to 180: the row fits 1370 pixels unscrolled.
    // On a wide one the source and model take what is left. 915: the other columns
    readonly property int noteW: Math.max(165, Math.min(260, width - 915 - 240))
    readonly property int sourceW: Math.max(180, Math.min(460, width - 915 - noteW))
    readonly property var columns: [
        { title: "", w: 26 }, { title: "Ad", w: 177 }, { title: "Tarih", w: 132 }, { title: "Süre", w: 58 },
        { title: "İnsan hızı", w: 96 },
        { title: "Yön kaynağı · model", w: sourceW }, { title: "Takip modu", w: 120 }, { title: "Yarı görünür kare", w: 126 },
        { title: "Uzaklık", w: 76 }, { title: "Takipten çıkış", w: 104 }, { title: "", w: noteW }
    ]

    ColumnLayout {
        anchors.fill: parent
        spacing: 4

        // the buttons: what can be done with the selection
        Flow {
            Layout.fillWidth: true
            spacing: 6
            AfButton {
                objectName: "rec_summary"; text: "Özeti aç"; enabled: rc.count === 1
                tip: rc.first.hasSummaryText ? "ozet.txt" : "özet henüz yok: önce yazılır (sim_ozet), sonra açılır"
                onClicked: rc.root.openSummary(rc.first)
            }
            AfButton {
                objectName: "rec_summary_again"; text: "Özeti yeniden yaz"
                visible: rc.count === 1 && rc.first.hasSummaryText === true
                enabled: rc.first.folder !== records.activeFolder
                tip: "özet denemenin dosyalarından baştan hesaplanır (sim_ozet), eskisinin üstüne yazılır; sim güncellenince eklenen ölçüler eski denemeye de gelir"
                onClicked: rc.root.openSummary(rc.first, true)
            }
            // The follow mode's analysis of the trial's AUTO FOLLOW: only when the one selected trial has it (ozet
            // writes it)
            AfButton {
                objectName: "rec_follow_analysis"; text: "Takip analizini aç"; visible: rc.count === 1 && rc.first.hasFollowAnalysis === true
                tip: "Takip modunun günlük analizi (af_log_analiz.py): AUTO FOLLOW bölümleri, durum geçişleri"
                onClicked: rc.root.openPath(rc.first.folder + "/af_log_analiz.txt", "Takip analizi")
            }
            AfButton { objectName: "rec_folder"; text: "Klasörü aç"; enabled: rc.count === 1; onClicked: rc.root.openPath(rc.first.folder, "Klasör") }
            Row {
                spacing: 1
                AfButton {
                    objectName: "rec_replay"; text: "Kayıttan oynat…"; enabled: rc.count === 1 && rc.first.hasVideo === true
                    tip: rc.count === 1 && !rc.first.hasVideo ? "bu denemede kamera videosu yok" : "zincir bu denemenin kareleriyle uçmadan yeniden çalışır"
                    onClicked: rc.root.askReplay(rc.first)
                }
                // the same with another preset than the flight's: to try one on a flight, or when the flight's model is
                // not on this computer
                AfButton {
                    id: replayWith
                    objectName: "rec_replay_with"; text: "▾"; leftPadding: 7; rightPadding: 7
                    enabled: rc.count === 1 && rc.first.hasVideo === true && presets.presets.length > 0
                    chosen: replayMenu.opened; menuOpen: replayMenu.opened
                    tip: "başka bir preset'le oynat"
                    onClicked: replayMenu.opened ? replayMenu.close() : replayMenu.open()
                    Popup {
                        id: replayMenu
                        objectName: "replay_with_menu"
                        y: replayWith.height + 6
                        width: 520
                        height: Math.min(implicitHeight, rc.root.height - 40)
                        padding: 8
                        margins: 8
                        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                        background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
                        contentItem: ListView {
                            implicitHeight: contentHeight
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            ScrollBar.vertical: ScrollBar { }
                            model: presets.presets
                            header: Text { height: 22; text: "Kayıt hangi preset'le oynatılsın? (●: uçuştaki)"; color: Theme.textSecondary; font.pixelSize: 13; font.bold: true }
                            delegate: Rectangle {
                                objectName: "replay_with_" + modelData.name + (modelData.source === "git" ? "" : "_own")
                                readonly property bool flown: !modelData.hidden && modelData.name === rc.first.preset
                                width: 504; height: 36; radius: 3
                                color: replayPresetArea.containsMouse ? "#3a3a3a" : "transparent"
                                Column {
                                    anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                                    Text {
                                        width: 484; elide: Text.ElideRight
                                        text: (parent.parent.flown ? "● " : "") + modelData.name + (modelData.profile === "pi" ? " (Pi)" : "") + (modelData.source === "git" ? "" : " · kişisel")
                                        color: Theme.textPrimary; font.pixelSize: 14; font.bold: parent.parent.flown
                                    }
                                    Text { width: 484; elide: Text.ElideRight; text: modelData.description; color: Theme.textMuted; font.pixelSize: 13 }
                                }
                                MouseArea { id: replayPresetArea; anchors.fill: parent; hoverEnabled: true; onClicked: { rc.root.askReplay(rc.first, modelData); replayMenu.close() } }
                            }
                        }
                    }
                }
            }
            AfButton {
                objectName: "rec_compare"; text: rc.comparing ? "Karşılaştırılıyor… " + Math.floor(Math.max(0, records.jobSeconds("sim_karsilastir") + rc.tick * 0)) + " sn"
                                                               : "Karşılaştır" + (rc.count >= 2 ? " (" + rc.count + ")" : "")
                enabled: rc.count >= 2 && rc.count <= 3 && !rc.comparing
                tip: "iki ya da üç denemeyi seç (Ctrl+tık): rapor, grafikler ve yan yana video yazılır (sim_karsilastir)"
                onClicked: rc.root.compareTrials(rc.selected)
            }
            // sim_karsilastir clears its folder first: without the video it would delete the one made before
            AfButton {
                objectName: "rec_compare_fast"; text: "Videosuz karşılaştır"; visible: rc.count >= 2 && rc.count <= 3
                enabled: !rc.comparing && rc.comparison.video !== true
                tip: rc.comparison.video === true ? "bu karşılaştırmanın videosu zaten var; videosuz yazmak onu silerdi"
                                                  : "yalnız rapor ve grafikler: yan yana video yazılmadığı için daha çabuk biter"
                onClicked: rc.root.compareTrials(rc.selected, true)
            }
            Rectangle { width: 1; height: 28; color: Theme.line }
            AfButton {
                objectName: "rec_report"; text: "Raporu aç"; enabled: rc.comparison.pdf === true || rc.comparison.html === true
                onClicked: rc.root.openPath(rc.comparison.path + (rc.comparison.pdf ? "/rapor.pdf" : "/rapor.html"), "Rapor")
            }
            AfButton { objectName: "rec_video"; text: "Yan yana videoyu aç"; enabled: rc.comparison.video === true
                       onClicked: rc.root.openPath(rc.comparison.path + "/yan_yana.mp4", "Yan yana video") }
            AfButton { objectName: "rec_plot"; text: "PlotJuggler'da aç"; enabled: rc.comparison.plot === true
                       onClicked: rc.root.openPlotJuggler(rc.comparison.path) }
            Text {
                height: 28
                verticalAlignment: Text.AlignVCenter
                text: rc.comparison.path ? "karşılaştırma: " + settings.shortPath(rc.comparison.path)
                      : rc.count >= 2 ? "bu denemelerin karşılaştırması yok" : "seç: tık · birden çok: Ctrl+tık"
                color: Theme.textMuted
                font.pixelSize: 14
                elide: Text.ElideMiddle
                width: Math.min(implicitWidth, 420)
            }
        }

        // the table
        Flickable {
            id: table
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: Math.max(width, header.width)
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar { policy: header.width > table.width ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

            Row {
                id: header
                height: 20
                Repeater {
                    model: rc.columns
                    Text { width: modelData.w; text: modelData.title; color: Theme.textMuted; font.pixelSize: 14; elide: Text.ElideRight }
                }
            }
            ListView {
                id: list
                objectName: "records_list"
                anchors { top: header.bottom; bottom: parent.bottom }
                width: table.contentWidth
                clip: true
                model: records.trials
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { }
                delegate: Rectangle {
                    id: rowItem
                    objectName: "record_row_" + index
                    readonly property var t: modelData
                    readonly property bool chosen: rc.isSelected(t.folder)
                    readonly property bool recordingNow: t.active && rc.root.recording   // the link alone may be a dead one's
                    width: list.width
                    height: 24
                    color: chosen ? Theme.accentDark : rowArea.containsMouse ? "#303030" : "transparent"
                    MouseArea {
                        id: rowArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: function (mouse) { rc.select(rowItem.t.folder, (mouse.modifiers & Qt.ControlModifier) !== 0) }
                    }
                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        Item {
                            width: rc.columns[0].w; height: 24
                            Rectangle {
                                objectName: "record_check_" + index
                                anchors.centerIn: parent
                                width: 14; height: 14; radius: 2
                                color: rowItem.chosen ? Theme.accent : "transparent"
                                border.color: rowItem.chosen ? Theme.accent : Theme.line
                                Text { anchors.centerIn: parent; text: rowItem.chosen ? "✓" : ""; color: "white"; font.pixelSize: 13 }
                                MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: rc.select(rowItem.t.folder, true) }
                            }
                        }
                        Text {
                            width: rc.columns[1].w; height: 24; verticalAlignment: Text.AlignVCenter; rightPadding: 8; elide: Text.ElideRight; font.pixelSize: 14
                            text: (rowItem.recordingNow ? "● " : "") + rowItem.t.name
                            color: rowItem.recordingNow ? Theme.bad : Theme.textPrimary
                            ToolTip.visible: nameTip.containsMouse; ToolTip.text: rowItem.t.dir + (rowItem.t.purpose ? "\n" + rowItem.t.purpose : "")
                            MouseArea { id: nameTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                        }
                        Text { width: rc.columns[2].w; height: 24; verticalAlignment: Text.AlignVCenter; text: rowItem.t.when; color: Theme.textSecondary; font.pixelSize: 14 }
                        Text { objectName: "record_duration_" + index; width: rc.columns[3].w; height: 24; verticalAlignment: Text.AlignVCenter; text: rowItem.recordingNow ? "sürüyor" : rc.duration(rowItem.t.durationS); color: Theme.textSecondary; font.pixelSize: 14 }
                        // the person's chosen speed on the route (ozet), else of the whole recording (the card)
                        Text {
                            objectName: "record_speed_" + index
                            width: rc.columns[4].w; height: 24; verticalAlignment: Text.AlignVCenter; rightPadding: 8; elide: Text.ElideRight; font.pixelSize: 14
                            text: rowItem.t.personSpeed || "—"
                            color: rowItem.t.personSpeedChanged ? Theme.warn : Theme.textPrimary
                            ToolTip.visible: !!rowItem.t.personSpeedTip && speedTip.containsMouse; ToolTip.text: rowItem.t.personSpeedTip || ""
                            MouseArea { id: speedTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                        }
                        Text {
                            width: rc.columns[5].w; height: 24; verticalAlignment: Text.AlignVCenter; rightPadding: 8; elide: Text.ElideRight; font.pixelSize: 14; color: Theme.textPrimary
                            objectName: "record_source_" + index
                            text: [rowItem.t.source, rowItem.t.preset, rowItem.t.model].filter(function (x) { return !!x }).join(" · ") || "—"
                            ToolTip.visible: truncated && sourceTip.containsMouse; ToolTip.text: text
                            MouseArea { id: sourceTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                        }
                        Text {
                            width: rc.columns[6].w; height: 24; verticalAlignment: Text.AlignVCenter; rightPadding: 8; elide: Text.ElideRight; text: rowItem.t.follower || "—"; color: Theme.textPrimary; font.pixelSize: 14
                            ToolTip.visible: truncated && followerTip.containsMouse; ToolTip.text: text
                            MouseArea { id: followerTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                        }
                        Text { width: rc.columns[7].w; height: 24; verticalAlignment: Text.AlignVCenter; text: rowItem.t.halfInView < 0 ? "—" : "%" + Theme.num(rowItem.t.halfInView, 1); color: Theme.textPrimary; font.pixelSize: 14 }
                        Text { width: rc.columns[8].w; height: 24; verticalAlignment: Text.AlignVCenter; text: rc.num(rowItem.t.distance, 1, " m"); color: Theme.textPrimary; font.pixelSize: 14 }
                        Text {
                            width: rc.columns[9].w; height: 24; verticalAlignment: Text.AlignVCenter; font.pixelSize: 14
                            text: rowItem.t.drops < 0 ? "—" : rowItem.t.drops + (rowItem.t.dropsManual > 0 ? " (" + (rowItem.t.dropsManual === rowItem.t.drops ? "elle" : rowItem.t.dropsManual + " elle") + ")" : "")
                            color: rowItem.t.drops > rowItem.t.dropsManual ? Theme.warn : Theme.textPrimary
                        }
                        Text {
                            width: rc.columns[10].w; height: 24; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; font.pixelSize: 14
                            objectName: "record_note_" + index
                            readonly property bool late: !rowItem.recordingNow && rowItem.t.videoWarning !== ""
                            text: rowItem.recordingNow ? "kayıt sürüyor"
                                  : [rowItem.t.problem, rowItem.t.videoWarning,
                                     rowItem.t.problem !== "" ? "" : !rowItem.t.hasSummary ? "özet yok (Özeti aç yazar)" : !rowItem.t.hasVideo ? "video yok" : ""]
                                    .filter(function (x) { return x !== "" }).join(" · ")
                            color: rowItem.t.problem !== "" || late ? Theme.warn : Theme.textMuted
                            ToolTip.visible: (truncated || late) && noteTip.containsMouse
                            ToolTip.text: text + (late ? "\n" + rc.root.lateVideoText : "")
                            MouseArea { id: noteTip; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                        }
                    }
                }
                Text {
                    visible: records.loadedOnce && list.count === 0
                    width: table.width
                    wrapMode: Text.WordWrap
                    text: "Henüz kayıt yok: " + settings.shortPath(records.root) + "/ boş ya da yok. Şeritteki ● Kayıt bir denemeyi "
                          + "oraya tek klasör olarak yazar (deneme.yaml, px4.ulg, kamera.mkv, CSV'ler, ozet.json)."
                    color: Theme.textMuted
                    font.pixelSize: 14
                }
            }
        }

        // the disk, the reading, a problem
        Text {
            objectName: "records_disk"
            Layout.fillWidth: true
            elide: Text.ElideRight
            font.pixelSize: 14
            readonly property double used: records.trialBytes + Math.max(0, records.gazeboBytes)
            text: (records.trialBytes < 0 ? "disk ölçülüyor…"
                   : "kayıtlar " + Theme.num(records.trialBytes / 1e9, 2) + " GB · Gazebo kayıtları " + Theme.num(Math.max(0, records.gazeboBytes) / 1e9, 2)
                     + " GB / " + Theme.num(records.diskLimit / 1e9, 0) + " GB" + (records.diskWarning ? " · sınır aşıldı: eski denemeleri taşı ya da sil (arayüz silmez)" : ""))
                  + " · " + list.count + " deneme" + (records.loading ? " · okunuyor…" : "") + (records.problem !== "" ? " · " + records.problem : "")
            color: records.diskWarning || records.problem !== "" ? Theme.warn : Theme.textMuted
        }
    }
}
