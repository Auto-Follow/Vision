// The introduction tour (Ahmet, 04.12: "ilk yükleyip açan birisi için ekrandaki şeylerin ne olduğunu açıklayan, İleri
// diyerek geçilen pop-up"), as the product tours of common applications: the window darkens except around the item a
// step tells about, and a small box beside it says what that is, with the step's number, Geri, İleri (Bitir at the end)
// and Turu kapat. → and Enter go on, ← goes back, Esc closes.
// A modal pop-up over the whole window: no click, wheel or hover reaches the interface under it (a Kalkış is never
// pressed by mistake); main.qml turns its own shortcuts off while it is shown.
// The steps point at real items of the window (main.qml gives them by name). A step about a panel that is closed is
// shown in the middle and says where the panel opens; in the real flight mode the sim's steps are left out.
// Nothing runs while it is closed. While it is open the highlight is placed again only when the step, the window's size
// or the item's own geometry changes (one short single-shot timer); no animation or timer keeps running.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: t
    objectName: "introTour"
    property var root
    property var items: ({})                 // name -> item of the window (main.qml)
    readonly property bool sim: root ? root.sim : true

    // the steps, in the window's own words. targets: the items' names; panel: the step tells about a panel that may be
    // closed; simOnly: left out in the real flight mode; realText: the text in the real flight mode
    readonly property var allSteps: [
        { title: "Auto-Follow'a hoş geldiniz", targets: [],
          text: "Bu kısa tur (~1 dk) ekrandaki ana parçaları gösterir. İleri (→ ya da Enter) ile geçin, Esc ile kapatın. "
                + "Turu sonra Yardım (F1) içinden yeniden açabilirsiniz." },
        { title: "Kip: Simülasyon ya da Gerçek uçuş", targets: ["mode"],
          text: "Şimdilik yalnız Simülasyon kullanılıyor. Gerçek uçuş seçilince sime özgü düğmeler ve paneller gizlenir." },
        { title: "Durum", targets: ["status"],
          text: "Tek lamba her şeyin özetidir: her şey iyiyse yeşil \"Durum\" yanar, değilse en önemli sorunun adı yazar. "
                + "Üstüne gelince bütün kalemler açılır; \"QGC'yi aç\" düğmesi de orada." },
        { title: "▶  ❚❚  ▸|", targets: ["simControls"], simOnly: true,
          text: "▶\u00a0simi açar (sim kapalıyken \"Simi aç\" penceresini getirir). Sim çalışırken ❚❚\u00a0duraklatır, ▸|\u00a0tek adım "
                + "ilerletir (P ve N tuşları)." },
        { title: "Kalkış · İniş · Mod ▾", targets: ["flightButtons"], simOnly: true,
          text: "Simdeki drona kalkış, iniş ve uçuş modu komutu gönderir; her biri önce onay sorar. QGC açık ve PX4 "
                + "bağlıyken çalışır." },
        { title: "● Kayıt", targets: ["record"], simOnly: true,
          text: "Denemeyi kaydeder. Rotayı başlatmadan önce kaydı başlatın; yeniden basınca kayıt durur ve özeti yazılır." },
        { title: "☰\u00a0Paneller ve Yardım", targets: ["panels", "help"],
          text: "☰\u00a0Paneller bu görünümün panellerini açıp kapatır; Olaylar paneli (ne oldu, hangi komut gitti) de buradan "
                + "açılır. Yardım (F1) kısayolları ve bu turu açar." },
        { title: "Sol çubuk: görünümler", targets: ["sideBar"],
          text: "Uçuş (şu an açık), Bloklar, Kayıtlar ve Kurulum arasında geçer (Ctrl+1…4). Ayarlar Kurulum'dadır." },
        { title: "Kamera", targets: ["camera"], panel: "camera",
          text: "Dronun kamerası. İnsan görüntüdeyse sol üstte ✓\u00a0KADRAJDA yazar. \"Modelin gördüğü\" Vision zincirinin "
                + "bulduğu kutuları çizer.",
          realText: "Dronun kamerası (gerçek uçuşta görüntü aktarımı henüz yok). Model insanı bulunca sol üstte "
                    + "✓\u00a0ALGILANDI yazar." },
        { title: "Üstten görünüm ve Sayılar", targets: ["rightDock"], panel: "rightDock",
          text: "Üstten görünüm dronu, insanı ve kameranın gördüğü alanı yukarıdan çizer. Sayılar insana olan uzaklığı, "
                + "sağ-sol açısını, görünen kısmı ve son kaybı gösterir (✎\u00a0Düzenle ile değişir)." },
        { title: "Rota", targets: ["bottomDock"], panel: "route", simOnly: true,
          text: "İnsanı yürütür: rotayı seçin, ▶\u00a0Baştan başlat ile başlatın; bir bölüme tıklayınca oradan başlar. "
                + "■\u00a0Durdur insanı durdurur." },
        { title: "Hazırsınız", targets: [],
          text: "Sırada: üstteki ▶\u00a0ile simi açın. Adım adım tarif: Simülasyon Kılavuzu, 2. bölüm Açılış. Bu tur Yardım (F1) "
                + "ya da Kurulum → Ayarlar'dan yeniden açılır.",
          realText: "Simülasyon için üstten Simülasyon'u seçin, sonra ▶\u00a0ile simi açın. Adım adım tarif: Simülasyon Kılavuzu, "
                    + "2. bölüm Açılış. Bu tur Yardım (F1) ya da Kurulum → Ayarlar'dan yeniden açılır." }
    ]
    readonly property var steps: allSteps.filter(function (s) { return t.sim || !s.simOnly })
    property int index: 0
    readonly property int count: steps.length
    readonly property var step: steps[Math.max(0, Math.min(index, count - 1))]
    readonly property bool last: index >= count - 1
    readonly property string counterText: (index + 1) + " / " + count
    readonly property string nextText: last ? "Bitir" : "İleri"
    readonly property bool backEnabled: index > 0
    readonly property string bodyText: !sim && step.realText !== undefined ? step.realText : step.text
    readonly property string noteText: closedPanel ? "Bu panel şu an kapalı: ☰\u00a0Paneller'den açılır." : ""

    property var shown: []                   // the step's items on the screen
    property bool closedPanel: false         // the step's panel is closed: in the middle, with where it opens
    property rect targetRect: Qt.rect(0, 0, 0, 0)   // the items' rectangle in the window
    readonly property bool hasTarget: shown.length > 0 && targetRect.width > 0 && targetRect.height > 0
    readonly property int pad: 6             // the lit part is a little larger than the item
    readonly property int margin: 12         // the box stays this far inside the window
    readonly property rect holeRect: {
        if (!hasTarget) return Qt.rect(width / 2, height / 2, 0, 0)
        var x0 = Math.max(0, targetRect.x - pad), y0 = Math.max(0, targetRect.y - pad)
        var x1 = Math.min(width, targetRect.x + targetRect.width + pad), y1 = Math.min(height, targetRect.y + targetRect.height + pad)
        return Qt.rect(x0, y0, x1 - x0, y1 - y0)
    }
    readonly property point boxPlace: placeFor(holeRect, hasTarget, box.width, box.height, width, height)
    readonly property rect boxRect: Qt.rect(box.x, box.y, box.width, box.height)
    readonly property bool boxOverTarget: hasTarget && boxRect.x < holeRect.x + holeRect.width && holeRect.x < boxRect.x + boxRect.width
                                          && boxRect.y < holeRect.y + holeRect.height && holeRect.y < boxRect.y + boxRect.height
    readonly property color shade: "#b8000000"

    function begin() {
        index = 0
        open()
        layer.forceActiveFocus()
        show()
    }
    function next() {
        if (last) { close(); return }
        index++
        show()
    }
    function back() {
        if (index <= 0) return
        index--
        show()
    }
    function panelShown(panel) { return panel === "rightDock" ? root.rightDockOpen : root.isShown(panel) }
    // the step's items that are on the screen; a step about a closed panel has none
    function show() {
        var list = [], names = step.targets
        closedPanel = step.panel !== undefined && !panelShown(step.panel)
        for (var i = 0; !closedPanel && i < names.length; i++) {
            var item = items[names[i]]
            if (item && item.visible) list.push(item)
        }
        shown = list
        place()
        settle.restart()   // once more when the layout has settled (a view that was just opened lays out on its next frame)
    }
    // the rectangle around the step's items, inside the window
    function place() {
        var x0 = width, y0 = height, x1 = 0, y1 = 0
        for (var i = 0; i < shown.length; i++) {
            var item = shown[i]
            if (!item.visible) continue
            var r = item.mapToItem(null, 0, 0, item.width, item.height)
            x0 = Math.min(x0, r.x)
            y0 = Math.min(y0, r.y)
            x1 = Math.max(x1, r.x + r.width)
            y1 = Math.max(y1, r.y + r.height)
        }
        x0 = Math.max(0, x0)
        y0 = Math.max(0, y0)
        x1 = Math.min(width, x1)
        y1 = Math.min(height, y1)
        targetRect = x1 > x0 && y1 > y0 ? Qt.rect(x0, y0, x1 - x0, y1 - y0) : Qt.rect(0, 0, 0, 0)
    }
    // the box beside the lit part: below it, else right, left or above; an item with no room around it (a large panel
    // in a small window) gets the box over its lower part; always inside the window
    function placeFor(h, target, w, bh, ww, wh) {
        var m = margin, gap = 12, c = null
        if (target) {
            var cx = h.x + h.width / 2 - w / 2, cy = h.y + h.height / 2 - bh / 2
            var places = [{ x: cx, y: h.y + h.height + gap, fits: h.y + h.height + gap + bh <= wh - m },
                          { x: h.x + h.width + gap, y: cy, fits: h.x + h.width + gap + w <= ww - m },
                          { x: h.x - gap - w, y: cy, fits: h.x - gap - w >= m },
                          { x: cx, y: h.y - gap - bh, fits: h.y - gap - bh >= m }]
            for (var i = 0; i < places.length && c === null; i++) { if (places[i].fits) c = places[i] }
            if (c === null) c = { x: cx, y: h.y + h.height - bh - 2 * m }
        } else {
            c = { x: (ww - w) / 2, y: (wh - bh) / 2 }
        }
        return Qt.point(Math.round(Math.max(m, Math.min(c.x, ww - w - m))), Math.round(Math.max(m, Math.min(c.y, wh - bh - m))))
    }

    // the window's size and the items' own geometry: placed again a moment later, once
    Timer { id: settle; interval: 60; onTriggered: t.place() }
    onWidthChanged: if (visible) settle.restart()
    onHeightChanged: if (visible) settle.restart()
    Connections {
        target: t.visible && t.shown.length > 0 ? t.shown[0] : null
        ignoreUnknownSignals: true
        function onXChanged() { settle.restart() }
        function onYChanged() { settle.restart() }
        function onWidthChanged() { settle.restart() }
        function onHeightChanged() { settle.restart() }
        function onVisibleChanged() { settle.restart() }
    }
    Connections {
        target: t.visible && t.shown.length > 1 ? t.shown[1] : null
        ignoreUnknownSignals: true
        function onXChanged() { settle.restart() }
        function onYChanged() { settle.restart() }
        function onWidthChanged() { settle.restart() }
        function onHeightChanged() { settle.restart() }
        function onVisibleChanged() { settle.restart() }
    }
    // once shown, never again by itself (the interface's own settings file); Bitir, Turu kapat, Esc and closing the
    // window all count
    onAboutToShow: layoutStore.write("tour/seen", true)

    parent: Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    padding: 0
    modal: true
    dim: false
    focus: true
    closePolicy: Popup.NoAutoClose
    background: Item {}
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 150 } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 100 } }

    contentItem: Item {
        id: layer
        focus: true
        Keys.onPressed: function (event) {
            if (event.key === Qt.Key_Right || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) t.next()
            else if (event.key === Qt.Key_Left) t.back()
            else if (event.key === Qt.Key_Escape) t.close()
            event.accepted = true   // no key goes on to the window under the tour
        }
        // every press, wheel turn and hover the box does not take
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            onWheel: function (wheel) { wheel.accepted = true }
        }
        // the shade: four rectangles around the lit part
        Rectangle { x: 0; y: 0; width: t.width; height: t.holeRect.y; color: t.shade }
        Rectangle { x: 0; y: t.holeRect.y + t.holeRect.height; width: t.width; height: t.height - y; color: t.shade }
        Rectangle { x: 0; y: t.holeRect.y; width: t.holeRect.x; height: t.holeRect.height; color: t.shade }
        Rectangle { x: t.holeRect.x + t.holeRect.width; y: t.holeRect.y; width: t.width - x; height: t.holeRect.height; color: t.shade }
        Rectangle {
            objectName: "tour_highlight"
            visible: t.hasTarget
            x: t.holeRect.x
            y: t.holeRect.y
            width: t.holeRect.width
            height: t.holeRect.height
            radius: 4
            color: "transparent"
            border.width: 2
            border.color: Theme.accent
        }

        Rectangle {
            id: box
            objectName: "tour_box"
            x: t.boxPlace.x
            y: t.boxPlace.y
            width: Math.min(360, t.width - 2 * t.margin)
            height: column.implicitHeight + 32
            radius: 6
            color: "#2b2b2b"
            border.color: Theme.accent
            Column {
                id: column
                x: 16
                y: 16
                width: box.width - 32
                spacing: 8
                Item {
                    width: parent.width
                    height: Math.max(title.implicitHeight, counter.implicitHeight)
                    Text {
                        id: title
                        objectName: "tour_title"
                        width: parent.width - counter.width - 12
                        text: t.step.title
                        wrapMode: Text.WordWrap
                        color: Theme.textPrimary
                        font.bold: true
                        font.pixelSize: 16
                    }
                    Text {
                        id: counter
                        objectName: "tour_counter"
                        anchors { right: parent.right; top: parent.top; topMargin: 1 }
                        text: t.counterText
                        color: Theme.textMuted
                        font.pixelSize: 14
                    }
                }
                Text {
                    objectName: "tour_text"
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: t.bodyText
                    color: Theme.textPrimary
                    font.pixelSize: 14
                    lineHeight: 1.15
                }
                Text {
                    objectName: "tour_note"
                    visible: t.closedPanel
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: t.noteText
                    color: Theme.warn
                    font.pixelSize: 14
                }
                Item {
                    width: parent.width
                    height: 28
                    AfButton { objectName: "tour_close"; text: "Turu kapat"; onClicked: t.close() }
                    Row {
                        anchors.right: parent.right
                        spacing: 8
                        AfButton { objectName: "tour_back"; text: "Geri"; enabled: t.backEnabled; onClicked: t.back() }
                        AfButton { objectName: "tour_next"; text: t.nextText; primary: true; onClicked: t.next() }
                    }
                }
            }
        }
    }
}
