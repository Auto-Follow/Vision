// The "Durum" lamp group (kararlar K6): when everything is well, a single green lamp; when something is not, that
// thing comes forward in its colour (yellow warning, red fault), with "+n" for more. Hovering opens the details.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: d
    property var root
    readonly property var lampItems: root.statusItems
    // the worst items (warning or fault) come forward
    readonly property var problems: {
        var s = []
        for (var i = 0; i < lampItems.length; i++) if (lampItems[i].level >= 2) s.push(lampItems[i])
        s.sort(function (a, b) { return b.level - a.level })
        return s
    }
    readonly property int worst: problems.length > 0 ? problems[0].level : 0

    width: content.implicitWidth + 24
    height: 30
    radius: 2
    color: area.containsMouse || details.visible ? "#3b3b3b" : Theme.raised
    border.color: worst === 3 ? Theme.bad : worst === 2 ? "#6b4a1a" : Theme.line

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 7
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 10
            height: 10
            radius: 5
            color: Theme.levelColor(d.worst)
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: d.problems.length === 0 ? "Durum" : (d.problems[0].shortName || d.problems[0].name)
            color: Theme.textPrimary
            font.pixelSize: 13
            font.bold: d.problems.length > 0
        }
        Text {
            visible: d.problems.length > 1
            anchors.verticalCenter: parent.verticalCenter
            text: "+" + (d.problems.length - 1)
            color: Theme.textSecondary
            font.pixelSize: 12
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "▾"
            color: Theme.textMuted
            font.pixelSize: 11
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: details.pinned = !details.pinned   // a click keeps it open (touch pads, screenshots)
    }

    Popup {
        id: details
        property bool pinned: false
        visible: area.containsMouse || pinned
        y: d.height + 6
        x: 0
        width: 470
        padding: 12
        closePolicy: Popup.CloseOnEscape
        onClosed: pinned = false
        background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
        contentItem: Column {
            spacing: 6
            Text {
                text: d.root.sim ? "Durum · simülasyon" : "Durum · gerçek uçuş"
                color: Theme.textMuted
                font.pixelSize: 12
            }
            Repeater {
                model: d.lampItems
                Row {
                    spacing: 8
                    Rectangle {
                        y: 4
                        width: 9
                        height: 9
                        radius: 4.5
                        color: Theme.levelColor(modelData.level)
                    }
                    Text {
                        width: 110
                        text: modelData.name
                        color: Theme.textSecondary
                        font.pixelSize: 13
                    }
                    Text {
                        width: 320
                        text: modelData.message
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        font.bold: modelData.level >= 2
                        wrapMode: Text.WordWrap
                    }
                }
            }
            Text {
                topPadding: 4
                width: 446
                wrapMode: Text.WordWrap
                text: "PX4 bilgisi QGC'nin MAVLink yönlendirmesinden okunur (tek yönlü: arayüz drona yazamaz). "
                      + "Uçuş modu QGC'den seçilir."
                color: Theme.textMuted
                font.pixelSize: 11
            }
        }
    }
}
