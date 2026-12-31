import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: pane
    objectName: "inspectionWindow"
    required property var gridModel
    required property var bridge
    readonly property var session: bridge.state
    readonly property var fields: session.fields || ({})
    property string alias: session.focus || ""
    readonly property var field: fields[alias] || ({})
    property string selected: ""
    title: gridModel.inspectionTitle + "   ·   ThickMarks"
    width: 1160
    height: 700
    minimumWidth: 1100
    minimumHeight: 560
    color: "#f5f4f0"
    palette.windowText: "#172e35"
    onClosing: bridge.automatic(false)
    property string sourceText: field.source || ""
    onSourceTextChanged: formula.text = sourceText
    onAliasChanged: formula.text = sourceText
    Connections {
        target: pane.bridge
        function onDetached() {
            pane.hide()
            pane.alias = Qt.binding(()=>pane.session.focus || "")
            pane.selected = ""
            section.reset()
        }
        function onRendered() { section.requestPaint() }
    }
    Dialog {
        id: syncHistory
        objectName: "syncHistory"
        anchors.centerIn: parent
        width: 640
        height: Math.min(pane.height - 60, 510)
        title: "FreeCAD sync history"
        modal: true
        standardButtons: Dialog.Close
        contentItem: ListView {
            clip: true
            spacing: 12
            ScrollBar.vertical: ScrollBar {}
            model: (pane.session.history || []).slice().reverse()
            delegate: Column {
                required property var modelData
                id: record
                width: ListView.view.width - 22
                spacing: 5
                Label {
                    font.bold: true
                    textFormat: Text.PlainText
                    text: "r" + record.modelData.revision + "    " +
                          ({create:"Created model", refresh:"Refreshed", push:"Pushed to FreeCAD",
                            force:"Kept sheet values", import:"Imported input"})[record.modelData.operation] +
                          "    ·    " + new Date(record.modelData.timestamp).toLocaleString()
                }
                Repeater {
                    model: Object.keys(record.modelData.changes || ({}))
                    Label {
                        required property string modelData
                        readonly property var delta: record.modelData.changes[modelData]
                        textFormat: Text.PlainText
                        text: modelData + "    " + delta.from + " → " + delta.to + " mm"
                    }
                }
            }
        }
    }
    Dialog {
        id: forget
        anchors.centerIn: parent
        width: 530
        title: "Remove this link and its sync history?"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label { text: "Your FreeCAD model, project and cell mappings will stay intact." }
        onAccepted: pane.bridge.unlink()
    }
    FileDialog {
        id: createModel
        title: "Generate a new model"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "FCStd"
        nameFilters: ["FreeCAD (*.FCStd)"]
        onAccepted: pane.bridge.link(selectedFile,true)
    }
    FileDialog {
        id: linkModel
        title: "Link a trusted local FreeCAD document"
        nameFilters: ["FreeCAD (*.FCStd *.fcstd)"]
        onAccepted: pane.bridge.link(selectedFile,false)
    }
    Dialog {
        id: replace
        anchors.centerIn: parent
        width: 600
        title: "Replace changed CAD values with sheet values?"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextArea { readOnly: true; text: pane.session.diff || ""; wrapMode: Text.Wrap }
        onAccepted: pane.bridge.run("force")
    }
    Dialog {
        id: importValue
        anchors.centerIn: parent
        width: 600
        title: "Replace the selected sheet input with the CAD value?"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextArea { readOnly: true; text: pane.alias + "  ·  " + pane.field.ref + "\n" + pane.session.diff; wrapMode: Text.Wrap }
        onAccepted: pane.bridge.pull(pane.alias)
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 10
        RowLayout {
            Label { text: pane.gridModel.inspectionTitle; font.pixelSize: 22; font.bold: true; textFormat: Text.PlainText }
            Item { Layout.fillWidth: true }
            Button { text: "Create model…"; onClicked: createModel.open() }
            Button { text: "Link…"; onClicked: linkModel.open() }
            Button { text: "Refresh"; enabled: !!pane.session.path && !pane.session.busy; onClicked: pane.bridge.run("refresh") }
            Button { text: "Push"; enabled: !!pane.session.path && !pane.session.busy; onClicked: pane.bridge.run("push") }
            CheckBox {
                text: "Live push"
                enabled: !!pane.session.canLive
                checked: !!pane.session.live
                onClicked: pane.bridge.automatic(checked)
            }
            Button { text: "Cancel"; enabled: !!pane.session.busy; onClicked: pane.bridge.cancel() }
        }
        Label {
            Layout.fillWidth: true
            text: (pane.session.syncWarning ? pane.session.syncWarning + "\n" : "") + (pane.session.status || "Create a model or link a trusted FCStd. FreeCAD runs locally.") + (pane.session.path ? "    ·    " + pane.session.path : "")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        RowLayout {
            ComboBox {
                Layout.preferredWidth: 170
                model: Object.keys(pane.fields)
                currentIndex: model.indexOf(pane.alias)
                onActivated: pane.alias = currentText
            }
            Button { text: pane.field.ref || "Unbound"; ToolTip.visible: hovered; ToolTip.text: "Go to cell"; enabled: !!pane.field.ref; onClicked: pane.bridge.locate(pane.alias,false) }
            TextField {
                id: formula
                objectName: "modelFormula"
                Layout.fillWidth: true
                Layout.preferredWidth: 280
                Layout.minimumWidth: 120
                enabled: !!pane.field.ref
                text: pane.field.source || ""
                selectByMouse: true
                onAccepted: apply.clicked()
                Keys.onEscapePressed: text = pane.field.source || ""
            }
            Button { id: apply; objectName: "applyFormula"; text: "Apply"; enabled: !!pane.field.ref; onClicked: { pane.bridge.edit(pane.alias,formula.text); formula.text=pane.field.source || "" } }
            Label { text: pane.field.result || ""; font.bold: true; font.pixelSize: 17 }
            Button { text: "Undo"; onClicked: {pane.gridModel.history(false); formula.text=pane.field.source || ""} }
            Button { text: "Redo"; onClicked: {pane.gridModel.history(true); formula.text=pane.field.source || ""} }
        }
        RowLayout {
            Button { text: "Bind selected cell"; enabled: pane.gridModel.sheet; onClicked: pane.bridge.bind(pane.alias,false) }
            Button { text: "Import input…"; enabled: !!pane.field.pull; onClicked: importValue.open() }
            Button {
                objectName: "showSyncHistory"
                text: "History" + (pane.session.syncRevision ? " · " + pane.session.syncRevision : "")
                enabled: !!pane.session.syncRevision
                onClicked: syncHistory.open()
            }
            Button { text: "Unlink…"; enabled: !!pane.session.path; onClicked: forget.open() }
            Button { text: "Keep sheet…"; visible: !!pane.session.conflict; onClicked: replace.open() }
            Label { text: pane.gridModel.checks; textFormat: Text.PlainText; wrapMode: Text.Wrap; Layout.fillWidth: true }
        }
        ScrollView {
            visible: !!pane.session.diff
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(80,delta.implicitHeight)
            TextArea { id: delta; readOnly: true; text: pane.session.diff || "" }
        }
        RowLayout {
            Repeater {
                model: ["width","depth","orbit"]
                Button {
                    required property string modelData
                    text: modelData==="width" ? "Across width" : modelData==="depth" ? "Front to back" : "Orbit"
                    highlighted: section.axis===modelData
                    onClicked: { section.axis=modelData; section.reset() }
                }
            }
            Button { text: "Near edge"; enabled: section.axis!=="orbit"; onClicked: section.closeUp(-1) }
            Button { text: "Far edge"; enabled: section.axis!=="orbit"; onClicked: section.closeUp(1) }
            Button { text: "Reset"; onClicked: section.reset() }
            CheckBox { text: "Transparent"; checked: section.transparent; onClicked: section.transparent=checked }
            CheckBox { text: "Explode"; checked: section.explode; onClicked: { section.measuring=false; section.explode=checked } }
            CheckBox { text: "Measure"; enabled: section.axis!=="orbit"; checked: section.measuring; onClicked: { section.explode=false; section.measuring=checked } }
        }
        Section {
            id: section
            objectName: "modelSection"
            Layout.fillHeight: true
            Layout.fillWidth: true
            bridge: pane.bridge
            scene: pane.bridge.geometry
            settings: pane.session
            selected: pane.selected
            onPicked: name => pane.selected=name
        }
        RowLayout {
            ComboBox {
                model: Object.keys(pane.session.parts || ({}))
                currentIndex: model.indexOf(pane.selected)
                displayText: pane.selected || "Select part"
                onActivated: pane.selected=currentText
            }
            Button {
                enabled: !!pane.selected
                text: pane.session.parts?.[pane.selected]?.ref || "Cut row"
                onClicked: pane.bridge.locate(pane.selected,true)
            }
            Button { text: "Bind selected row"; enabled: pane.gridModel.sheet && !!pane.selected; onClicked: pane.bridge.bind(pane.selected,true) }
            Button { text: "Hide"; enabled: !!pane.selected; onClicked: section.hidden=section.hidden.concat([pane.selected]) }
            Button { text: "Isolate"; enabled: !!pane.selected; onClicked: section.hidden=Object.keys(section.scene).filter(n=>n!==pane.selected) }
            Button { text: "Show all"; onClicked: section.hidden=[] }
            Item { Layout.fillWidth: true }
            Label { text: pane.session.shown>=0 ? (pane.session.current ? "Preview r" : "Stale preview r")+pane.session.shown+"   ·   orange outline = changed" : "No preview" }
        }
        Label {
            Layout.fillWidth: true
            text: section.measuring ? section.measurement || "Select two section edges to estimate their separation." :
                  "Scroll to zoom   ·   Drag to pan   ·   Orbit with left drag, pan with right drag   ·   Use the main grid to select a binding."
        }
    }
}
