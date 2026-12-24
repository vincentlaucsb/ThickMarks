import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: pane
    required property var host
    required property var model
    required property var documents
    signal browse()
    color: host.surface
    clip: true
    function openRecent(path) {
        const window=host
        window.guard(() => files.openRecent(path))
    }
    function useItem(item, action) {
        const window=host
        const grid=pane.model
        const id=item.id
        const next=item.tabs[(item.tabs.indexOf(grid.current)+1)%item.tabs.length]
        window.switchItem(function(){
            if (action==="solo") grid.openSolo(id)
            else if (action==="visit") grid.activate(next)
            else if (action==="separate") grid.arrange(id,true)
            else grid.shareItem(id,action==="add")
            if (window.overlaySidebar) window.sidebarOpen=false
        })
    }
    component Section: Label {
        color: pane.host.muted
        font.letterSpacing: 1.2
        font.bold: true
        font.pixelSize: 11
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 9
        RowLayout {
            Layout.fillWidth: true
            Label { text: "Files"; font.pixelSize: 19; font.bold: true; Layout.fillWidth: true }
            Tool { text: "Open…"; onClicked: pane.browse() }
            Tool { text: "×"; hint: "Hide files"; onClicked: pane.host.sidebarOpen=false }
        }
        Tool {
            Layout.fillWidth: true
            text: "Quick scratchpad"
            accent: pane.documents.quickPad
            onClicked: if(!pane.documents.quickPad) pane.host.guard(() => files.openQuickPad())
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: pane.host.edge }
        Section { text: "PROJECT ITEMS" }
        TextField {
            id: filter
            Layout.fillWidth: true
            placeholderText: "Find an item"
            visible: pane.model.items.length>3
        }
        Label {
            text: pane.model.project ? "Click a name to switch tabs. Add shows it here too." : "Use + Tab to start a project."
            color: pane.host.muted
            font.pixelSize: 12
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        ListView {
            id: items
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: pane.model.items.filter(i => !filter.visible || i.name.toLowerCase().includes(filter.text.toLowerCase()))
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: row
                required property var modelData
                readonly property var entry: modelData
                readonly property bool shared: entry.tabs.length>1
                readonly property string action: entry.available ? "add" : !entry.here ? "visit" :
                    shared ? "remove" : pane.host.combined ? "separate" : ""
                width: items.width-5
                height: 58
                radius: 5
                color: entry.here ? pane.host.hot : pane.host.paper
                Rectangle { width: 3; height: parent.height-10; y: 5; color: "#ffd400"; visible: row.entry.here }
                ItemDelegate {
                    id: visit
                    anchors.left: parent.left
                    anchors.right: membership.left
                    anchors.verticalCenter: parent.verticalCenter
                    height: parent.height
                    padding: 9
                    Accessible.name: row.entry.name
                    background: Rectangle { color: visit.hovered ? pane.host.edge : "transparent"; radius: 4 }
                    contentItem: Column {
                        spacing: 3
                        Label { width: parent.width; text: row.entry.name; font.bold: row.entry.here; elide: Text.ElideRight; textFormat: Text.PlainText }
                        Label { width: parent.width; color: pane.host.muted; font.pixelSize: 11; elide: Text.ElideRight
                            text: row.entry.kind+"  ·  "+row.entry.tabs.length+(row.shared ? " tabs" : " tab") }
                    }
                    onClicked: pane.useItem(row.entry,"visit")
                    ToolTip.visible: hovered
                    ToolTip.text: row.entry.name
                }
                Tool {
                    id: membership
                    objectName: "membership"+row.entry.name
                    anchors.right: parent.right
                    anchors.rightMargin: 5
                    anchors.verticalCenter: parent.verticalCenter
                    visible: row.action!==""
                    width: visible ? implicitWidth : 0
                    text: ({add:"Add",visit:"Go to",remove:"Hide here",separate:"Separate"})[row.action] || ""
                    hint: row.action==="add" ? "Show here too" : row.action==="remove" ? "Remove from this tab only" : text
                    onClicked: pane.useItem(row.entry,row.action)
                }
            }
            Label {
                visible: items.count===0
                text: "No matching items"
                color: pane.host.muted
            }
        }
        Tool {
            visible: pane.host.combined
            Layout.fillWidth: true
            text: "Open item in its own tab…"
            onClicked: solo.popup()
            Menu {
                id: solo
                Repeater {
                    model: pane.host.members
                    MenuItem {
                        required property var modelData
                        text: modelData.name
                        onTriggered: pane.useItem(modelData,"solo")
                    }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: pane.host.edge; visible: recent.count>0 }
        Section { text: "RECENT FILES"; visible: recent.count>0 }
        ListView {
            id: recent
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight,pane.height*0.21)
            clip: true
            model: pane.documents.recent
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                required property string modelData
                width: recent.width-6
                height: 32
                text: modelData.split(/[\\/]/).pop()
                ToolTip.visible: hovered
                ToolTip.text: modelData
                onClicked: pane.openRecent(modelData)
            }
        }
    }
}
