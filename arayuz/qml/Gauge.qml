// One number of the "Sayılar" panel: name, big value with its unit, a grey line under it and a small bar.
// or QGC's attitude indicator in place of the value (instrument "attitude"), filling what the card leaves
// between the name and the grey line; a "⏱" in the grey line is QGC's stopwatch, drawn; the value may have a colour
// (the battery: PX4's own level) and the gauge a tip shown when the mouse rests on it.
// The 3D attitude view (instrument "attitude3d", AttitudeView3D) in the same place: it reads PX4's attitude itself
// (mavlink.attitude, at the message's rate), the gauge only says whether it is live and whether there is one.
import QtQuick 2.15
import QtQuick.Controls 2.15
import AutoFollow 1.0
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
    property string instrument: ""    // "", "attitude" (AttitudeIndicator) or "attitude3d" (AttitudeView3D)
    property bool live: false         // the instrument has PX4's attitude
    property var recorded: null       // attitude3d: a playback's attitude (vector3d [deg]) instead of PX4's live one
    property bool hasValue: false     // attitude3d: an attitude to show (live or the last one, in grey)
    property real roll: 0             // [deg]
    property real pitch: 0            // [deg]
    property color valueColor: Theme.textPrimary
    property string tip
    // a low card (92 px in the default layout): the lines closer together, so that the bar and its mark stay under the
    // grey line. With a bar or without: the cards beside each other keep their lines level
    readonly property bool low: instrument === "" && height < 102
    color: "#2e2e2e"
    radius: 3

    Column {
        id: head
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12; topMargin: g.low ? 8 : 12 }
        spacing: g.low ? -1 : 2
        Text { text: g.name; color: Theme.textSecondary; font.pixelSize: 14; width: parent.width; elide: Text.ElideRight }
        Row {
            visible: g.instrument === ""
            spacing: 4
            // a word ("KAYIP_BEKLE") is longer than the numbers the card is measured for: smaller, in the same height
            Text {
                objectName: "gauge_value"
                text: g.valueText; color: g.valueColor; font.pixelSize: g.valueText.length > 8 ? 20 : 30; font.bold: true
                height: numberHeight.height; verticalAlignment: Text.AlignVCenter
                TextMetrics { id: numberHeight; text: "0"; font.pixelSize: 30; font.bold: true }
            }
            Text { text: g.unit; color: Theme.textSecondary; font.pixelSize: 17; anchors.baseline: parent.children[0].baseline }
        }
    }

    // the grey line: under the value, or at the bottom under an instrument
    Item {
        id: belowLine
        objectName: "gauge_below"
        readonly property int mark: g.below.indexOf("⏱")
        readonly property string before: mark >= 0 ? g.below.substring(0, mark) : ""
        readonly property string after: mark >= 0 ? g.below.substring(mark + 1) : ""
        x: 12
        width: g.width - 24
        height: belowText.implicitHeight
        y: g.instrument === "" ? head.y + head.height + (g.low ? 0 : 2) : g.height - height - 10
        Text {
            id: belowText
            visible: belowLine.mark < 0
            width: parent.width
            text: g.below
            color: Theme.textMuted
            font.pixelSize: 13
            elide: Text.ElideRight
        }
        Row {
            visible: belowLine.mark >= 0
            height: parent.height
            Text { text: belowLine.before.replace(/ +$/, ""); color: Theme.textMuted; font.pixelSize: 13 }
            Item {
                readonly property real gap: /\s$/.test(belowLine.before) ? 4 : 0
                width: watch.width + gap + (/^\s/.test(belowLine.after) ? 4 : 0)
                height: parent.height
                Stopwatch { id: watch; objectName: "gauge_stopwatch"; x: parent.gap; anchors.verticalCenter: parent.verticalCenter }
            }
            Text { text: belowLine.after.replace(/^ +/, ""); color: Theme.textMuted; font.pixelSize: 13 }
        }
    }

    Loader {
        id: instrumentPlace
        anchors { left: parent.left; right: parent.right; top: head.bottom; bottom: belowLine.top
                  leftMargin: 12; rightMargin: 12; topMargin: 4; bottomMargin: 4 }
        active: g.instrument === "attitude" || g.instrument === "attitude3d"
        sourceComponent: g.instrument === "attitude3d" ? view3d : horizon
    }
    Component { id: horizon; AttitudeIndicator { live: g.live; roll: g.roll; pitch: g.pitch } }
    Component {
        id: view3d
        Item {
            AttitudeView3D {
                objectName: "attitude_3d"
                anchors.fill: parent
                live: g.live
                attitude: g.recorded !== null ? g.recorded : g.hasValue ? Qt.vector3d(mavlink.attitude.roll, mavlink.attitude.pitch, mavlink.attitude.yaw) : Qt.vector3d(0, 0, 0)
            }
            Text {
                objectName: "attitude_3d_none"
                visible: !g.hasValue
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -parent.height * 0.15
                text: "—"
                color: Theme.textPrimary
                font.pixelSize: 30
                font.bold: true
            }
        }
    }

    // its own tip: as wide as its longest line (the shared one took the window's width for a tip of several lines)
    HoverHandler { id: hover; enabled: g.tip !== "" }
    ToolTip {
        id: tipBox
        objectName: "gauge_tip"
        visible: hover.hovered && g.tip !== ""
        delay: 500
        text: g.tip
        width: tipText.implicitWidth + leftPadding + rightPadding
        contentItem: Text { id: tipText; text: tipBox.text; font: tipBox.font; color: tipBox.palette.toolTipText }
    }

    Rectangle {
        objectName: "gauge_bar"
        visible: g.bar >= 0
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12; bottomMargin: g.low ? 9 : 10 }
        height: 3
        color: "#444"
        Rectangle {
            visible: g.filled
            width: parent.width * Math.max(0, Math.min(1, g.bar))
            height: parent.height
            color: g.barColor
        }
        Rectangle {
            objectName: "gauge_bar_mark"
            visible: !g.filled
            x: parent.width * Math.max(0, Math.min(1, g.bar)) - 1
            y: -3
            width: 2
            height: 9
            color: g.barColor
        }
    }
}
