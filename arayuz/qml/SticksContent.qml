// "Kumanda stickleri" (sim only): two on-screen sticks as QGC's Virtual Joystick, Mode 2: throttle and yaw at the left,
// pitch and roll at the right. Dragged with the mouse, back to the centre when let go. While they are on, their
// positions go to PX4 through the bridge 20 times a second; PX4 sees a real RC. Beside them what PX4 took of them
// (its manual_control_setpoint) and the flight mode, to watch what a touch does in Hold, Mission or AUTO FOLLOW.
import QtQuick 2.15
import QtQuick.Layouts 1.15
import "."

Item {
    id: s
    property var root
    readonly property bool on: bridge.sticksOn
    // five times a second with the bridge's messages; a method, not a property: refreshed by the bridge's signal
    property var drone: ({})
    property var taken: ({})
    property string problem: ""
    function refresh() {
        drone = bridge.messageOf("dron")
        taken = bridge.takenSticksOf(drone)
        problem = bridge.sticksProblemOf(drone)
    }
    Connections { target: bridge; function onChanged() { s.refresh() } function onSticksChanged() { s.refresh() } }
    Component.onCompleted: refresh()

    function percent(v) { return v === undefined ? "—" : "%" + Theme.num(100 * v, 0) }

    component Stick: Rectangle {
        id: pad
        property real px: 0             // -1 (left) … 1 (right)
        property real py: 0             // -1 (down) … 1 (up)
        property string up
        property string across
        signal moved(real x, real y)
        readonly property real reach: (width - thumb.width) / 2
        width: height
        radius: 6
        color: "#1f1f1f"
        border.color: area.pressed ? Theme.accent : Theme.line
        opacity: s.on ? 1 : 0.45
        Rectangle { anchors.centerIn: parent; width: parent.width - 16; height: 1; color: "#3a3a3a" }
        Rectangle { anchors.centerIn: parent; width: 1; height: parent.height - 16; color: "#3a3a3a" }
        Text { x: 6; y: 4; text: pad.up + " ↕"; color: Theme.textMuted; font.pixelSize: 13 }
        Text { anchors { right: parent.right; bottom: parent.bottom; rightMargin: 6; bottomMargin: 4 } text: pad.across + " ↔"; color: Theme.textMuted; font.pixelSize: 13 }
        Rectangle {
            id: thumb
            width: Math.max(22, pad.width * 0.22); height: width; radius: width / 2
            x: pad.width / 2 - width / 2 + pad.px * pad.reach
            y: pad.height / 2 - height / 2 - pad.py * pad.reach
            color: s.on ? Theme.accent : "#4a4a4a"
        }
        MouseArea {
            id: area
            anchors.fill: parent
            enabled: s.on
            preventStealing: true
            function to(m) {
                var x = (m.x - pad.width / 2) / pad.reach, y = -(m.y - pad.height / 2) / pad.reach
                pad.moved(Math.max(-1, Math.min(1, x)), Math.max(-1, Math.min(1, y)))
            }
            onPressed: function (m) { to(m) }
            onPositionChanged: function (m) { to(m) }
            onReleased: pad.moved(0, 0)
            onCanceled: pad.moved(0, 0)
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 16

        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            spacing: 6
            AfButton {
                objectName: "sticks_toggle"
                text: s.on ? "Stickler açık" : "Stickler kapalı"
                chosen: s.on
                enabled: s.on || (processes.px4Running && bridge.live)
                tip: s.on ? "Kapatınca PX4 kumandayı kopmuş sayar" : "Açınca PX4 bir kumanda bağlanmış sayar"
                onClicked: s.root.askSticks(!s.on)
            }
            Text { text: "uçuş modu"; color: Theme.textMuted; font.pixelSize: 13 }
            Text { objectName: "sticks_mode"; text: mavlink.connected && mavlink.flightMode !== "" ? mavlink.flightMode : "—"; color: Theme.textPrimary; font.pixelSize: 16; font.bold: true }
        }

        Stick {
            objectName: "stick_left"
            Layout.fillHeight: true; Layout.preferredWidth: height; Layout.maximumHeight: 220
            up: "Throttle"; across: "Yaw"
            px: bridge.sticks.yaw; py: bridge.sticks.throttle
            onMoved: function (x, y) { bridge.moveSticks(bridge.sticks.roll, bridge.sticks.pitch, x, y) }
        }
        Stick {
            objectName: "stick_right"
            Layout.fillHeight: true; Layout.preferredWidth: height; Layout.maximumHeight: 220
            up: "Pitch"; across: "Roll"
            px: bridge.sticks.roll; py: bridge.sticks.pitch
            onMoved: function (x, y) { bridge.moveSticks(x, y, bridge.sticks.yaw, bridge.sticks.throttle) }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 4
            GridLayout {
                columns: 5
                columnSpacing: 14
                rowSpacing: 2
                Repeater {
                    model: ["", "Throttle", "Yaw", "Pitch", "Roll"]
                    Text { text: modelData; color: Theme.textMuted; font.pixelSize: 13 }
                }
                Text { text: "yollanan"; color: Theme.textMuted; font.pixelSize: 13 }
                Repeater {
                    model: ["throttle", "yaw", "pitch", "roll"]
                    Text { Layout.minimumWidth: 44; text: s.on ? s.percent(bridge.sticks[modelData]) : "—"; color: Theme.textPrimary; font.pixelSize: 14 }
                }
                Text { text: "PX4'ün aldığı"; color: Theme.textMuted; font.pixelSize: 13 }
                Repeater {
                    model: ["throttle", "yaw", "pitch", "roll"]
                    Text { objectName: "taken_" + modelData; Layout.minimumWidth: 44; text: s.percent(s.taken[modelData]); color: Theme.textPrimary; font.pixelSize: 14 }
                }
            }
            NoteText {
                objectName: "sticks_note"
                Layout.fillWidth: true
                text: s.problem !== "" ? s.problem
                      : s.on ? "Otomatik bir moddayken stick hızlı oynarsa PX4 Position'a geçer; geri dönmek için modu üstten yeniden seç."
                      : "Açınca fareyle sürükle; bırakınca ortaya döner. Yalnız simde."
                color: s.problem !== "" ? Theme.warn : Theme.textMuted
            }
        }
    }
}
