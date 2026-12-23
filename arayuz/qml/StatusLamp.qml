// The "Durum" lamp group (kararlar K6): when everything is well, a single green lamp; when something is not, that
// thing comes forward in its colour (yellow warning, red fault), with "+n" for more. Hovering opens the details.
// They behave as a desktop menu (O1, ua 01.12): they stay open while the pointer is on the lamp or on them and close a
// moment after it has left both (it may cross the gap between them); a click pins them; Esc, a click outside and a
// second click on the lamp close them.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Rectangle {
    id: d
    property var root
    readonly property var lampItems: root.statusItems
    // the worst item (warning or fault) comes forward, "+n" for the others (StatusSummary::headline)
    readonly property var headline: root.statusHeadline
    readonly property int worst: headline.level
    readonly property alias pinned: details.pinned
    readonly property alias open: details.visible
    // the pointer is on the lamp (unless a click just closed the details there) or on the details
    property bool closedByClick: false
    readonly property bool hovered: (area.containsMouse && !closedByClick) || detailsArea.containsMouse
    onHoveredChanged: {
        if (hovered) {
            closeLater.stop()
            details.open()
        } else if (!details.pinned) {
            closeLater.restart()
        }
    }
    Timer {
        id: closeLater
        interval: 400   // the pointer's way from the lamp to a button below takes less
        onTriggered: if (!d.hovered && !details.pinned) details.close()
    }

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
            text: d.headline.text
            color: Theme.textPrimary
            font.pixelSize: 14
            font.bold: d.worst >= 2
        }
        Text {
            visible: d.headline.more > 0
            anchors.verticalCenter: parent.verticalCenter
            text: "+" + d.headline.more
            color: Theme.textSecondary
            font.pixelSize: 14
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "▾"
            color: Theme.textMuted
            font.pixelSize: 13
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onContainsMouseChanged: if (!containsMouse) d.closedByClick = false
        onClicked: {
            if (details.pinned) {   // a second click closes them; they open again when the pointer comes back
                d.closedByClick = true
                details.close()
            } else {                // a click keeps them open (touch pads, screenshots)
                details.pinned = true
                details.open()
            }
        }
    }

    Popup {
        id: details
        property bool pinned: false
        y: d.height + 6
        x: 0
        width: 600
        padding: 0
        // a press outside closes them; on the lamp it is the lamp's own click (as a combo box's list)
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        onClosed: {
            pinned = false
            closeLater.stop()
        }
        background: Rectangle { color: "#2b2b2b"; border.color: Theme.line; radius: 4 }
        // the whole box (its 12 px edge too) counts as "on the details"; only hover: clicks go to what is under it
        contentItem: MouseArea {
            id: detailsArea
            hoverEnabled: true
            acceptedButtons: Qt.NoButton
            implicitHeight: rows.implicitHeight + 24
            Column {
                id: rows
                x: 12
                y: 12
                spacing: 6
                Text {
                    text: d.root.sim ? "Durum · simülasyon" : "Durum · gerçek uçuş"
                    color: Theme.textMuted
                    font.pixelSize: 14
                }
                Repeater {
                    // a count, not the array: the rows stay and only their texts change (the array is new on every
                    // change of the status, 5 to 25 times a second, and would build every row and its button again:
                    // spec 14a)
                    model: d.lampItems.length
                    Row {
                        readonly property var entry: d.lampItems[index] || ({})
                        objectName: "status_row_" + index
                        spacing: 8
                        Rectangle {
                            y: 4
                            width: 9
                            height: 9
                            radius: 4.5
                            color: Theme.levelColor(entry.level)
                        }
                        Text {
                            width: 110
                            text: entry.name
                            color: Theme.textSecondary
                            font.pixelSize: 14
                        }
                        Text {
                            width: entry.action ? 330 : 440
                            text: entry.message
                            color: Theme.textPrimary
                            font.pixelSize: 14
                            font.bold: entry.level >= 2
                            wrapMode: Text.WordWrap
                        }
                        AfButton {
                            objectName: entry.action ? "status_action_" + entry.action.id : ""
                            visible: entry.action !== undefined
                            text: entry.action ? entry.action.text : ""
                            fontSize: 14
                            implicitHeight: 24
                            onClicked: {   // as a menu's item: the details close (O2); a click on a row does not
                                details.close()
                                d.root.statusAction(entry.action.id)
                            }
                        }
                    }
                }
                Text {
                    topPadding: 4
                    width: 576
                    wrapMode: Text.WordWrap
                    text: "PX4 bilgisi QGC'nin MAVLink yönlendirmesinden okunur (tek yönlü: arayüz bu yoldan drona yazamaz). "
                          + "Simde Takeoff, Land ve Mod ▾ PX4'ün kendi istemcisiyle (px4-commander) gider; gerçek uçuşta arayüz drona hiçbir şey göndermez."
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
            }
        }
    }
}
