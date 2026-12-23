// "Kodu aç" (kurtk, 05.12): the files of Kurt's PX4 module, read inside the interface. A window over the interface
// (as Yardım): the files on the left (his folder src/modules/auto_follow/, sources first, and msg/AutoFollowStatus.msg),
// the chosen one on the right in a fixed-width font with line numbers, tabs as PX4 writes them (8: Tools/astyle/astylerc).
// Read only: text can be selected and copied, never changed, and nothing is ever written back (ModuleCode only reads).
// An editor would let the file be changed: his code is only read here (Ahmet 27.11).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Popup {
    id: cv
    objectName: "codeViewer"
    property var root
    property string folder: ""
    property var files: []
    property string warning: ""
    property int shown: -1
    property string shownName: ""
    property string shownPath: ""
    property string shownText: ""
    property int lineCount: 0
    readonly property string editorText: editor.text
    readonly property bool editorReadOnly: editor.readOnly

    // the Autopilot folder of the PX4 that runs (else the interface's): the code that flies is the code shown
    function openFor(dir) {
        var list = moduleCode.filesOf(dir)
        folder = dir
        files = list.files
        warning = list.warning
        shown = -1
        shownName = ""; shownPath = ""; shownText = ""; lineCount = 0
        var first = 0
        for (var i = 0; i < files.length; i++) { if (files[i].name.slice(-4) === ".cpp") { first = i; break } }
        if (files.length > 0) show(first)
        open()
    }
    function show(i) {
        var got = moduleCode.read(folder, files[i].path)
        shown = i
        shownName = files[i].name
        shownPath = files[i].path
        shownText = got.text
        lineCount = got.lines
        if (got.warning !== "") warning = got.warning
        flick.contentX = 0
        flick.contentY = 0
    }

    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: Math.max(20, (parent.height - height) / 2)
    width: Math.min(1280, parent.width - 40)
    height: parent.height - 60
    padding: 14
    modal: true
    background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 6 }

    contentItem: Column {
        spacing: 8
        Row {
            width: cv.availableWidth
            spacing: 10
            Text { id: title; text: "Takip modülünün kodu · salt okunur"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 17 }
            Text {
                anchors.baseline: title.baseline
                width: cv.availableWidth - title.width - closeButton.width - 30
                elide: Text.ElideMiddle
                text: (cv.folder !== "" ? cv.root.shortPath(cv.folder) + " · " : "") + "burada yalnız okunur; değiştirmek için dosyayı takip modülünün dalında düzenle · Esc ile kapanır"
                color: Theme.textMuted
                font.pixelSize: 13
            }
            AfButton { id: closeButton; objectName: "code_close"; text: "Kapat"; fontSize: 13; implicitHeight: 26; onClicked: cv.close() }
        }
        Text {
            objectName: "code_warning"
            visible: cv.warning !== ""
            width: cv.availableWidth
            wrapMode: Text.WordWrap
            text: cv.warning
            color: Theme.warn
            font.pixelSize: 14
        }
        Row {
            spacing: 10
            height: cv.availableHeight - y
            // the files
            Column {
                width: 230
                spacing: 3
                Repeater {
                    model: cv.files.length
                    AfButton {
                        objectName: "code_file_" + index
                        width: 230
                        implicitHeight: 26
                        fontSize: 13
                        text: cv.files[index] ? cv.files[index].name : ""
                        chosen: cv.shown === index
                        tip: cv.files[index] ? cv.files[index].path : ""
                        onClicked: cv.show(index)
                    }
                }
            }
            Column {
                width: cv.availableWidth - 240
                height: parent.height
                spacing: 4
                Text {
                    id: fileHead
                    visible: cv.shown >= 0
                    text: cv.shownPath + " · " + cv.lineCount + " satır"
                    color: Theme.textSecondary
                    font.pixelSize: 13
                    font.family: Theme.monoFont
                }
                Rectangle {
                    width: parent.width
                    height: parent.height - (fileHead.visible ? fileHead.height + 4 : 0)
                    color: "#1e1e1e"
                    border.color: Theme.line
                    radius: 3
                    Flickable {
                        id: flick
                        anchors.fill: parent
                        anchors.margins: 1
                        clip: true
                        contentWidth: codeRow.width + 8
                        contentHeight: codeRow.height + 8
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: flick.contentHeight > flick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                        ScrollBar.horizontal: ScrollBar { policy: flick.contentWidth > flick.width ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                        Row {
                            id: codeRow
                            x: 4; y: 4
                            spacing: 10
                            Text {
                                id: numbers
                                // the line numbers, in the editor's font and line height
                                text: { var s = []; for (var i = 1; i <= cv.lineCount; i++) s.push(i); return s.join("\n") }
                                horizontalAlignment: Text.AlignRight
                                color: Theme.textMuted
                                font: editor.font
                                textFormat: Text.PlainText
                            }
                            TextEdit {
                                id: editor
                                objectName: "code_text"
                                text: cv.shownText
                                readOnly: true
                                selectByMouse: true
                                persistentSelection: true
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.NoWrap
                                color: Theme.textPrimary
                                selectionColor: Theme.accentDark
                                font.family: Theme.monoFont
                                font.pixelSize: 14
                                tabStopDistance: tabProbe.advanceWidth("x") * 8
                                width: Math.max(contentWidth, flick.width - numbers.width - 30)
                                FontMetrics { id: tabProbe; font: editor.font }
                            }
                        }
                    }
                }
            }
        }
    }
}
