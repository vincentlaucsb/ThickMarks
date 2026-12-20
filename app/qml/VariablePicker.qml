import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Popup {
    id: picker
    objectName: "variablePicker"
    required property var host
    required property TextEdit editor
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 16
    width: Math.min(host.width-32, 494)
    height: stack.implicitHeight + padding*2

    property int start
    property int end
    readonly property int rowHeight: 38
    readonly property int capacity: Math.max(3,Math.floor((host.height*0.72-110)/rowHeight))
    readonly property var available: visible && !pad.busy ? pad.variablesBefore(start) : []
    readonly property bool searchable: available.length>capacity || filter.text.length>0
    readonly property var matches: {
        const term=filter.text.trim().toLowerCase()
        return term ? available.filter(v => v.name.toLowerCase().includes(term)) : available
    }

    function show() {
        start=editor.selectionStart
        end=editor.selectionEnd
        filter.clear()
        open()
    }
    function choose(index) {
        if(index<0 || index>=matches.length || pad.busy)return
        const name=matches[index].name
        const position=pad.insertVariable(start,end,name)
        if(position>=0)editor.cursorPosition=position
        close()
    }
    function navigate(event) {
        switch(event.key) {
        case Qt.Key_Up: list.decrementCurrentIndex(); break
        case Qt.Key_Down: list.incrementCurrentIndex(); break
        case Qt.Key_Return:
        case Qt.Key_Enter: choose(list.currentIndex); break
        default: return
        }
        event.accepted=true
    }
    onOpened: searchable ? filter.forceActiveFocus() : list.forceActiveFocus()
    onSearchableChanged: if (opened) searchable ? filter.forceActiveFocus() : list.forceActiveFocus()
    onClosed: editor.forceActiveFocus()
    background: Rectangle { color: picker.host.paper; radius: 7; border.color: picker.host.edge }

    ColumnLayout {
        id: stack
        width: parent.width
        spacing: 10
        RowLayout {
            Label { text: "Insert variable"; font.bold: true; font.pixelSize: 17 }
            Label {
                visible: picker.available.length>0
                text: filter.text ? picker.matches.length+" of "+picker.available.length : picker.available.length
                color: picker.host.muted
                font.pixelSize: 13
            }
            Item { Layout.fillWidth: true }
            Label { text: "Esc to close"; color: picker.host.muted; font.pixelSize: 12 }
        }
        TextField {
            id: filter
            objectName: "variableSearch"
            Layout.fillWidth: true
            placeholderText: "Search variables"
            placeholderTextColor: picker.host.muted
            color: picker.host.ink
            font.pixelSize: 15
            Accessible.name: placeholderText
            visible: picker.searchable
            Keys.onPressed: event => picker.navigate(event)
        }
        ListView {
            id: list
            objectName: "variableList"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(picker.capacity,Math.max(1,count))*picker.rowHeight
            model: picker.matches
            clip: true
            keyNavigationWraps: true
            onModelChanged: currentIndex=model.length ? 0 : -1
            Keys.onPressed: event => picker.navigate(event)
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                id: option
                required property int index
                required property var modelData
                width: list.width-10
                height: picker.rowHeight
                onClicked: picker.choose(index)
                hoverEnabled: true
                Accessible.name: modelData.name + ", " + modelData.value
                background: Rectangle {
                    color: option.ListView.isCurrentItem ? picker.host.hot : option.hovered ? picker.host.surface : "transparent"
                    radius: 4
                    Rectangle { visible: option.ListView.isCurrentItem; width: 4; height: parent.height; color: "#ffd400" }
                }
                contentItem: RowLayout {
                    Label {
                        Layout.fillWidth: true
                        text: option.modelData.name
                        font.family: pad.mono
                        font.pixelSize: 15
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.maximumWidth: option.width*0.45
                        text: option.modelData.value
                        font.family: pad.mono
                        font.pixelSize: 15
                        elide: Text.ElideRight
                        color: picker.host.muted
                    }
                }
            }
            Label {
                visible: !list.count
                anchors.centerIn: parent
                text: pad.busy ? "Calculating…" : picker.available.length ? "No matches" : "Define a variable on a previous line."
                color: picker.host.muted
            }
        }
    }
}
