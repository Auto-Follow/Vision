// "Arkada çalışanlar" (05.12; spec 1, its 05.12 item): the questions and the steps of the easy shutdown, in the
// confirmation's look (QGC's dark theme, v2). Only in the sim mode (main.qml).
//  - askApp(): the window is closed (its ×, Ctrl+Q) while something runs: the list, Hepsini durdur ve kapat (the
//    default: Enter), Açık bırak ve kapat (as before: nothing stops), Vazgeç (Esc: the window stays).
//  - askLeftovers(): at the opening, PX4 is missing while what an earlier session left still runs: Durdur, Bırak (Esc).
//  - run(purpose, quit): the steps as they go (bekliyor; Ctrl+C and its seconds; SIGTERM; ✓ durdu; ✗ durmadı). Simi kapat
//    and Durdur close it a moment after everything stopped; closing the interface closes the interface (main.qml). A
//    step that was given up keeps it open, with Tamam (Kapat when the interface was closing).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: d
    objectName: "stopDialog"
    property var root
    property string mode: ""            // "app", "startup", "progress"
    property bool quitAfter: false      // the steps end with the interface closing
    property bool bySignal: false       // a signal started them (a closed terminal, Ctrl+C in it, kill): nothing was asked
    readonly property bool over: mode === "progress" && !stopAll.active
    readonly property var rows: mode === "progress" ? stopAll.steps : mode === "startup" ? stopAll.leftoverList : stopAll.appList
    readonly property var rowTexts: rows.map(function (r) { return r.text })
    readonly property var rowNotes: rows.map(function (r) { return r.note })

    function show(m) { mode = m; open(); keys.forceActiveFocus() }
    function askApp() { quitAfter = false; show("app") }
    function askLeftovers() { quitAfter = false; show("startup") }
    function run(purpose, quit) {
        quitAfter = quit
        show("progress")
        stopAll.begin(purpose)
    }
    function chooseDefault() {
        if (mode === "app") run(1, true)
        else if (mode === "startup") { if (stopAll.anything(2)) run(2, false); else root.leftoversGone() }
        else if (over) finish()
    }
    function chooseCancel() {
        if (mode === "app") close()
        else if (mode === "startup") root.leaveLeftovers()
        else if (over) finish()
    }
    function finish() {   // Tamam / Kapat once a step was given up
        close()
        if (quitAfter) root.quitNow("arayüz kapanıyor: durmayanlar var (Olaylar'da ayrıntı)")
    }
    function closeSoon() { closing.restart() }
    // the opening's question: PX4 came while it was open (a sim started from a terminal): nothing is left over
    onRowsChanged: if (opened && mode === "startup" && rows.length === 0) root.leftoversGone()
    Timer { id: closing; interval: 900; onTriggered: if (d.over && !stopAll.failed) d.close() }

    readonly property string title: mode === "app" ? "Arkada çalışanlar"
                                    : mode === "startup" ? "Önceki oturumdan kalanlar"
                                    : over && stopAll.failed ? "Durmayanlar var"
                                    : stopAll.purpose === 0 ? "Sim kapatılıyor"
                                    : stopAll.purpose === 2 ? "Kalanlar durduruluyor"
                                    : bySignal ? "Kapatılıyor (terminal kapandı ya da Ctrl+C)" : "Durduruluyor, sonra arayüz kapanır"
    readonly property string intro: mode === "app" ? "Arayüz kapanınca bunlar kendiliğinden durmaz:"
                                    : mode === "startup" ? "PX4 çalışmıyor ama bunlar çalışıyor (önceki oturumdan kalmış olabilir):"
                                    : over && stopAll.failed ? "Bunlar süresinde durmadı; Olaylar'da ayrıntı var. Kayıt özetini yazıyor olabilir: onu kapatmayın, kendisi biter."
                                    : "Sırayla: önce kayıt (özetini yazar), sonra zincir, PX4, en son Gazebo ve sim yardımcıları."
    readonly property string note: mode === "app" ? "Hepsini durdur: sırayla kayıt, zincir, PX4, sonra Gazebo ve sim yardımcıları. "
                                                    + "QGC'ye ve terminalden açılmış yön göndericisine dokunulmaz."
                                   : mode === "startup" ? "Durdur: sırayla kayıt, zincir, Gazebo ve sim yardımcıları. Kayıttan oynatılan zincir durmaz."
                                   : ""
    function glyph(r) {
        if (mode !== "progress") return r.stops ? "•" : "–"
        return r.state === 3 ? "✓" : r.state === 4 ? "✗" : r.state === 0 ? "○" : "…"
    }
    function glyphColor(r) {
        if (mode !== "progress") return r.stops ? Theme.textSecondary : Theme.textMuted
        return r.state === 3 ? Theme.good : r.state === 4 ? Theme.bad : r.state === 0 ? Theme.grey : Theme.warn
    }

    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 3)
    width: 560
    padding: 16
    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose     // Esc and the buttons decide; a click outside never closes the interface
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }
    contentItem: FocusScope {
        id: keys
        implicitWidth: column.implicitWidth
        implicitHeight: column.implicitHeight
        focus: true
        Keys.onPressed: function (event) {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) d.chooseDefault()
            else if (event.key === Qt.Key_Escape) d.chooseCancel()
            event.accepted = true   // no key goes on to the window under it
        }
        Column {
            id: column
            width: parent.width
            spacing: 10
            Text { objectName: "stop_title"; text: d.title; color: Theme.textPrimary; font.bold: true; font.pixelSize: 15 }
            Text { width: column.width; wrapMode: Text.WordWrap; text: d.intro; color: Theme.textSecondary; font.pixelSize: 14 }
            Column {
                width: column.width
                spacing: 6
                Repeater {
                    model: d.rows
                    Row {
                        objectName: "stop_row_" + modelData.id
                        width: column.width
                        spacing: 8
                        Text {
                            width: 18
                            text: d.glyph(modelData)
                            color: d.glyphColor(modelData)
                            font.pixelSize: 15
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                        }
                        Column {
                            width: column.width - 26
                            Text { width: parent.width; wrapMode: Text.WordWrap; text: modelData.text; color: Theme.textPrimary; font.pixelSize: 14 }
                            Text {
                                width: parent.width
                                visible: text !== ""
                                wrapMode: Text.WordWrap
                                text: modelData.note
                                color: d.mode === "progress" && modelData.state === 4 ? Theme.bad
                                       : d.mode === "progress" && modelData.state === 2 ? Theme.warn : Theme.textMuted
                                font.pixelSize: 13
                            }
                        }
                    }
                }
            }
            Text { width: column.width; visible: text !== ""; wrapMode: Text.WordWrap; text: d.note; color: Theme.textMuted; font.pixelSize: 13 }
            Row {
                spacing: 8
                visible: d.mode === "app"
                AfButton { objectName: "stop_all_yes"; text: "Hepsini durdur ve kapat"; primary: true; onClicked: d.chooseDefault() }
                AfButton { objectName: "stop_leave"; text: "Açık bırak ve kapat"; onClicked: d.root.quitNow("arayüz kapanıyor: arkada çalışanlar açık bırakıldı") }
                AfButton { objectName: "stop_cancel"; text: "Vazgeç"; onClicked: d.close() }
            }
            Row {
                spacing: 8
                visible: d.mode === "startup"
                AfButton { objectName: "stop_leftovers_stop"; text: "Durdur"; primary: true; onClicked: d.chooseDefault() }
                AfButton { objectName: "stop_leftovers_leave"; text: "Bırak"; onClicked: d.root.leaveLeftovers() }
            }
            AfButton {
                objectName: "stop_close"
                visible: d.over && stopAll.failed
                text: d.quitAfter ? "Kapat" : "Tamam"
                onClicked: d.finish()
            }
            Text {
                visible: d.mode === "app" || d.mode === "startup"
                text: d.mode === "app" ? "Enter: Hepsini durdur ve kapat · Esc: Vazgeç" : "Enter: Durdur · Esc: Bırak"
                color: Theme.textMuted
                font.pixelSize: 13
            }
        }
    }
}
