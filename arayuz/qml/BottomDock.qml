// The bottom dock under the camera. Every open panel of it is a tab (as panels docked together in Unity, Unreal and
// Godot); × on the tab closes that panel. Rota, Klavye and Kumanda exist only in the sim.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "."

Rectangle {
    id: dock
    property var root
    color: Theme.card
    radius: 4
    border.color: "#303030"
    clip: true

    readonly property var tabs: {
        var s = []
        var names = { route: "Rota", health: "Sağlık", records: "Kayıtlar", events: "Olaylar", keyboard: "Klavye", sticks: "Kumanda" }
        var order = ["route", "health", "records", "events", "keyboard", "sticks"]
        for (var i = 0; i < order.length; i++) if (root.isShown(order[i])) s.push({ name: order[i], label: names[order[i]] })
        return s
    }

    Row {
        id: tabRow
        x: 8
        y: 6
        height: 28
        spacing: 2
        Repeater {
            model: dock.tabs
            Rectangle {
                objectName: "tab_" + modelData.name
                readonly property bool inFront: dock.root.bottomTab === modelData.name
                width: tabText.implicitWidth + 44
                height: 28
                radius: 3
                color: inFront ? Theme.raised : tabArea.containsMouse ? "#2f2f2f" : "transparent"
                Rectangle { visible: parent.inFront; anchors.bottom: parent.bottom; width: parent.width; height: 2; color: Theme.accent }
                Text {
                    id: tabText
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label
                    color: parent.inFront ? Theme.textPrimary : Theme.textSecondary
                    font.bold: parent.inFront
                    font.pixelSize: 14
                }
                MouseArea { id: tabArea; anchors.fill: parent; hoverEnabled: true; onClicked: dock.root.setBottomTab(modelData.name) }
                Text {
                    objectName: "tabclose_" + modelData.name
                    anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    text: "×"
                    color: closeArea.containsMouse ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 17
                    MouseArea { id: closeArea; anchors.fill: parent; anchors.margins: -4; hoverEnabled: true
                                onClicked: dock.root.setPanelOpen(modelData.name, false) }
                }
            }
        }
    }

    StackLayout {
        anchors { top: tabRow.bottom; left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8; topMargin: 6 }
        currentIndex: ["route", "records", "events", "keyboard", "health", "sticks"].indexOf(dock.root.bottomTab)

        RouteContent { root: dock.root }

        // Kayıtlar: the trial folders (spec 8, task group 6)
        RecordsContent { root: dock.root }

        // Olaylar: what happened, newest first
        ListView {
            clip: true
            model: dock.root.events
            delegate: Row {
                spacing: 10
                height: 20
                Text { width: 76; text: clockText; color: Theme.textMuted; font.family: Theme.monoFont; font.pixelSize: 14 }
                Rectangle { y: 6; width: 8; height: 8; radius: 4; color: Theme.levelColor(kind === 1 ? 1 : kind) }
                Text { text: message; textFormat: Text.PlainText; color: Theme.textPrimary; font.pixelSize: 14 }
            }
        }

        // Klavye (sim): the person walked with W A S D (panel.md)
        KeyboardContent { root: dock.root }

        // Sağlık (spec 11): vibration, EKF, the telemetry link
        HealthContent { root: dock.root }

        // Kumanda (sim): the on-screen sticks
        SticksContent { root: dock.root }
    }
}
