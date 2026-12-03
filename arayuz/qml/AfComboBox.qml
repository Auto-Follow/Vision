// A drop-down choice in the dark style.
import QtQuick 2.15
import QtQuick.Controls 2.15
import "."

ComboBox {
    id: s
    implicitHeight: 30
    font.pixelSize: 14
    focusPolicy: Qt.NoFocus

    contentItem: Text {
        leftPadding: 10
        rightPadding: s.indicator.width + 4
        text: s.displayText
        font: s.font
        color: s.enabled ? Theme.textPrimary : Theme.textDisabled
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Text {
        x: s.width - width - 10
        y: (s.height - height) / 2
        text: "▾"
        color: Theme.textSecondary
        font.pixelSize: 14
    }
    background: Rectangle {
        radius: 3
        color: s.pressed ? "#3d3d3d" : "#1e1e1e"
        border.color: s.hovered ? "#5a5a5a" : Theme.line
        opacity: s.enabled ? 1 : 0.6
    }
    delegate: ItemDelegate {
        objectName: s.objectName !== "" ? s.objectName + "_" + index : "" // tests pick an entry by its place
        width: s.width
        height: 30
        highlighted: s.highlightedIndex === index
        contentItem: Text {
            text: s.textAt(index)
            color: Theme.textPrimary
            font.pixelSize: 14
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle { color: highlighted ? Theme.accentDark : "#2a2a2a" }
    }
    popup: Popup {
        y: s.height + 2
        width: s.width
        implicitHeight: Math.min(contentItem.implicitHeight + 2, 320)
        padding: 1
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: s.popup.visible ? s.delegateModel : null
            currentIndex: s.highlightedIndex
        }
        background: Rectangle { color: "#2a2a2a"; border.color: Theme.line; radius: 3 }
    }
}
