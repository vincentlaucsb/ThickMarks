import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

FocusScope {
    id: root
    required property var host
    required property var model
    signal exportValues()
    signal saveProject()
    readonly property var stateInfo: model.info
    readonly property int r: stateInfo.row ?? 0
    readonly property int c: stateInfo.col ?? 0
    property bool searching: false
    property bool measuring: false
    property bool editing: false
    property var targetCell
    function focusGrid() {
        if (model.workshop.index<0) surface.forceActiveFocus()
    }
    function commitPending() {
        if (editing) finish(inlineEdit,0,0,false)
        else if (formula.activeFocus && formula.text!==stateInfo.source) finish(formula,0,0,false)
        else if (model.workshop.index>=0) root.forceActiveFocus()
    }
    function reveal() {
        if (!stateInfo.empty) table.positionViewAtCell(Qt.point(c,r), TableView.Contain)
    }
    function move(dr,dc,extend) {
        model.select(r+dr,c+dc,extend)
        reveal()
    }
    function start(initial) {
        targetCell=table.itemAtCell(Qt.point(c,r))
        // Keyboard focus can precede the first SplitView layout by one frame.
        if (!targetCell) Qt.callLater(function(){
            if (editing) targetCell=table.itemAtCell(Qt.point(c,r))
        })
        editing=true
        inlineEdit.text=initial===undefined ? stateInfo.source : initial
        inlineEdit.modified=initial!==undefined
        inlineEdit.forceActiveFocus()
        inlineEdit.cursorPosition=inlineEdit.length
    }
    function finish(editor,dr,dc,cancel) {
        const source=editor.text
        editor.modified=false
        editing=false
        if (!cancel) model.commit(source)
        editor.text=stateInfo.source ?? ""
        focusGrid()
        if (dr || dc) move(dr,dc,false)
    }
    function act(op) { model.action(op); focusGrid() }
    Component.onCompleted: focusGrid()
    Connections {
        target: root.model
        function onSelectionChanged() {
            formula.modified=false
            formula.text=root.stateInfo.source ?? ""
            location.text=root.stateInfo.address ?? ""
            aliasEdit.text=root.stateInfo.alias ?? ""
        }
    }
    component SourceEditor: TextField {
        property bool modified: false
        onTextEdited: modified=true
        font.family: pad.mono
        selectByMouse: true
        Keys.priority: Keys.BeforeItem
        Keys.onPressed: event => {
            if (event.key===Qt.Key_Escape) root.finish(this,0,0,true)
            else if (event.key===Qt.Key_Return || event.key===Qt.Key_Enter) root.finish(this,1,0,false)
            else if (event.key===Qt.Key_Tab) root.finish(this,0,1,false)
            else { event.accepted=false; return }
            event.accepted=true
        }
        onEditingFinished: if (!activeFocus && modified && (this===formula || root.editing)) {
            modified=false
            root.editing=false
            root.model.commit(text)
        }
    }
    component StepButton: Tool {
        Layout.preferredWidth: 26
        Layout.preferredHeight: 27
        Layout.minimumWidth: 22
        font.pixelSize: 16
        focusPolicy: Qt.NoFocus
        opacity: enabled ? 1 : 0.4
    }
    ColumnLayout {
        anchors.fill: parent
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 8; Layout.rightMargin: 8
            ComboBox {
                id: views
                objectName: "viewSelector"
                Layout.preferredWidth: Math.max(85,Math.min(210,root.width-235))
                model: root.model.workshop.names || []
                currentIndex: (root.model.workshop.index ?? -1)+1
                onActivated: i => root.model.flushSketch(()=>{root.model.setView(i-1);if(!i) root.focusGrid()})
            }
            Tool { text: "+ View"; onClicked: root.model.flushSketch(()=>mapping.open()) }
            Item { Layout.fillWidth: true }
            Tool { text: "Undo"; onClicked: root.model.flushSketch(()=>root.model.history(false)) }
            Tool { text: "Redo"; onClicked: root.model.flushSketch(()=>root.model.history(true)) }
        }
        Workshop {
            visible: root.model.workshop.index>=0
            grid: root.model
            host: root.host
            Layout.fillWidth: true;Layout.fillHeight: true
        }
        ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: root.model.workshop.index===-1
        spacing: 1
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 46
            color: host.surface
            RowLayout {
                anchors.fill: parent
                anchors.margins: 7
                spacing: 5
                TextField {
                    id: location
                    Layout.preferredWidth: 66
                    text: root.stateInfo.address ?? ""
                    onAccepted: { root.model.go(text);root.reveal();root.focusGrid() }
                    Accessible.name: "Cell address"
                }
                TextField {
                    id: aliasEdit
                    visible: parent.width>650
                    Layout.preferredWidth: 132
                    placeholderText: "Name cell"
                    text: root.stateInfo.alias ?? ""
                    onAccepted: { root.model.alias(text);root.focusGrid() }
                }
                Label { text: "ƒx"; color: host.muted; font.italic: true; font.pixelSize: 17 }
                SourceEditor {
                    id: formula
                    objectName: "formula"
                    text: root.stateInfo.source ?? ""
                    Layout.fillWidth: true
                    placeholderText: "Value or =formula"
                    Keys.onDownPressed: root.focusGrid()
                    Accessible.name: "Formula"
                }
                Tool { text: "ƒ"; hint: "Functions and aliases"; onClicked: functions.popup()
                    Menu {
                        id: functions
                        height: Math.min(root.height-80,360)
                        Instantiator {
                            model: root.model.suggestions
                            MenuItem {
                                required property string modelData
                                text: modelData
                                onTriggered: {
                                    if (!formula.text.length) formula.text="="
                                    formula.insert(formula.cursorPosition,modelData)
                                    formula.forceActiveFocus()
                                }
                            }
                            onObjectAdded: (i,item) => functions.insertItem(i,item)
                            onObjectRemoved: (i,item) => functions.removeItem(item)
                        }
                    }
                }
                Tool { objectName: "measure"; text: root.width<455?"Units":"Measure"; accent: root.measuring; onClicked: root.measuring=!root.measuring }
                Tool { text: "Edit ▾"; onClicked: operations.popup()
                    Menu {
                        id: operations
                        MenuItem { text: "Undo"; onTriggered: root.model.history(false) }
                        MenuItem { text: "Redo"; onTriggered: root.model.history(true) }
                        MenuItem {
                            text: "Turn into counter"
                            enabled: !!root.stateInfo.canCount
                            onTriggered: {
                                const source = root.stateInfo.source
                                root.model.commit("=COUNTER(" + (source.startsWith("=") ? source.slice(1) : source) + ")")
                                root.focusGrid()
                            }
                        }
                        MenuItem { text: "Insert row"; onTriggered: root.act("insert row") }
                        MenuItem { text: "Delete row"; onTriggered: root.act("delete row") }
                        MenuItem { text: "Insert column"; onTriggered: root.act("insert column") }
                        MenuItem { text: "Delete column"; onTriggered: root.act("delete column") }
                        MenuItem { text: "Move column left"; onTriggered: root.act("left") }
                        MenuItem { text: "Move column right"; onTriggered: root.act("right") }
                        MenuItem { text: "Sort ascending"; onTriggered: root.act("sort") }
                        MenuItem { text: "Sort descending"; onTriggered: root.act("reverse") }
                        MenuItem { text: "Source order"; onTriggered: root.act("unsort") }
                        MenuItem { text: "Find, replace or filter"; onTriggered: root.searching=!root.searching }
                        MenuItem { text: root.stateInfo.formulas?"Disable formulas":"Enable formulas"; onTriggered: root.act("formulas") }
                        MenuItem { text: "Export decimal inches…"; onTriggered: losses.open() }
                        MenuItem { text: "Save As Project…"; onTriggered: root.saveProject() }
                    }
                }
            }
        }
        RowLayout {
            visible: root.searching
            Layout.fillWidth: true
            TextField { id: search; placeholderText: "Find"; Layout.fillWidth: true; onAccepted: next.clicked() }
            Tool { id: next; text: "Next"; onClicked: {root.model.find(search.text,"",false);root.reveal()} }
            TextField { id: replacement; placeholderText: "Replace"; Layout.fillWidth: true }
            Tool { text: "Replace all"; onClicked: root.model.find(search.text,replacement.text,true) }
            TextField { placeholderText: "Filter rows"; Layout.fillWidth: true; onTextEdited: root.model.filter(text) }
        }
        Rectangle {
            visible: root.measuring
            Layout.fillWidth: true
            implicitHeight: measure.height+16
            color: host.paper
            Column {
                id: measure
                x: 8; y: 8; width: parent.width-16
                spacing: 6
                Flow {
                    width: parent.width; spacing: 5
                    ComboBox { id: units; model: ["Original","in","decimal-in","ft-in","ft","mm","cm","m","tape"]; currentIndex: Math.max(0,model.indexOf(root.stateInfo.unit)) }
                    ComboBox { id: precision; model: ["1/2","1/4","1/8","1/16","1/32","1/64"]; currentIndex: Math.max(0,model.indexOf("1/"+root.stateInfo.divisions)) }
                    ComboBox { id: mode; model: ["Nearest","Down","Up"]; currentIndex: root.stateInfo.rounding ?? 0 }
                    Tool { text: "Apply to selection"; onClicked: root.model.formatCells(units.currentIndex?units.currentText:"",2<<precision.currentIndex,mode.currentIndex,false) }
                    Tool { text: "Project default"; onClicked: root.model.formatCells(units.currentIndex?units.currentText:"",2<<precision.currentIndex,mode.currentIndex,true) }
                }
                Label {
                    width: parent.width; wrapMode: Text.Wrap
                    text: root.stateInfo.mark ? "Calculated   "+root.stateInfo.exact+"    ·    "+root.stateInfo.decimal+"    ·    "+root.stateInfo.metric+"      Tape   "+root.stateInfo.mark : "Select a length to see its tape mark."
                }
                Tape { visible: !!root.stateInfo.mark; width: parent.width; dataSet: root.stateInfo; divisions: root.stateInfo.divisions || 16 }
            }
        }
        Rectangle {
            id: surface
            objectName: "gridSurface"
            focus: true
            color: host.edge
            Layout.fillWidth: true; Layout.fillHeight: true
            Keys.priority: Keys.BeforeItem
            Keys.onPressed: e => {
                const extend=!!(e.modifiers&Qt.ShiftModifier)
                const ctrl=!!(e.modifiers&Qt.ControlModifier)
                e.accepted=true
                if (ctrl) {
                    if(e.key===Qt.Key_Z || e.key===Qt.Key_Y) root.model.history(extend || e.key===Qt.Key_Y)
                    else if(e.key===Qt.Key_C)root.act("copy")
                    else if(e.key===Qt.Key_X)root.act("cut")
                    else if(e.key===Qt.Key_V)root.act("paste")
                    else if(e.key===Qt.Key_D)root.act("fill")
                    else if(e.key===Qt.Key_F){root.searching=true;search.forceActiveFocus();search.selectAll()}
                    else e.accepted=false
                } else if (e.key===Qt.Key_Left) root.move(0,-1,extend)
                else if (e.key===Qt.Key_Right || e.key===Qt.Key_Tab) root.move(0,1,extend)
                else if (e.key===Qt.Key_Up) root.move(-1,0,extend)
                else if (e.key===Qt.Key_Down || e.key===Qt.Key_Return || e.key===Qt.Key_Enter) root.move(1,0,extend)
                else if (e.key===Qt.Key_F2) root.start()
                else if (e.key===Qt.Key_Space && root.stateInfo.counter) root.model.stepCounter(root.r,root.c,extend ? -1 : 1)
                else if (e.key===Qt.Key_Delete || e.key===Qt.Key_Backspace) root.act("clear")
                else if (e.text.length && e.text.charCodeAt(0)>=32) root.start(e.text)
                else e.accepted=false
            }
            HorizontalHeaderView {
                id: letters
                syncView: table
                anchors.left: table.left; anchors.right: parent.right; height: 30
                clip: true; resizableColumns: true
                delegate: Rectangle {
                    required property string display
                    required property int column
                    implicitWidth: 142;implicitHeight: 30
                    color: column===root.c ? host.hot : host.surface
                    Label { anchors.centerIn: parent; text: parent.display; font.bold: true; color: host.ink }
                }
            }
            VerticalHeaderView {
                syncView: table
                anchors.top: table.top;anchors.bottom: parent.bottom; width: 56
                clip: true
                delegate: Rectangle {
                    required property string display
                    required property int row
                    implicitWidth: 56;implicitHeight: 34
                    color: row===root.r ? host.hot : host.surface
                    Label { anchors.centerIn: parent; text: parent.display; color: host.muted }
                }
            }
            TableView {
                id: table
                objectName: "sheetTable"
                anchors.fill: parent;anchors.leftMargin: 57;anchors.topMargin: 31
                clip: true; model: root.model
                rowSpacing: 1; columnSpacing: 1
                resizableColumns: true
                ScrollBar.horizontal: ScrollBar {}
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: field
                    required property string display
                    required property int counterGoal
                    required property int row
                    required property int column
                    implicitWidth: 142;implicitHeight: 34
                    color: row>=root.stateInfo.top && row<=root.stateInfo.bottom && column>=root.stateInfo.left && column<=root.stateInfo.right ? host.hot : host.paper
                    border.width: row===root.r && column===root.c ? 2 : 0
                    border.color: "#d5a700"
                    Label {
                        visible: field.counterGoal < 0
                        anchors.fill: parent;anchors.margins: 7
                        verticalAlignment: Text.AlignVCenter
                        textFormat: Text.PlainText; text: field.display; elide: Text.ElideRight
                        color: text.startsWith("#") ? host.warning : host.ink
                        font.family: pad.mono
                        font.pixelSize: 14
                    }
                    MouseArea {
                        anchors.fill: parent
                        onPressed: e => {root.focusGrid();root.model.select(row,column,!!(e.modifiers&Qt.ShiftModifier))}
                        onDoubleClicked: root.start()
                        onPositionChanged: e => {
                            if (!pressed) return
                            const p=mapToItem(table.contentItem,e.x,e.y)
                            const cell=table.cellAtPosition(p,true)
                            if(cell.x>=0 && cell.y>=0)root.model.select(cell.y,cell.x,true)
                        }
                    }
                    Loader {
                        anchors.fill: parent
                        anchors.margins: 3
                        active: field.counterGoal >= 0
                        sourceComponent: RowLayout {
                            spacing: 2
                            readonly property int done: Number(field.display)
                            readonly property int goal: field.counterGoal
                            function step(delta) {
                                root.commitPending()
                                root.focusGrid()
                                root.model.stepCounter(field.row, field.column, delta)
                            }
                            StepButton {
                                objectName: "decrease" + field.row + "_" + field.column
                                text: "−"; hint: "Subtract one"; onClicked: parent.step(-1)
                                enabled: parent.done > 0
                            }
                            Label {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                text: field.display + " / " + field.counterGoal
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 13
                                font.bold: true
                                fontSizeMode: Text.HorizontalFit
                                minimumPixelSize: 10
                                elide: Text.ElideRight
                                color: parent.done > parent.goal ? host.warning : host.ink
                                Accessible.name: field.display + " of " + field.counterGoal
                            }
                            StepButton {
                                objectName: "increase" + field.row + "_" + field.column
                                text: "+"; hint: "Add one"; onClicked: parent.step(1)
                                accent: enabled
                                enabled: parent.done < parent.goal
                            }
                            StepButton {
                                objectName: "reset" + field.row + "_" + field.column
                                text: "↺"; hint: "Reset count"; onClicked: parent.step(0)
                                enabled: parent.done > 0
                            }
                        }
                    }
                }
            }
            SourceEditor {
                id: inlineEdit
                objectName: "cellEditor"
                visible: root.editing
                x: table.x+(root.targetCell?.x ?? 0)-table.contentX
                y: table.y+(root.targetCell?.y ?? 0)-table.contentY
                width: Math.min(parent.width-x,Math.max(142,implicitWidth))
                height: 34
            }
        }
        Rectangle {
            Layout.fillWidth: true;implicitHeight: 32;color: host.surface
            Label {
                anchors.fill: parent;anchors.leftMargin: 10
                verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                textFormat: Text.PlainText
                text: root.stateInfo.error || (!root.stateInfo.formulas ? "Formulas off   ·   Enable in Edit for trusted data" : root.stateInfo.empty ? "No matching rows" : (root.stateInfo.address || "")+"    "+(root.stateInfo.result || ""))
                color: root.stateInfo.error ? host.warning : host.muted
            }
        }
    }
    }
    Dialog {
        id: mapping
        objectName: "mapping"
        anchors.centerIn: parent
        title: "Map columns to a view"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            let columns={}
            for(let i=0;i<(type.currentIndex?4:roles.count);i++)columns[roles.itemAt(i).role]=roles.itemAt(i).currentIndex-1
            root.model.mapView(titleEdit.text,type.currentIndex ? "checklist" : "cutlist",columns,header.checked,add.checked)
        }
        Column {
            spacing: 4
            Row {
                spacing: 5
                TextField { id: titleEdit; width: 170; placeholderText: "View name" }
                ComboBox { id: type; model: ["Cut list","Checklist"] }
            }
            CheckBox { id: header; checked: true; text: "First row contains column names" }
            GridLayout {
                columns: 2
                Repeater {
                    id: roles
                    model: ["label","quantity","completed","notes","length","width","thickness","material"]
                    ComboBox {
                        required property string modelData
                        required property int index
                        readonly property string role: modelData
                        visible: index<4 || !type.currentIndex
                        model: root.model.workshop.headers || []
                        currentIndex: root.model.workshop.guesses?.[role] || 0
                        displayText: role+"   "+currentText
                        Layout.preferredWidth: 165
                    }
                }
            }
            CheckBox { id: add; text: "Add a missing Completed column" }
            Label { text: "Reuse a view name to update its mapping." }
            Label { visible: !root.model.project; text: "Save As Project keeps this view and the original CSV." }
        }
    }
    Dialog {
        id: losses
        anchors.centerIn: parent
        title: "Export values only?"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: root.exportValues()
        Label { width: 310; wrapMode: Text.Wrap; text: "Lengths become decimal inches. Formulas, names, display settings, views and progress history stay in the project." }
    }
}
