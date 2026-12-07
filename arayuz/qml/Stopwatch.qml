// The stopwatch QGC's value bar shows for the flight time (InstrumentValueIcons/timer.svg), drawn: the crown, a ring and
// one hand. Drawn rather than written: the interface's font (Ubuntu) has no "⏱".
import QtQuick 2.15
import "."

Item {
    id: w
    property real size: 13
    property color color: Theme.textMuted
    readonly property real line: Math.max(1.2, size / 10)
    width: size
    height: size

    Rectangle { x: (w.size - width) / 2; y: 0; width: w.size * 0.36; height: w.line; color: w.color }
    Rectangle { x: (w.size - width) / 2; y: 0; width: w.line; height: w.size * 0.22; color: w.color }
    Rectangle {
        x: (w.size - width) / 2
        y: w.size - height
        width: w.size * 0.82
        height: width
        radius: width / 2
        color: "transparent"
        border.width: w.line
        border.color: w.color
        antialiasing: true
    }
    Rectangle {
        x: (w.size - width) / 2
        y: w.size * 0.59 - height
        width: w.line
        height: w.size * 0.28
        color: w.color
        antialiasing: true
        transformOrigin: Item.Bottom
        rotation: 45
    }
}
