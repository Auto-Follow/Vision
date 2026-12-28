// Kurulum (spec 3b, kararlar K14): what QGC keeps under Vehicle Setup and its application settings. At the left the
// settings (once a window), at the right the setup check (spec 13, task group 4B: m06's sim_kur --denetle; the interface
// only runs it and never repairs anything).
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: page
    property var root
    readonly property alias settingsForm: settingsContent   // not "settings": that name is the AppSettings everywhere

    RowLayout {
        anchors.fill: parent
        spacing: 8
        SettingsContent {
            id: settingsContent
            root: page.root
            Layout.fillHeight: true
            Layout.preferredWidth: Math.max(520, Math.min(780, page.width * 0.48))
        }
        Rectangle {
            id: checkCard
            objectName: "setup_check"
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: Theme.card
            radius: 4
            border.color: "#303030"
            readonly property var r: setupCheck.result
            readonly property var groupNames: ({ px4: "PX4 derlemesi", baglar: "PX4'e bağlananlar (kur.sh)", eklentiler: "Gazebo eklentileri",
                                                 kisa_komutlar: "Kısa komutlar (~/.local/bin)", python: "Python ortamı",
                                                 gazebo_kaydi: "Gazebo oturum kaydı ve disk" })
            // the checks in the order they came, a group heading where the group changes
            readonly property var rows: {
                var out = [], checks = r.checks || [], last = ""
                for (var i = 0; i < checks.length; i++) {
                    if (checks[i].group !== last) { out.push({ heading: groupNames[checks[i].group] || checks[i].group }); last = checks[i].group }
                    out.push(checks[i])
                }
                return out
            }
            // the clipboard: a hidden text field copies what it holds
            TextEdit { id: clip; visible: false }
            function copy(text) { clip.text = text; clip.selectAll(); clip.copy(); page.root.logEvent("Panoya kopyalandı: " + text.split("\n")[0], 1) }

            Column {
                id: head
                x: 16; y: 14
                width: parent.width - 32
                spacing: 6
                Row {
                    spacing: 10
                    Text { id: checkTitle; text: "Kurulum denetimi"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 17 }
                    Text { width: Math.min(implicitWidth, head.width - checkTitle.width - 10); elide: Text.ElideRight; anchors.baseline: checkTitle.baseline; text: "sim kurulumunu denetler (sim_kur --denetle), hiçbir şeyi değiştirmez"; color: Theme.textMuted; font.pixelSize: 14 }
                }
                Row {
                    spacing: 10
                    AfButton {
                        objectName: "setup_check_run"
                        text: setupCheck.running ? "Denetleniyor…" : setupCheck.finishedAt === "" ? "Denetle" : "Yeniden denetle"
                        enabled: !setupCheck.running
                        fontSize: 14; implicitHeight: 26
                        onClicked: page.root.checkSetup()
                    }
                    Text {
                        objectName: "setup_check_counts"
                        anchors.verticalCenter: parent.verticalCenter
                        readonly property var c: checkCard.r.counts || ({})
                        text: setupCheck.finishedAt === "" ? "" : setupCheck.finishedAt + " · " + (c.ok || 0) + " ✓ · " + (c.warning || 0) + " uyarı · " + (c.error || 0) + " HATA"
                        color: (c.error || 0) > 0 ? Theme.bad : (c.warning || 0) > 0 ? Theme.warn : Theme.good
                        font.pixelSize: 14
                        font.bold: true
                    }
                }
                Text {
                    visible: checkCard.r.repo !== undefined
                    width: parent.width
                    wrapMode: Text.WordWrap
                    readonly property var repo: checkCard.r.repo || ({})
                    text: "Autopilot: " + settings.shortPath(repo.path || "") + " · dal " + (repo.branch || "—") + " · " + (repo.commit || "")
                          + (repo.worktree ? " · bu bir git worktree'si; asıl klon: " + settings.shortPath(repo.main || "") : "")
                    color: repo.worktree ? Theme.warn : Theme.textSecondary
                    font.pixelSize: 14
                }
                // Vision's own, and whether the two carry the same tez-* tag (rule 6)
                Text {
                    objectName: "setup_vision"
                    visible: repoVersions.finishedAt !== ""
                    width: parent.width
                    wrapMode: Text.WordWrap
                    readonly property var repo: repoVersions.vision
                    text: "Vision: " + settings.shortPath(repo.path || "") + " · " + (repo.error ? repo.error : "dal " + (repo.branch || "—") + " · " + (repo.commit || ""))
                    color: repo.error ? Theme.warn : Theme.textSecondary
                    font.pixelSize: 14
                }
                Text {
                    objectName: "setup_tags"
                    visible: repoVersions.finishedAt !== "" && text !== "Etiket: "
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: "Etiket: " + (repoVersions.tagLine.text || "")
                    color: repoVersions.tagLine.level === 0 ? Theme.good : repoVersions.tagLine.level === 2 ? Theme.warn : Theme.textMuted
                    font.pixelSize: 14
                }
                Text {
                    visible: setupCheck.error !== ""
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: setupCheck.error
                    color: Theme.bad
                    font.pixelSize: 14
                }
            }
            ListView {
                objectName: "setup_check_list"
                anchors { left: parent.left; right: parent.right; top: head.bottom; bottom: parent.bottom; margins: 16; topMargin: 8 }
                clip: true
                spacing: 3
                model: parent.rows
                ScrollBar.vertical: ScrollBar {}
                delegate: Column {
                    width: ListView.view.width - 12
                    spacing: 2
                    Text { visible: modelData.heading !== undefined; text: modelData.heading || ""; color: Theme.textMuted; font.pixelSize: 14; font.bold: true; topPadding: 6 }
                    Row {
                        visible: modelData.heading === undefined
                        spacing: 8
                        Rectangle {
                            width: 50; height: 20; radius: 2
                            color: modelData.status === "ok" ? "#173d22" : modelData.status === "warning" ? "#4a3311" : "#4d1a1e"
                            Text {
                                anchors.centerIn: parent
                                text: modelData.status === "ok" ? "✓" : modelData.status === "warning" ? "uyarı" : "HATA"
                                color: modelData.status === "ok" ? Theme.good : modelData.status === "warning" ? Theme.warn : Theme.bad
                                font.pixelSize: 14; font.bold: true
                            }
                        }
                        Text {
                            width: parent.parent.width - 60
                            wrapMode: Text.WordWrap
                            text: modelData.text || ""
                            color: Theme.textPrimary
                            font.pixelSize: 14
                        }
                    }
                    // what to do: the first line says it, the rest are commands (selectable, and a copy button)
                    Column {
                        visible: modelData.fix !== undefined && modelData.fix.length > 0
                        x: 58
                        width: parent.width - 58
                        spacing: 2
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: modelData.fix && modelData.fix.length > 0 ? "ne yapılmalı: " + modelData.fix[0] : ""
                            color: Theme.textSecondary
                            font.pixelSize: 14
                        }
                        Row {
                            visible: modelData.fix !== undefined && modelData.fix.length > 1
                            spacing: 8
                            TextEdit {
                                width: parent.parent.width - 90
                                readOnly: true
                                selectByMouse: true
                                wrapMode: TextEdit.WrapAnywhere
                                text: modelData.fix ? modelData.fix.slice(1).join("\n") : ""
                                color: "#d9e6f2"
                                selectionColor: Theme.accentDark
                                font.family: Theme.monoFont
                                font.pixelSize: 14
                            }
                            AfButton {
                                text: "Kopyala"
                                fontSize: 13; implicitHeight: 22
                                onClicked: checkCard.copy(modelData.fix.slice(1).join("\n"))
                            }
                        }
                    }
                }
            }
        }
    }
}
