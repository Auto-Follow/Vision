// Kurt's settings on the Takip modu card (kurtk, 05.12): every parameter of his mode with PX4's value now, a box (a list
// for an enum) and "PX4'e yaz" (param set, then read back), "Varsayılana dön" (param reset) where the value differs
// from the default, and above them how many differ. Only in the sim with PX4 running: otherwise the boxes are shut and
// the line above them says why (real flight: QGC). Px4Params does the work.
// Which rows (kartaf, 06.12): every parameter beginning with his option's param_prefix in the catalogue (AF_) that PX4
// (param show, or the bridge's ULog) or the build's parameters.json has; the catalogue's names first, in its order with
// its Turkish line, then the others by name with his own shortDesc. A name of the catalogue in neither is marked.
// A build whose parameters.json has none of them is a build without his module, and the line says so (durum_diger, 06.12).
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQml 2.15
import "."

Column {
    id: k
    objectName: "kurt_settings"
    property var root
    property var card: ({})
    property var info: ({})
    property bool bridgeNow: false
    property bool locked: false
    property bool all: false
    spacing: 4

    // the names PX4 or the build is known to have, as one text: the rows are made again only when it changes (the
    // bridge's values come five times a second, Px4Params' every 5 s)
    readonly property string knownText: params.known.concat(k.bridgeNow && k.info.ayarlar ? Object.keys(k.info.ayarlar) : [])
                                        .sort().join("\n")
    readonly property var rows: params.cardRows(card, "auto_follow", knownText === "" ? [] : knownText.split("\n"))
    // why the boxes are shut ("" = they are open)
    readonly property string stateText: !root.sim ? "Gerçek uçuşta ayar QGC'den yapılır (Parametreler); burada yalnız simde değiştirilir."
                                        : root.replaying ? "Kayıt oynatılırken ayar yazılmaz."
                                        : !processes.px4Running ? "PX4 çalışmıyor: ayarlar sim açıkken değiştirilir."
                                        : params.prefix === "" ? "Katalogda takip modunun param_prefix'i yok (takip_modu.yaml): ayarları bulunamıyor."
                                        : !params.available ? "px4-param bulunamadı, PX4 derlenmemiş olabilir: " + root.shortPath(params.clientPath)
                                        : !params.metaFile ? "Sınırlar okunamadı: parameters.json yok, PX4 derlenmemiş olabilir"
                                        : !params.metaReady ? "Bu PX4 derlemesinde takip modunun parametresi yok (hiç " + params.prefix
                                                              + "* yok): takip modülü olmadan derlenmiş."
                                        : !params.read ? (params.problem !== "" ? "PX4'ten okunamadı: " + params.problem : "PX4'ten okunuyor…")
                                        : ""
    readonly property bool editable: stateText === "" && !locked
    readonly property var changedOnCard: rows.filter(function (r) { return params.changedNames.indexOf(r.name) >= 0 }).map(function (r) { return r.name })
    readonly property string summaryText: !root.sim || root.replaying || !params.read || !params.metaReady ? ""
                                          : changedOnCard.length === 0 ? "Hepsi varsayılan değerinde"
                                          : changedOnCard.length + " ayar varsayılandan farklı: " + changedOnCard.join(", ") + " · sim yeniden açılınca da kalır"

    Text {
        width: k.width
        wrapMode: Text.WordWrap
        text: "Takip modunun ayarları (AUTO FOLLOW, PX4 parametreleri" + (params.prefix !== "" ? ": PX4'teki her " + params.prefix + "*" : "") + ")"
              + (params.read && root.sim && !root.replaying ? " · değerler PX4'ten (param show) · PX4'e yaz: param set, canlı uygulanır"
                 : k.bridgeNow ? " · değerler PX4'ün ULog'undan (köprü)" : "")
        color: Theme.textMuted
        font.pixelSize: 13
    }
    Text {
        objectName: "kurt_settings_state"
        visible: text !== ""
        width: k.width
        wrapMode: Text.WordWrap
        text: k.stateText
        color: root.sim ? Theme.warn : Theme.textMuted
        font.pixelSize: 13
    }
    Text {
        objectName: "kurt_settings_summary"
        visible: text !== ""
        width: k.width
        wrapMode: Text.WordWrap
        text: k.summaryText + (k.changedOnCard.length > 0 && !k.all && k.rows.length > 8 ? "  (hepsi ▸)" : "")
        color: k.changedOnCard.length > 0 ? Theme.warn : Theme.textSecondary
        font.pixelSize: 13
        font.bold: k.changedOnCard.length > 0
        MouseArea { anchors.fill: parent; enabled: k.changedOnCard.length > 0; onClicked: k.all = true }
    }

    Repeater {
        // a count, the row read by index: the window's arrays change five times a second (BlockDetail's note)
        model: k.all ? k.rows.length : Math.min(8, k.rows.length)
        Column {
            id: row
            width: k.width
            spacing: 2
            topPadding: 3
            readonly property var r: k.rows[index] || ({ name: "", what: "", extra: false, missing: false })
            readonly property string name: r.name
            readonly property var m: params.metaReady ? params.meta(name) : ({})
            readonly property bool missing: r.missing === true
            readonly property bool atBoot: m.rebootRequired === true
            readonly property var choices: m.values || []
            readonly property bool isEnum: choices.length > 0
            // a playback: the PX4 that runs now is not the recorded flight's
            readonly property var pxValue: k.root.replaying ? undefined : params.values[name]
            readonly property var current: pxValue !== undefined ? pxValue : (k.bridgeNow && k.info.ayarlar ? k.info.ayarlar[name] : undefined)
            readonly property bool differs: !k.root.replaying && params.changedNames.indexOf(name) >= 0
            readonly property var st: params.states[name]
            readonly property bool writing: st !== undefined && st.state === "writing"
            readonly property int valueIndex: {
                for (var i = 0; i < choices.length; i++) { if (choices[i].value === pxValue) return i }
                return -1
            }
            onPxValueChanged: combo.touched = false

            Text {
                width: row.width
                wrapMode: Text.WordWrap
                text: "<b>" + row.name + "</b>" + (row.r.what ? " — " + row.r.what : "")
                      + (row.r.extra ? " <i>(takip modülünün açıklaması; katalogda satırı yok)</i>" : "")
                textFormat: Text.StyledText
                color: Theme.textPrimary
                font.pixelSize: 13
            }
            Flow {
                width: row.width
                spacing: 6
                Text {
                    height: 26
                    verticalAlignment: Text.AlignVCenter
                    text: "PX4'te:"
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
                Text {
                    objectName: "px4_param_" + row.name
                    height: 26
                    verticalAlignment: Text.AlignVCenter
                    text: row.current !== undefined && row.current !== null ? params.valueText(row.name, row.current) : "—"
                    color: row.current !== undefined && row.current !== null ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 13
                    font.family: Theme.monoFont
                }
                AfTextField {
                    id: field
                    objectName: "param_edit_" + row.name
                    visible: !row.isEnum
                    width: 84
                    implicitHeight: 26
                    font.pixelSize: 13
                    enabled: k.editable && !row.writing && !row.missing
                    placeholderText: row.pxValue !== undefined ? params.shortText(row.name, row.pxValue) : ""
                    refused: row.st !== undefined && row.st.state === "refused"
                    onAccepted: if (text.trim() !== "" && enabled) k.root.askParamWrite(row.name, text)
                }
                AfComboBox {
                    id: combo
                    objectName: "param_choice_" + row.name
                    visible: row.isEnum
                    width: 230
                    implicitHeight: 26
                    font.pixelSize: 13
                    enabled: k.editable && !row.writing && !row.missing
                    model: row.choices.map(function (c) { return c.text })
                    property bool touched: false
                    // a choice not yet written stays (Qt 5.15: say so, else it warns at every change of when)
                    Binding on currentIndex { value: row.valueIndex; when: !combo.touched; restoreMode: Binding.RestoreNone }
                    onActivated: touched = true
                }
                AfButton {
                    objectName: "param_write_" + row.name
                    text: "PX4'e yaz"
                    fontSize: 13
                    implicitHeight: 26
                    enabled: k.editable && !row.writing && !row.missing
                             && (row.isEnum ? combo.currentIndex >= 0 && combo.currentIndex !== row.valueIndex : field.text.trim() !== "")
                    tip: !k.editable ? k.stateText
                         : "pxh>'teki param set " + row.name + " ile aynı: " + (row.atBoot ? "PX4 bunu yalnız açılışta okur, sim yeniden açılınca uygulanır"
                                                                                           : "hemen uygulanır, sim yeniden açılınca da kalır")
                    onClicked: k.root.askParamWrite(row.name, row.isEnum ? String(row.choices[combo.currentIndex].value) : field.text)
                }
                AfButton {
                    objectName: "param_reset_" + row.name
                    visible: row.differs
                    text: "Varsayılana dön"
                    fontSize: 13
                    implicitHeight: 26
                    enabled: k.editable && !row.writing
                    tip: "pxh>'teki param reset " + row.name + " ile aynı: simin varsayılanı (airframe'inki, yoksa takip modülününki)"
                    onClicked: k.root.askParamReset(row.name)
                }
                Text {
                    visible: text !== ""
                    height: 26
                    verticalAlignment: Text.AlignVCenter
                    text: row.m.range || ""
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
                Text {
                    objectName: "param_missing_" + row.name
                    visible: row.missing
                    height: 26
                    verticalAlignment: Text.AlignVCenter
                    text: "● PX4'te ve derlemede yok (katalogdaki ad eski olabilir)"
                    color: Theme.warn
                    font.pixelSize: 13
                }
                Text {
                    objectName: "param_reboot_" + row.name
                    visible: row.atBoot
                    height: 26
                    verticalAlignment: Text.AlignVCenter
                    text: "yalnız açılışta okunur (sim yeniden açılınca)"
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
                Text {
                    objectName: "param_changed_" + row.name
                    visible: row.differs
                    height: 26
                    verticalAlignment: Text.AlignVCenter
                    text: "● varsayılandan farklı"
                    color: Theme.warn
                    font.pixelSize: 13
                }
            }
            Text {
                objectName: "param_status_" + row.name
                visible: row.st !== undefined
                width: row.width
                wrapMode: Text.WordWrap
                text: row.st !== undefined ? row.st.text : ""
                color: row.st === undefined ? Theme.textMuted : row.st.state === "ok" ? Theme.good : row.st.state === "error" ? Theme.bad
                                                     : row.st.state === "refused" ? Theme.warn : Theme.textMuted
                font.pixelSize: 13
            }
        }
    }
    Text {
        objectName: "kurt_settings_more"
        visible: k.rows.length > 8
        text: k.all ? "daha az ▴" : "+" + (k.rows.length - 8) + " ayar daha ▸"
        color: Theme.accent
        font.pixelSize: 13
        MouseArea { anchors.fill: parent; onClicked: k.all = !k.all }
    }
}
