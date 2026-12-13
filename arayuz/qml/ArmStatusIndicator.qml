// The drone's arm state in the top strip: always in sight, in both modes and in every view (Ahmet: "arm veya disarm
// olup olmadığını görmek istiyorum", with a picture of Mission Planner's HUD). Its own place: not tied to the attitude
// indicator, which is a card one may close. Mission Planner's look and timing (ExtLibs/Controls/HUD.cs, lines
// 3145-3172; drawstring's pen _p, line 3444): "DISARMED" in red (Brushes.Red) with a thin dark outline (#262728) as
// long as PX4 is disarmed; "ARMED" in the same red and larger (fontsize + 20 against + 10) for 8 s after the arm state
// changed (armedtimer: also when first seen armed, not again when the link comes back with the same state). Mission
// Planner then shows nothing; here "ARMED" stays in the normal size: the strip is the one place always in sight and an
// empty place could not be told from no information. Never a guess (Mission Planner's HUD says DISARMED with no
// vehicle): before any heartbeat, 3 s without one (PX4 silent: MavlinkDecoder::HEARTBEAT_TIMEOUT_MS) and with two PX4
// of one number (their armed bits mixed) it is a grey "—", the tip says why. The state is HEARTBEAT's
// MAV_MODE_FLAG_SAFETY_ARMED (MavlinkSource.armed: PX4 sends it once a second, the window reads it 5 times a second).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Item {
    id: a
    objectName: "arm_state"
    readonly property color red: "#ff0000"            // Mission Planner: Brushes.Red
    readonly property color outlineColor: "#262728"   // Mission Planner: drawstring's pen (_p)
    // Mission Planner's sizes against its HUD's text (fontsize + 10, fontsize + 20; 22 and 32 px on a 370 px HUD), the
    // smaller one as large as the strip allows at 1366 px with every sim button and the longest mode name
    readonly property int baseSize: 18
    readonly property int bigSize: 26                 // the 8 s after a change
    readonly property var info: stateOf(mavlink.everConnected, mavlink.connected, mavlink.duplicateSysId, mavlink.armed)
    readonly property bool known: info.known
    readonly property bool armed: known && info.armed
    readonly property string text: info.text
    readonly property string tip: info.tip
    readonly property bool outlined: known
    readonly property color textColor: known ? red : Theme.textMuted
    readonly property bool emphasis: armed && emphasisTimer.running
    readonly property int fontSize: emphasis ? bigSize : baseSize

    // the state of the indicator from what the MAVLink summary says: { known, armed, text, tip }
    function stateOf(everConnected, connected, duplicate, armedBit) {
        var unknown = function (why) { return { known: false, armed: false, text: "—", tip: "Arm durumu bilinmiyor: " + why } }
        if (!everConnected) return unknown("QGC'den MAVLink gelmiyor (PX4'ün HEARTBEAT'i hiç gelmedi)")
        if (!connected) return unknown("PX4 sustu (3 sn'dir HEARTBEAT yok); son değer gösterilmez")
        if (duplicate) return unknown("aynı sistem numarasıyla iki PX4 yolluyor, arm bitleri karışık")
        return armedBit ? { known: true, armed: true, text: "ARMED", tip: "PX4 arm'lı: motorlar dönebilir.\nPX4'ün HEARTBEAT'inden (saniyede bir), Mission Planner'daki gibi." }
                        : { known: true, armed: false, text: "DISARMED", tip: "PX4 disarm: motorlar kapalı.\nPX4'ün HEARTBEAT'inden (saniyede bir), Mission Planner'daki gibi." }
    }

    // Mission Planner's armedtimer: a change of the arm state from the last one known (none known yet counts as disarmed)
    // (from info itself: in a handler of known, the binding of armed may not have followed yet)
    property bool lastArmed: false
    onInfoChanged: follow(info)
    Component.onCompleted: follow(info)
    function follow(i) {
        if (!i.known) return
        if (i.armed && !lastArmed) emphasisTimer.restart()
        if (!i.armed) emphasisTimer.stop()
        lastArmed = i.armed
    }
    Timer { id: emphasisTimer; interval: 8000 }

    // as wide as the widest word, so that nothing beside it moves when the state changes
    Text { id: widest; visible: false; text: "DISARMED"; font.pixelSize: a.baseSize; font.bold: true }
    Text { id: widestBig; visible: false; text: "ARMED"; font.pixelSize: a.bigSize; font.bold: true }
    implicitWidth: Math.max(widest.implicitWidth, widestBig.implicitWidth) + 4
    implicitHeight: 32

    Text {
        objectName: "arm_state_text"
        anchors.centerIn: parent
        text: a.text
        color: a.textColor
        font.pixelSize: a.fontSize
        font.bold: true
        style: a.outlined ? Text.Outline : Text.Normal
        styleColor: a.outlineColor
    }

    HoverHandler { id: hover }
    ToolTip {
        id: tipBox
        objectName: "arm_state_tip"
        visible: hover.hovered
        delay: 300
        text: a.tip
        width: tipText.implicitWidth + leftPadding + rightPadding
        contentItem: Text { id: tipText; text: tipBox.text; font: tipBox.font; color: tipBox.palette.toolTipText }
    }
}
