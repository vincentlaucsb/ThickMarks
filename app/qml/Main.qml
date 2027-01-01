import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

ApplicationWindow {
    id: win
    visible: true
    width: 1180
    height: 780
    minimumWidth: 420
    minimumHeight: grid.sketch && grid.scratchpad && grid.sheet && width<=900 ? 590 : 520
    title: (files.dirty ? "• " : "") + files.name + " — " + productName
    Settings {
        property alias theme: win.theme
        property alias subdivisions: win.divisions
        property alias mode: win.rounding
        property alias showTape: win.tapeVisible
        property alias windowWidth: win.width
        property alias windowHeight: win.height
        property alias windowX: win.x
        property alias windowY: win.y
    }
    property string productName: "ThickMarks"
    property string aboutText: "Finally, a mark you can see.\n\nThickMarks is MIT licensed. Uses shared Qt under LGPLv3. See THIRD_PARTY.md and licenses in the installation."
    property string extraSettingsLabel: ""
    signal extraSettingsRequested()
    property string startupPath: ""
    property var updater: null
    property bool updateDismissed: false
    function restartForUpdate() {
        commitEditor()
        if (!files.flushAutomatic()) return
        if (files.dirty || grid.sketch) {
            failure.text = "Save your work and close ThickMarks to finish updating."
            failure.open()
        } else if (!updater.requestRestart()) {
            failure.text = "Close other ThickMarks windows before restarting."
            failure.open()
        } else {
            win.close()
        }
    }
    property string startupNote: ""
    property bool sidebarOpen: false
    readonly property bool overlaySidebar: width<940
    readonly property var grid: files.grid
    readonly property var members: grid.items.filter(item => item.here)
    readonly property var companions: grid.items.filter(item => item.available)
    readonly property bool combined: members.length > 1
    function switchItem(action) {
        commitEditor()
        if (!files.quickPad || files.flushAutomatic()) grid.flushSketch(action)
    }
    property var afterDiscard
    property bool closingNow: false
    function guard(action) {
        commitEditor()
        grid.flushSketch(function() {
            if (!files.flushAutomatic()) return
            if (!files.dirty) { action(); return }
            afterDiscard=action
            confirmLoss.open()
        })
    }
    function commitEditor() {
        if (work.item) work.item.commitPending()
    }
    function save() {
        commitEditor()
        grid.flushSketch(function(){
            if (files.named) files.save("")
            else saveDialog.open()
        })
    }
    onClosing: event => {
        commitEditor()
        if (!closingNow && !grid.sketch && !files.flushAutomatic()) {
            event.accepted=false
            return
        }
        if (!closingNow && (files.dirty || grid.sketch)) {
            event.accepted=false
            guard(function(){ files.discard(); closingNow=true; win.close() })
        }
    }
    Component.onCompleted: {
        pad.settings(divisions,rounding)
        startupNote=files.start(startupPath)
    }
    Connections {
        target: files
        function onLoaded(source) {
            if (edit.text!==source) {
                edit.text=source
                edit.cursorPosition=edit.length
            }
            if (grid.scratchpad) { pad.edit(source); win.refresh() }
        }
        function onFailed(message) { failure.text=message; failure.open() }
    }
    function inspect() {
        win.commitEditor()
        const cad = grid.inspection()
        if (!grid.inspectionTitle) cad.configure()
        if (!grid.inspectionTitle) return
        inspectionLoader.active = true
        inspectionLoader.item.show()
        cad.resume()
        inspectionLoader.item.raise()
    }
    Loader {
        id: inspectionLoader
        active: false
        sourceComponent: Inspection { gridModel: win.grid; bridge: win.grid.inspection() }
    }
    MessageDialog { id: failure; title: "ThickMarks" }
    MessageDialog {
        id: about
        title: "About " + win.productName
        text: win.productName + " " + Qt.application.version
        informativeText: win.aboutText
        buttons: MessageDialog.Ok
    }
    MessageDialog {
        id: confirmLoss
        title: "Unsaved changes"
        text: "Discard unsaved changes to "+files.name+"?"
        buttons: MessageDialog.Discard | MessageDialog.Cancel
        onButtonClicked: (button,role) => { if(button===MessageDialog.Discard) win.afterDiscard() }
    }
    Dialog {
        id: choosePlan
        title: "New workshop project"
        anchors.centerIn: parent
        modal: true
        width: Math.min(460,win.width-24)
        standardButtons: Dialog.Open | Dialog.Cancel
        ColumnLayout {
            width: parent.width
            ComboBox {
                id: design
                Layout.fillWidth: true
                model: ["Workbench pullout — recessed OSB bottom", "Butt-joint box", "Pocket-hole box", "Half-inch recess", "Quarter-quarter-quarter box"]
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: [
                    "Full sides surround both ends. The OSB enters all four inside faces. Example opening 22⅜ in, walls ¾ in.",
                    "Butt corners with ¾ in walls. The bottom slides into two side grooves.",
                    "Butt corners with pocket screws through the ends. Two side grooves. Holes are not modeled.",
                    "Four ½ in recesses in 1 in walls. Set each depth independently.",
                    "True ½ in walls. Quarter-inch dados and tongues at the corners. Separate grooves retain ¼ in plywood."
                ][design.currentIndex] + " Check stock and allowances before cutting. Opens an independent copy."
            }
        }
        onAccepted: {
            const name = ["WorkbenchPullout","ButtBox","PocketBox","DeepRecess","QuarterJoint"][design.currentIndex]
            win.guard(()=>files.fromTemplate("qrc:/plans/"+name+".thickmarks"))
        }
    }
    FileDialog {
        id: openPlan
        title: "New from a local template"
        nameFilters: ["ThickMarks (*.thickmarks)"]
        onAccepted: win.guard(()=>files.fromTemplate(selectedFile))
    }
    FileDialog {
        id: savePlan
        title: "Save a template without workshop progress"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "thickmarks"
        onAccepted: grid.flushSketch(()=>files.saveTemplate(selectedFile))
    }
    FileDialog {
        id: openDialog
        title: "Open a local file"
        nameFilters: ["ThickMarks and tables (*.thickmarks *.thickscratch *.txt *.csv *.tsv)", "All files (*)"]
        onAccepted: win.guard(function(){ files.open(openDialog.selectedFile) })
    }
    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        title: grid.project ? "Save project as" : grid.sheet ? "Save table as" : "Save scratchpad as"
        defaultSuffix: grid.project ? "thickmarks" : grid.sheet ? "csv" : "thickscratch"
        nameFilters: grid.project ? ["ThickMarks (*.thickmarks)"] : grid.sheet ? ["Tables (*.csv *.tsv)"] : ["Scratchpad (*.thickscratch)"]
        onAccepted: grid.flushSketch(()=>files.save(saveDialog.selectedFile))
    }
    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        title: "Export Markdown"
        defaultSuffix: "md"
        nameFilters: ["Markdown (*.md)"]
        onAccepted: pad.exportFile(selectedFile)
    }
    FileDialog {
        id: projectDialog
        fileMode: FileDialog.SaveFile
        title: "Save a project copy"
        nameFilters: ["ThickMarks (*.thickmarks)"]
        defaultSuffix: "thickmarks"
        onAccepted: grid.flushSketch(()=>files.projectCopy(projectDialog.selectedFile))
    }
    FileDialog {
        id: decimalDialog
        title: "Export values only in decimal inches"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "csv"
        nameFilters: ["CSV (*.csv)"]
        onAccepted: files.exportSheet(selectedFile)
    }
    FileDialog {
        id: importDialog
        title: "Open a delimited table"
        onAccepted: win.guard(function(){ files.openTable(importDialog.selectedFile,[",","\t",";","|"][delimiter.currentIndex],quote.currentIndex ? "'" : "\"") })
    }
    Dialog {
        id: dialect
        anchors.centerIn: parent
        title: "Table format"
        standardButtons: Dialog.Open | Dialog.Cancel
        onAccepted: importDialog.open()
        Row {
            spacing: 8
            ComboBox { id: delimiter; model: ["Comma","Tab","Semicolon","Pipe"] }
            ComboBox { id: quote; model: ["Double quote","Single quote"] }
        }
    }
    Dialog {
        id: arrangeDialog
        objectName: "arrangeDialog"
        modal: true
        anchors.centerIn: parent
        width: Math.min(456,win.width-28)
        title: "Combine items in one tab"
        standardButtons: Dialog.Close
        function move(item, separate) {
            const id=item.id
            const shared=item.tabs.length>1
            close()
            win.switchItem(() => {
                if (shared) grid.shareItem(id,!separate)
                else grid.arrange(id,separate)
            })
        }
        ColumnLayout {
            width: parent.width
            spacing: 8
            Label { text: "In this tab"; font.bold: true }
            Repeater {
                model: win.members
                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Label { text: modelData.kind; color: win.muted; Layout.preferredWidth: 88 }
                    Label { text: modelData.name; textFormat: Text.PlainText; Layout.fillWidth: true; elide: Text.ElideRight }
                    Tool { objectName: "separate"+modelData.kind; text: modelData.tabs.length>1 ? "Hide here" : "Separate"; visible: win.combined; onClicked: arrangeDialog.move(modelData,true) }
                }
            }
            Rectangle { color: win.edge; implicitHeight: 1; Layout.fillWidth: true }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: win.companions.length ? "Combine moves an item. Add here keeps its other tabs." :
                      win.members.length===3 ? "Separate an item to make room for another of its kind." :
                      "Use + Tab to create another kind of item first."
            }
            ListView {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight,Math.max(70, win.height-460))
                clip: true
                model: win.companions
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    required property var modelData
                    width: ListView.view.width-12
                    height: 40
                    Label { text: modelData.kind; color: win.muted; Layout.preferredWidth: 88 }
                    Label { text: modelData.name; textFormat: Text.PlainText; Layout.fillWidth: true; elide: Text.ElideRight }
                    Tool { objectName: "combine"+modelData.kind; text: modelData.tabs.length>1 ? "Add here" : "Combine"; onClicked: arrangeDialog.move(modelData,false) }
                }
            }
            Label { text: grid.sketchEnabled || grid.sketch ? "One sketch, sheet and scratchpad per tab." : "One sheet and scratchpad per tab."; color: win.muted; font.pixelSize: 12 }
        }
    }
    Dialog {
        id: renameDialog
        anchors.centerIn: parent
        title: "Rename item"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: { which.currentIndex=0; tabName.text=win.members[0].name; tabName.forceActiveFocus(); tabName.selectAll() }
        onAccepted: grid.renameItem(win.members[which.currentIndex].id,tabName.text)
        Column {
            spacing: 6
            ComboBox {
                id: which
                width: 260
                visible: win.combined
                model: win.members
                textRole: "name"
                onActivated: i => { tabName.text=win.members[i].name; tabName.selectAll(); tabName.forceActiveFocus() }
            }
            TextField { id: tabName; width: 260; onAccepted: renameDialog.accept() }
        }
    }
    readonly property var bindings: pad.shortcuts.bindings
    component Command: Shortcut {
        enabled: !keySettings.visible && !variables.visible
        autoRepeat: false
    }
    Command { sequence: win.bindings.create.sequence; onActivated: win.guard(function(){ files.create() }) }
    Command { sequence: win.bindings.open.sequence; onActivated: openDialog.open() }
    Command { sequence: win.bindings.save.sequence; onActivated: win.save() }
    Command { sequence: win.bindings.saveAs.sequence; onActivated: {win.commitEditor();saveDialog.open()} }
    Command { sequence: win.bindings.markdown.sequence; onActivated: if(grid.scratchpad) exportDialog.open() }
    Command { sequence: win.bindings.copy.sequence; onActivated: if (!pad.busy && pad.detail.value) win.copy(pad.detail.value) }
    Command { sequence: win.bindings.insert.sequence; onActivated: if(grid.scratchpad) variables.show() }
    VariablePicker { id: variables; host: win; editor: edit }
    ShortcutSettings { id: keySettings; host: win; onClosed: if(grid.scratchpad) edit.forceActiveFocus() }
    property int theme: 0
    readonly property bool dark: theme === 0 ? Qt.styleHints.colorScheme === Qt.Dark : theme === 2
    readonly property bool narrow: width < (grid.project && files.named && grid.scratchpad ? 1020 : 900)
    readonly property color ink: dark ? "#f6f6f2" : "#202124"
    readonly property color muted: dark ? "#b0b4bb" : "#62676d"
    readonly property color paper: dark ? "#202124" : "#ffffff"
    readonly property color surface: dark ? "#292b2e" : "#f7f7f4"
    readonly property color edge: dark ? "#44464b" : "#dcddd9"
    readonly property color hot: dark ? "#423c23" : "#fff7ce"
    readonly property color warning: dark ? "#ff9189" : "#bc2525"
    property int line: 0
    property bool tapeVisible: true
    property int divisions: 16
    property int rounding: 0
    onRoundingChanged: pad.settings(divisions,rounding)
    onDivisionsChanged: pad.settings(divisions,rounding)
    palette.placeholderText: muted
    palette.text: ink
    palette.windowText: ink
    palette.window: surface
    palette.button: paper
    palette.base: paper
    palette.mid: edge
    palette.light: dark ? "#3a3c40" : "#eeefec"
    palette.buttonText: ink
    color: edge
    function refresh() {
        line = Math.max(0,pad.rowAt(edit.cursorPosition))
        pad.select(line)
    }
    function locate(i) {
        edit.forceActiveFocus()
        edit.cursorPosition = pad.rows[i].pos
        refresh()
    }
    function copy(s) {
        pad.copy(s)
        feedback.text = "Copied"
        clearFeedback.restart()
    }
    Timer { id: clearFeedback; interval: 1600; onTriggered: feedback.text = "" }
    Timer { id: settle; interval: 430 }
    onDarkChanged: if (edit && edit.textDocument) pad.attach(edit.textDocument,dark)
    header: Rectangle {
        height: 56 + (updateBar.visible ? 40 : 0)
        color: win.surface
        RowLayout {
            id: updateBar
            visible: win.updater !== null && !win.updateDismissed &&
                     (win.updater.ready || win.updater.message.length > 0)
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            height: 40
            Label {
                Layout.fillWidth: true
                elide: Text.ElideRight
                color: win.ink
                text: !win.updater ? "" : win.updater.ready ? "Update ready. Installs on exit." : win.updater.message
            }
            Tool {
                visible: !!win.updater && win.updater.ready
                text: "Restart now"
                accent: true
                onClicked: win.restartForUpdate()
            }
            Tool { text: "Dismiss"; onClicked: win.updateDismissed = true }
        }
        RowLayout {
            anchors.fill: parent
            anchors.bottomMargin: updateBar.visible ? 40 : 0
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 7
            Image { visible: win.width>=490; source: "qrc:/icons/mark.svg"; sourceSize: Qt.size(34,34) }
            Label { text: win.productName; font.pixelSize: 18; font.bold: true; visible: win.width >= 650 }
            Item { Layout.preferredWidth: win.narrow ? 0 : 4 }
            Tool {
                objectName: "showItems"
                text: "Files"
                accent: win.sidebarOpen
                hint: "Project items and recent files"
                onClicked: win.sidebarOpen=!win.sidebarOpen
            }
            Tool { text: "New"; glyph: "new"; compact: win.narrow; onClicked: win.guard(function(){ files.create() }) }
            Tool { text: "Open"; glyph: "open"; compact: win.narrow; onClicked: openDialog.open() }
            Tool { text: "▾"; hint: "Recent documents and Save As"; onClicked: recentMenu.popup()
                Menu {
                    id: recentMenu
                    MenuItem { text: grid.inspectionTitle || "Bind pullout model…"; enabled: grid.project; onTriggered: win.inspect() }
                    MenuItem { text: "New workshop project…"; onTriggered: choosePlan.open() }
                    MenuItem { text: "New from template…"; onTriggered: openPlan.open() }
                    MenuItem { text: "Save as template…"; enabled: grid.project; onTriggered: {win.commitEditor();savePlan.open()} }
                    MenuItem { text: "Save As…"; onTriggered: saveDialog.open() }
                    MenuItem { text: "Quick scratchpad"; enabled: !files.quickPad; onTriggered: win.guard(()=>files.openQuickPad()) }
                    MenuItem { text: "Save As Project…"; onTriggered: projectDialog.open() }
                    MenuItem { text: "Open with delimiter…"; onTriggered: dialect.open() }
                    MenuSeparator {}
                    MenuItem { text: "Recent documents"; enabled: false }
                    Instantiator {
                        model: files.recent
                        MenuItem {
                            required property string modelData
                            text: modelData
                            onTriggered: { const path=modelData; win.guard(function(){files.openRecent(path)}) }
                        }
                        onObjectAdded: (index,object) => recentMenu.insertItem(index+10,object)
                        onObjectRemoved: (index,object) => recentMenu.removeItem(object)
                    }
                }
            }
            Tool { text: "Save"; glyph: "save"; compact: win.narrow; onClicked: win.save() }
            Tool {
                visible: grid.scratchpad && win.width>=485
                objectName: "insertVariable"
                text: win.narrow ? "x" : "Variables"
                font.italic: win.narrow
                hint: "Insert variable" + (win.bindings.insert.label ? "  " + win.bindings.insert.label : "")
                onClicked: variables.show()
            }
            Item { Layout.fillWidth: true }
            Tool {
                objectName: "inspectModel"
                visible: grid.inspectionTitle.length>0 && win.width>=1050
                text: grid.inspectionTitle
                onClicked: win.inspect()
            }
            CheckBox {
                objectName: "autoSave"
                visible: grid.project && files.named && !win.narrow
                text: "Autosave"
                checked: files.autoSave
                onClicked: files.autoSave=checked
                ToolTip.visible: hovered
                ToolTip.text: "Save this project automatically while it is open"
            }
            Tool { text: "+ Tab"; objectName: "newTab"; onClicked: tabMenu.popup()
                Menu {
                    id: tabMenu
                    Menu {
                        title: "Switch tab"
                        Instantiator {
                            model: grid.tabs
                            MenuItem {
                                required property string modelData
                                required property int index
                                text: modelData
                                onTriggered: { const to=index; win.switchItem(()=>grid.activate(to)) }
                            }
                            onObjectAdded: (index,object) => parentMenu.insertItem(index,object)
                            onObjectRemoved: (index,object) => parentMenu.removeItem(object)
                        }
                        id: parentMenu
                    }
                    MenuItem { text: "New spreadsheet"; onTriggered: win.switchItem(()=>grid.add(true)) }
                    MenuItem { text: "New scratchpad"; onTriggered: win.switchItem(()=>grid.add(false)) }
                    MenuItem { text: "New sketch"; visible: grid.sketchEnabled; objectName: "newSketch"; onTriggered: win.switchItem(()=>grid.addSketch()) }
                    MenuSeparator {}
                    MenuItem { text: "Combine or separate items\u2026"; enabled: grid.items.length>1; onTriggered: arrangeDialog.open() }
                    MenuItem { text: "Rename item…"; onTriggered: renameDialog.open() }
                    MenuItem { text: "Move left"; enabled: grid.current>0; onTriggered: grid.reorder(grid.current-1) }
                    MenuItem { text: "Move right"; enabled: grid.current+1<grid.tabs.length; onTriggered: grid.reorder(grid.current+1) }
                    MenuItem { text: "Save As Project…"; onTriggered: projectDialog.open() }
                }
            }
            Tool { visible: grid.scratchpad && win.width>=485; text: "Export Markdown"; glyph: "export"; compact: win.narrow; onClicked: exportDialog.open() }
            Tool { text: "Settings"; glyph: "settings"; compact: true; onClicked: prefs.open() }
        }
    }
    Menu {
        id: prefs
        width: Math.min(win.width - 24, win.updater ? 326 : 230)
        x: win.width-width-12
        y: 0
        MenuItem { text: "Theme"; enabled: false }
        Repeater {
            model: ["System", "Light", "Dark"]
            MenuItem { required property int index; required property string modelData
                text: modelData; checkable: true; checked: win.theme === index; onTriggered: win.theme=index }
        }
        MenuSeparator {}
        MenuItem {
            text: "Autosave this project"
            enabled: grid.project && files.named
            checkable: true
            checked: files.autoSave
            onTriggered: files.autoSave=checked
        }
        MenuItem { text: "Show tape measure"; checkable: true; checked: win.tapeVisible; onTriggered: win.tapeVisible=checked }
        MenuItem { text: "Keyboard shortcuts…"; onTriggered: keySettings.open() }
        MenuSeparator {}
        MenuItem {
            visible: !!win.updater
            enabled: !!win.updater && !win.updater.busy
            objectName: "checkUpdates"
            text: !win.updater ? "" : win.updater.ready ? "Update ready…" :
                  win.updater.busy ? "Checking for updates…" : "Check for updates…"
            Label {
                anchors.right: parent.right
                anchors.rightMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                text: "v" + Qt.application.version
                color: parent.highlighted ? parent.palette.highlightedText : win.muted
                font.pixelSize: 13
            }
            onTriggered: {
                win.updateDismissed = false
                if (!win.updater.ready) win.updater.check()
            }
        }
        MenuItem {
            visible: win.extraSettingsLabel.length > 0
            height: visible ? implicitHeight : 0
            text: win.extraSettingsLabel
            onTriggered: { win.commitEditor(); win.extraSettingsRequested() }
        }
        MenuItem { text: "About " + win.productName + (win.updater ? "" : "  ·  " + Qt.application.version); onTriggered: about.open() }
    }
    Connections {
        target: win.grid
        function onSheetValuesChanged() {
            if (win.grid.scratchpad && win.grid.sheet) pad.edit(edit.text)
        }
        function onTabActivated() {
            workspace.expanded=false
            if (win.grid.scratchpad) edit.forceActiveFocus()
            else Qt.callLater(function(){ if (work.item) work.item.focusGrid() })
        }
    }
    component Divider: Rectangle {
        implicitWidth: 6
        implicitHeight: 6
        color: SplitHandle.pressed ? "#ffd400" : SplitHandle.hovered ? win.muted : win.edge
    }
    Rectangle {
        id: notice
        width: parent.width
        height: visible ? note.implicitHeight+18 : 0
        visible: note.text.length>0
        color: win.hot
        Label {
            id: note
            x: 12
            width: parent.width-65
            anchors.verticalCenter: parent.verticalCenter
            text: win.startupNote || win.grid.checks
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        Tool { visible: !!win.startupNote; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: "OK"; onClicked: win.startupNote="" }
    }
    MouseArea {
        z: 2
        anchors.fill: parent
        visible: win.sidebarOpen && win.overlaySidebar
        onClicked: win.sidebarOpen=false
    }
    Loader {
        id: side
        z: 3
        width: 268
        anchors.top: notice.bottom
        anchors.bottom: parent.bottom
        active: win.sidebarOpen
        sourceComponent: FilePane { host: win; model: win.grid; documents: files; onBrowse: openDialog.open() }
    }
    SplitView {
        id: workspace
        anchors.fill: parent
        anchors.topMargin: notice.height
        anchors.leftMargin: win.sidebarOpen && !win.overlaySidebar ? side.width+1 : 0
        orientation: width>900 ? Qt.Horizontal : Qt.Vertical
        handle: Divider {}
        property bool expanded: false
        Rectangle {
            visible: grid.sketch
            color: win.surface
            clip: true
            SplitView.fillWidth: true
            SplitView.fillHeight: true
            SplitView.minimumWidth: 360
            SplitView.minimumHeight: 175
            RowLayout {
                id: sketchTools
                height: 38
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 8
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: win.members.find(item=>item.kind==="Sketch")?.name || ""
                    font.bold: true
                }
                Tool {
                    visible: win.combined
                    text: workspace.expanded ? "Show all" : "Expand sketch"
                    onClicked: { win.commitEditor(); workspace.expanded=!workspace.expanded }
                }
            }
            Loader {
                id: drawing
                objectName: "sketchLoader"
                anchors.top: sketchTools.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                active: grid.sketch && grid.sketchEnabled
                source: active ? (Qt.resolvedUrl(".").toString().startsWith("file:") ? "../../sketch/Sketch.qml" : "Sketch.qml") : ""
                onLoaded: item.bridge=grid.sketchBridge
            }
            Connections {
                target: drawing.item?.bridge ?? null
                function onShowGrid() {
                    workspace.expanded=false
                    grid.setView(-1)
                    Qt.callLater(function(){ if(work.item) work.item.reveal() })
                }
            }
            Label {
                visible: grid.sketch && !grid.sketchEnabled
                anchors.centerIn: parent
                text: "Open in a Sketch build to edit this drawing."
            }
        }
        SplitView {
            id: details
            visible: (grid.sheet || grid.scratchpad) && (!grid.sketch || !workspace.expanded)
            orientation: grid.sketch || width<900 ? Qt.Vertical : Qt.Horizontal
            handle: Divider {}
            SplitView.preferredWidth: Math.max(390,workspace.width*0.41)
            SplitView.preferredHeight: workspace.height*0.45
            SplitView.minimumWidth: 360
            SplitView.minimumHeight: grid.scratchpad && grid.sheet ? 300 : 175
            SplitView.fillWidth: !grid.sketch
            SplitView.fillHeight: !grid.sketch
            Loader {
                id: work
                visible: grid.sheet
                clip: true
                SplitView.fillWidth: true
                SplitView.fillHeight: true
                SplitView.minimumWidth: 360
                SplitView.minimumHeight: 185
                active: grid.sheet
                sourceComponent: Spreadsheet { host: win; model: win.grid; onExportValues: decimalDialog.open(); onSaveProject: projectDialog.open() }
            }
            GridLayout {
                visible: grid.scratchpad
                clip: true
                SplitView.preferredWidth: details.width*0.46
                SplitView.preferredHeight: details.height*0.42
                SplitView.minimumWidth: 320
                SplitView.minimumHeight: 115
                SplitView.fillWidth: !grid.sheet
                SplitView.fillHeight: !grid.sheet
                readonly property bool stacked: width<790
                columns: stacked ? 1 : 2
                rowSpacing: 1
                columnSpacing: 1
                Rectangle {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    Layout.minimumHeight: 125
                    color: win.paper
                    id: sheet
                    // Keep room for the expression on narrow screens and a readable result.
                    property int gutter: Math.min(190,width*0.3,Math.max(112,width-400))
                    Rectangle {
                        id: heading
                        width: parent.width
                        height: 40
                        color: win.surface
                        Row {
                            anchors.verticalCenter: parent.verticalCenter
                            x: 126
                            spacing: 5
                            visible: files.quickPad
                            Tool {
                                text: "Clear"
                                objectName: "clearPad"
                                enabled: edit.length>0
                                hint: "Clear the quick scratchpad"
                                onClicked: { edit.remove(0,edit.length); edit.forceActiveFocus() }
                            }
                            Tool {
                                text: "Undo"
                                objectName: "undoClear"
                                visible: edit.canUndo && !edit.length
                                onClicked: { edit.undo(); edit.forceActiveFocus() }
                            }
                        }
                        Label { x: 16; anchors.verticalCenter: parent.verticalCenter; text: "SCRATCHPAD"; font.letterSpacing: 1.4; font.pixelSize: 11; font.bold: true; color: win.muted }
                        Label { anchors.right: parent.right; anchors.rightMargin: 17; anchors.verticalCenter: parent.verticalCenter; text: "RESULT"; font.letterSpacing: 1.4; font.pixelSize: 11; font.bold: true; color: win.muted }
                    }
                    Item {
                        id: body
                        anchors.top: heading.bottom
                        anchors.bottom: parent.bottom
                        width: parent.width
                        clip: true
                        Rectangle { x: parent.width-sheet.gutter; width: 1; height: parent.height; color: win.edge }
                        Rectangle {
                            y: edit.cursorRectangle.y-scroll.contentY
                            height: edit.cursorRectangle.height
                            width: parent.width
                            color: win.hot
                            Rectangle { width: 4; height: parent.height; color: "#ffd400" }
                        }
                        Flickable {
                            id: scroll
                            clip: true
                            x: 48
                            width: parent.width-sheet.gutter-x
                            height: parent.height
                            contentWidth: Math.max(width,edit.contentWidth+28)
                            contentHeight: Math.max(height,edit.contentHeight+44)
                            boundsBehavior: Flickable.StopAtBounds
                            ScrollBar.vertical: ScrollBar {}
                            ScrollBar.horizontal: ScrollBar {}
                            onHeightChanged: if (edit) Qt.callLater(reveal)
                            onWidthChanged: if (edit) Qt.callLater(reveal)
                            function reveal() {
                                const r=edit.cursorRectangle
                                if (r.y < contentY) contentY=r.y
                                if (r.y+r.height > contentY+height-12) contentY=r.y+r.height-height+12
                                const right=r.x+r.width+edit.leftPadding
                                if (right <= width) contentX=0
                                else if (r.x < contentX) contentX=r.x-edit.leftPadding
                                else if (right > contentX+width) contentX=right-width
                            }
                            TextEdit {
                                id: edit
                                objectName: "editor"
                                focus: true
                                activeFocusOnTab: true
                                width: scroll.contentWidth
                                height: scroll.contentHeight
                                topPadding: 14
                                leftPadding: 4
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.NoWrap
                                selectByMouse: true
                                persistentSelection: true
                                color: win.ink
                                selectedTextColor: "#ffffff"
                                selectionColor: "#316397"
                                font.family: pad.mono
                                font.pixelSize: 17
                                Accessible.name: "Mathematical scratchpad"
                                onCursorRectangleChanged: scroll.reveal()
                                onCursorPositionChanged: win.refresh()
                                onTextChanged: { settle.restart(); files.modify(text); pad.edit(text); win.refresh() }
                                Component.onCompleted: { pad.attach(textDocument,win.dark); pad.edit(text); forceActiveFocus() }
                                Label { x: 6; y: 15; visible: !edit.text; text: "Type a calculation…"; color: win.muted; font.pixelSize: 16 }
                            }
                        }
                        property var results: pad.rows
                        property int first: results.length ? Math.max(0, pad.rowAt(edit.positionAt(5,scroll.contentY))-1) : 0
                        Repeater {
                            model: Math.max(0,Math.min(body.results.length-body.first,Math.ceil(body.height/14)+3))
                            Item {
                                required property int index
                                property int row: body.first+index
                                property var entry: body.results[row] || ({})
                                property rect box: edit.positionToRectangle(Math.min(edit.length,entry.pos || 0))
                                y: box.y-scroll.contentY
                                width: body.width
                                height: box.height
                                Label { width: 36; horizontalAlignment: Text.AlignRight; anchors.verticalCenter: parent.verticalCenter; text: row+1; color: win.muted; font.family: pad.mono; font.pixelSize: 13 }
                                Label {
                                    id: answer
                                    objectName: "row"+row
                                    width: sheet.gutter-12
                                    anchors.right: parent.right
                                    anchors.rightMargin: 10
                                    height: parent.height
                                    verticalAlignment: Text.AlignVCenter
                                    horizontalAlignment: Text.AlignRight
                                    textFormat: Text.PlainText
                                    text: pad.busy || (entry.error && settle.running && win.line===row) ? "" : entry.result || ""
                                    color: entry.error ? win.warning : win.ink
                                    font.family: pad.mono
                                    font.pixelSize: entry.error ? 12 : 16
                                    font.bold: win.line===row
                                    elide: Text.ElideRight
                                    ToolTip.visible: hit.containsMouse && truncated
                                    ToolTip.text: text
                                    MouseArea {
                                        id: hit
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        enabled: answer.text.length>0
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: win.locate(row)
                                        onDoubleClicked: win.copy(answer.text)
                                        onWheel: wheel => scroll.contentY=Math.max(0, Math.min(scroll.contentHeight-scroll.height,scroll.contentY-wheel.angleDelta.y/2))
                                    }
                                }
                            }
                        }
                    }
                }
                Inspector {
                    visible: !win.combined
                    Layout.fillHeight: !parent.stacked
                    Layout.fillWidth: parent.stacked
                    Layout.preferredWidth: parent.stacked ? 1 : Math.min(464,parent.width*0.4)
                    Layout.preferredHeight: parent.stacked ? Math.min(430,parent.height*0.48) : 1
                    host: win
                    delayed: settle.running
                }
            }
        }
    }
    footer: Rectangle {
        height: grid.project ? 42 : 28
        color: win.surface
        Tool {
            id: combine
            objectName: "combine"
            anchors.right: parent.right
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            visible: grid.project && grid.items.length>1
            text: "Combine\u2026"
            hint: "Combine or separate items in this tab"
            onClicked: arrangeDialog.open()
        }
        ListView {
            visible: grid.project
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar { height: 4 }
            anchors.fill: parent
            anchors.margins: 4
            anchors.rightMargin: combine.visible ? combine.width+12 : 4
            clip: true
            orientation: ListView.Horizontal
            spacing: 4
            model: grid.tabs
            currentIndex: grid.current
            delegate: Tool {
                required property string modelData
                required property int index
                objectName: "tab"+index
                accent: index===grid.current
                text: modelData
                onClicked: { const to=index; win.switchItem(()=>grid.activate(to)) }
                onDoubleClicked: renameDialog.open()
            }
        }
        Label { visible: !grid.project && grid.scratchpad; x: 14; anchors.verticalCenter: parent.verticalCenter; text: "Line "+(win.line+1)+"   /   "+edit.lineCount; color: win.muted; font.pixelSize: 12 }
        Label { id: feedback; anchors.centerIn: parent; color: win.ink; font.pixelSize: 12 }
        Label { visible: !grid.project; anchors.right: parent.right; anchors.rightMargin: 15; anchors.verticalCenter: parent.verticalCenter; text: files.quickPad ? (files.dirty ? "Saving locally..." : "Saved locally") : "UTF-8   ·   Local"; color: win.muted; font.pixelSize: 12 }
    }
}
