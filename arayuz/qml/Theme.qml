// Colours and small helpers of the interface: QGroundControl's dark theme, as in the v2 design.
pragma Singleton
import QtQuick 2.15

QtObject {
    readonly property color page: "#222222"
    readonly property color strip: "#1b1b1b"
    readonly property color card: "#282828"
    readonly property color raised: "#333333"
    readonly property color line: "#474747"
    readonly property color textPrimary: "#ffffff"
    readonly property color textSecondary: "#bfbfbf"
    readonly property color textMuted: "#a6a6a6"     // 6.1 against a card (4.4 before): texts easy to read
    readonly property color textDisabled: "#8c8c8c"  // closed buttons and lists: still look closed
    readonly property color accent: "#3A9BDC"
    readonly property color accentDark: "#1f4f70"
    readonly property color good: "#00e04b"
    readonly property color warn: "#de8500"
    readonly property color bad: "#f32836"
    readonly property color grey: "#6a6a6a"
    readonly property string monoFont: "Ubuntu Mono"

    // camera of x500_kamera_35 (tez/sim/models/x500_kamera_35/model.sdf)
    readonly property real hfov: 66.0   // [deg] horizontal_fov 1.151917 rad
    readonly property real vfov: 40.1   // [deg] from the 2304 x 1296 picture
    readonly property real cameraTilt: 35.0  // [deg] down
    readonly property real wantedDistance: 12.0 // [m] AUTO FOLLOW default distance (shown as a guide only)

    // a number with a decimal comma, as Turkish is written
    // (a small negative one rounds to "-0.0": written without its minus)
    function num(x, digits) { return Number(x).toFixed(digits).replace(/^-(0(\.0*)?)$/, "$1").replace(".", ","); }
    // level of a status: 0 good, 1 no information (does not count as a fault), 2 warning, 3 fault
    function levelColor(s) { return s === 0 ? good : s === 2 ? warn : s === 3 ? bad : grey; }
}
