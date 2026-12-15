// A button in QGroundControl's dark style. primary = the main action (blue), chosen = a pressed toggle,
// danger = red frame (stop).
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

Button {
    id: d
    property bool primary: false
    property bool chosen: false
    property bool danger: false
    property string tip: ""
    property real flash: 0          // 0..1: an orange tint over the button (the flight mode flashes when it changes)
    property bool hoveredWhileOff: false   // a disabled button gets no hover: its parent tells, for a tip that says why
    readonly property bool tipShown: tip !== "" && (hovered || hoveredWhileOff) && !menuOpen
    property bool menuOpen: false   // a menu button: its tip is not over the menu it opened
    property int fontSize: 14
    hoverEnabled: true
    focusPolicy: Qt.NoFocus
    implicitHeight: 28
    leftPadding: 10
    rightPadding: 10
    topPadding: 4
    bottomPadding: 4
    font.pixelSize: fontSize

    contentItem: Text {
        text: d.text
        font: d.font
        color: !d.enabled ? Theme.textDisabled : (d.primary || d.chosen) ? "white" : d.danger ? "#ffb3b8" : Theme.textPrimary
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: 3
        color: Qt.tint((d.primary || d.chosen) ? (d.down ? Qt.darker(Theme.accent, 1.25) : Theme.accent)
                       : d.down ? "#404040" : d.hovered && d.enabled ? "#3b3b3b" : Theme.raised,
                       Qt.rgba(Theme.warn.r, Theme.warn.g, Theme.warn.b, d.flash))
        border.width: 1
        border.color: d.danger ? Theme.bad : (d.primary || d.chosen) ? Theme.accent : Theme.line
        opacity: d.enabled ? 1 : 0.6
    }
    ToolTip.visible: tipShown
    ToolTip.text: tip
    ToolTip.delay: 400
}
