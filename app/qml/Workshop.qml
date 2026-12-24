import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: shop
    required property var grid
    required property var host
    readonly property var stateInfo: grid.workshop
    readonly property bool narrow: width<780
    readonly property bool cuts: stateInfo.type==="cutlist"
    color: host.surface
    Connections {
        target: shop.grid
        function onTabChanged() { query.clear(); sort.currentIndex=0; hide.checked=false }
    }
    function refresh() { grid.options(["","label","material","fence"][sort.currentIndex],hide.checked,query.text) }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: shop.narrow?8:18
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: shop.stateInfo.names?.[shop.stateInfo.index+1] || ""
                font.pixelSize: 21; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight
            }
            Label { text: shop.stateInfo.summary || ""; font.pixelSize: shop.narrow?13:16; font.bold: true }
            Tool { text: "Reset…"; onClicked: resetDialog.open() }
        }
        RowLayout {
            Layout.fillWidth: true
            TextField { id: query; placeholderText: "Filter by name"; Layout.fillWidth: true; onTextEdited: shop.refresh() }
            ComboBox { id: sort; model: shop.cuts?["Plan order","Label","Material","Fence setting"]:["Plan order","Label"]; onActivated: shop.refresh() }
            CheckBox { id: hide; text: "Hide done"; onToggled: shop.refresh() }
        }
        Label { visible: !!shop.stateInfo.error; text: shop.stateInfo.error || ""; color: host.warning }
        ListView {
            id: list
            objectName: "workItems"
            onVisibleChanged: if (visible) forceActiveFocus()
            activeFocusOnTab: true
            keyNavigationEnabled: true
            Keys.onSpacePressed: {
                const item=currentItem
                if(item && item.writable && !item.review){
                    const i=currentIndex
                    grid.itemAction(item.entry.id,item.entry.complete?"reset":"plus")
                    currentIndex=Math.min(i,count-1)
                }
            }
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            spacing: 8
            model: shop.stateInfo.items || []
            ScrollBar.vertical: ScrollBar {}
            Label { visible: !list.count && !shop.stateInfo.error; anchors.centerIn: parent; text: "No items to show"; color: host.muted }
            delegate: Rectangle {
                id: line
                required property var modelData
                required property int index
                readonly property var entry: modelData
                readonly property bool single: !shop.cuts && entry.requiredCount===1
                readonly property bool review: !!entry.warning
                readonly property bool writable: !entry.computed && !entry.error
                readonly property string group: shop.stateInfo.sort==="fence" ? entry.fence || "" : shop.stateInfo.sort==="material" ? entry.material || "" : ""
                width: list.width-12
                height: details.implicitHeight+24
                radius: 7
                color: review?host.hot:host.paper
                border.width: list.activeFocus && ListView.isCurrentItem ? 2 : 1
                border.color: list.activeFocus && ListView.isCurrentItem?"#4089c0":review?"#cc9e12":host.edge
                Rectangle { width: 4; height: parent.height-16; y: 8; radius: 2; color: line.entry.complete?"#45a071":"#ffd400" }
                ColumnLayout {
                    id: details
                    x: 16; y: 12; width: parent.width-30
                    spacing: 6
                    Label {
                        visible: line.group.length>0 && (!line.index || shop.stateInfo.items?.[line.index-1]?.[shop.stateInfo.sort]!==line.group)
                        text: (shop.stateInfo.sort==="fence"?"FENCE   ":"MATERIAL   ")+line.group
                        color: host.muted; font.bold: true; font.pixelSize: 12
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: shop.narrow?1:2
                        columnSpacing: 14
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 1
                            RowLayout {
                                Layout.fillWidth: true
                                TextField {
                                    Layout.fillWidth: true
                                    font.bold: true; font.pixelSize: 17
                                    padding: 2; background: null
                                    readOnly: !!line.entry.labelComputed
                                    text: line.entry.label || ""
                                    onEditingFinished: if(text!==line.entry.label) grid.editItem(line.entry.id,"label",text)
                                }
                                Label {
                                    text: line.entry.material || ""; color: host.muted
                                    elide: Text.ElideRight; Layout.maximumWidth: line.width*0.32
                                }
                            }
                            Label {
                                visible: !!line.entry.dimensions; Layout.fillWidth: true
                                text: line.entry.dimensions || ""; font.family: pad.mono; font.pixelSize: 21; font.bold: true
                                wrapMode: Text.Wrap
                            }
                            TextField {
                                visible: line.entry.notes!==undefined
                                Layout.fillWidth: true
                                text: line.entry.notes || ""
                                placeholderText: "Notes"
                                padding: 2; background: null
                                color: host.muted
                                readOnly: !!line.entry.notesComputed
                                onEditingFinished: if(text!==line.entry.notes) grid.editItem(line.entry.id,"notes",text)
                            }
                        }
                        RowLayout {
                            Layout.alignment: Qt.AlignRight
                            spacing: 6
                            CheckBox {
                                objectName: "task"+line.index
                                visible: line.single
                                enabled: line.writable && !line.review
                                checked: !!line.entry.complete
                                text: checked?"Done":"Mark done"
                                implicitHeight: 46
                                onClicked: grid.itemAction(line.entry.id,line.entry.complete?"reset":"all")
                            }
                            Tool {
                                visible: !line.single
                                text: "−"; font.pixelSize: 22; implicitWidth: 48; implicitHeight: 46
                                enabled: line.writable && line.entry.done>0 && !line.review
                                onClicked: grid.itemAction(line.entry.id,"minus")
                            }
                            Label { visible: !line.single; text: line.entry.done+" / "+line.entry.requiredCount; font.pixelSize: 19; font.bold: true; horizontalAlignment: Text.AlignHCenter; Layout.minimumWidth: 68 }
                            Tool {
                                visible: !line.single
                                objectName: "plus"+line.index
                                text: "+"; accent: enabled; font.pixelSize: 22; implicitWidth: 48; implicitHeight: 46
                                enabled: line.writable && line.entry.done<line.entry.requiredCount && !line.review
                                onClicked: grid.itemAction(line.entry.id,"plus")
                            }
                            Tool {
                                visible: !line.single
                                text: line.entry.complete?"Done":"All"; implicitHeight: 44
                                enabled: line.writable && !line.entry.complete && !line.review
                                onClicked: grid.itemAction(line.entry.id,"all")
                            }
                            Tool { text: "…"; hint: "More actions"; implicitHeight: 44; onClicked: more.popup()
                                Menu {
                                    id: more
                                    MenuItem { text: "Move up"; enabled: sort.currentIndex===0; onTriggered: grid.itemAction(line.entry.id,"up") }
                                    MenuItem { text: "Move down"; enabled: sort.currentIndex===0; onTriggered: grid.itemAction(line.entry.id,"down") }
                                    MenuItem { text: "Reset"; enabled: line.writable; onTriggered: grid.itemAction(line.entry.id,"reset") }
                                }
                            }
                        }
                    }
                    Label {
                        visible: !!text; Layout.fillWidth: true; wrapMode: Text.Wrap
                        text: line.entry.error || line.entry.warning || (line.entry.computed?"Completed is calculated. Edit its formula in the grid.":"")
                        color: host.warning; font.bold: true
                    }
                    RowLayout {
                        visible: line.review && line.writable
                        Tool { text: "Checked · retain"; enabled: line.entry.done<=line.entry.requiredCount; onClicked: grid.itemAction(line.entry.id,"retain") }
                        Tool { text: "Reset count"; onClicked: grid.itemAction(line.entry.id,"reset") }
                    }
                }
            }
        }
    }
    Dialog {
        id: resetDialog
        anchors.centerIn: parent
        title: "Reset all editable counts?"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: grid.itemAction("","resetAll")
        Label { text: "Includes hidden rows. Undo restores progress." }
    }
}
