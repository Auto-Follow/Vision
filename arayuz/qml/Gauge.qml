// One number of the "Sayılar" panel: name, big value with its unit, a grey line under it and a small bar.
import QtQuick 2.15
import "."

Rectangle {
    id: g
    property string name
    property string valueText: "—"
    property string unit
    property string below
    property real bar: -1        // 0..1 position of a mark on the bar, -1 = no bar
    property color barColor: Theme.good
    property bool filled: false       // the bar is filled up to the mark (a share), not a mark on a scale
    color: "#2e2e2e"
    radius: 3

    Column {
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 2
        Text { text: g.name; color: Theme.textSecondary; font.pixelSize: 12; width: parent.width; elide: Text.ElideRight }
        Row {
            spacing: 4
            Text { text: g.valueText; color: Theme.textPrimary; font.pixelSize: 30; font.bold: true }
            Text { text: g.unit; color: Theme.textSecondary; font.pixelSize: 15; anchors.baseline: parent.children[0].baseline }
        }
        Text { text: g.below; color: Theme.textMuted; font.pixelSize: 11; width: parent.width; elide: Text.ElideRight }
    }
    Rectangle {
        visible: g.bar >= 0
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12; bottomMargin: 10 }
        height: 3
        color: "#444"
        Rectangle {
            visible: g.filled
            width: parent.width * Math.max(0, Math.min(1, g.bar))
            height: parent.height
            color: g.barColor
        }
        Rectangle {
            visible: !g.filled
            x: parent.width * Math.max(0, Math.min(1, g.bar)) - 1
            y: -3
            width: 2
            height: 9
            color: g.barColor
        }
    }
}
