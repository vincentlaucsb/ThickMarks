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
    minimumHeight: 520
    title: (files.dirty ? "• " : "") + files.name + " — ThickMarks"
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
    property var afterDiscard
    property bool closingNow: false
    function guard(action) {
        if (!files.dirty) { action(); return }
        afterDiscard=action
        confirmLoss.open()
    }
    function save() {
        if (files.named) files.save("")
        else saveDialog.open()
    }
    onClosing: event => {
        if (files.dirty && !closingNow) {
            event.accepted=false
            guard(function(){ files.discard(); closingNow=true; win.close() })
        }
    }
    Component.onCompleted: {
        pad.settings(divisions,rounding)
        files.restore()
    }
    Connections {
        target: files
        function onLoaded(source) {
            edit.text=source
            edit.cursorPosition=edit.length
            edit.forceActiveFocus()
            win.refresh()
        }
        function onFailed(message) { failure.text=message; failure.open() }
    }
    MessageDialog { id: failure; title: "ThickMarks" }
    MessageDialog {
        id: about
        title: "About ThickMarks"
        text: "ThickMarks " + Qt.application.version
        informativeText: "Finally, a mark you can see.\n\nThickMarks is MIT licensed. Uses shared Qt under LGPLv3. See THIRD_PARTY.md and licenses in the installation."
        buttons: MessageDialog.Ok
    }
    MessageDialog {
        id: confirmLoss
        title: "Unsaved changes"
        text: "Discard unsaved changes to "+files.name+"?"
        buttons: MessageDialog.Discard | MessageDialog.Cancel
        onButtonClicked: (button,role) => { if(button===MessageDialog.Discard) win.afterDiscard() }
    }
    FileDialog {
        id: openDialog
        title: "Open scratchpad"
        nameFilters: ["Scratchpads (*.thickmarks *.txt)", "All files (*)"]
        onAccepted: win.guard(function(){ files.open(openDialog.selectedFile) })
    }
    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        title: "Save scratchpad as"
        defaultSuffix: "thickmarks"
        nameFilters: ["ThickMarks (*.thickmarks)"]
        onAccepted: files.save(selectedFile)
    }
    FileDialog {
        id: exportDialog
        fileMode: FileDialog.SaveFile
        title: "Export Markdown"
        defaultSuffix: "md"
        nameFilters: ["Markdown (*.md)"]
        onAccepted: pad.exportFile(selectedFile)
    }
    readonly property var bindings: pad.shortcuts.bindings
    component Command: Shortcut {
        enabled: !keySettings.visible && !variables.visible
        autoRepeat: false
    }
    Command { sequence: win.bindings.create.sequence; onActivated: win.guard(function(){ files.create() }) }
    Command { sequence: win.bindings.open.sequence; onActivated: openDialog.open() }
    Command { sequence: win.bindings.save.sequence; onActivated: win.save() }
    Command { sequence: win.bindings.saveAs.sequence; onActivated: saveDialog.open() }
    Command { sequence: win.bindings.markdown.sequence; onActivated: exportDialog.open() }
    Command { sequence: win.bindings.copy.sequence; onActivated: if (!pad.busy && pad.detail.value) win.copy(pad.detail.value) }
    Command { sequence: win.bindings.insert.sequence; onActivated: variables.show() }
    VariablePicker { id: variables; host: win; editor: edit }
    ShortcutSettings { id: keySettings; host: win; onClosed: edit.forceActiveFocus() }
    property int theme: 0
    readonly property bool dark: theme === 0 ? Qt.styleHints.colorScheme === Qt.Dark : theme === 2
    readonly property bool narrow: width < 900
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
        height: 56
        color: win.surface
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 7
            Image { source: "qrc:/icons/mark.svg"; sourceSize: Qt.size(34,34) }
            Label { text: "ThickMarks"; font.pixelSize: 18; font.bold: true; visible: win.width >= 550 }
            Item { Layout.preferredWidth: win.narrow ? 1 : 20 }
            Tool { text: "New"; glyph: "new"; compact: win.narrow; onClicked: win.guard(function(){ files.create() }) }
            Tool { text: "Open"; glyph: "open"; compact: win.narrow; onClicked: openDialog.open() }
            Tool { text: "▾"; hint: "Recent documents and Save As"; onClicked: recentMenu.popup()
                Menu {
                    id: recentMenu
                    MenuItem { text: "Save As…"; onTriggered: saveDialog.open() }
                    MenuSeparator {}
                    MenuItem { text: "Recent documents"; enabled: false }
                    Instantiator {
                        model: files.recent
                        MenuItem {
                            required property string modelData
                            text: modelData
                            onTriggered: { const path=modelData; win.guard(function(){files.openRecent(path)}) }
                        }
                        onObjectAdded: (index,object) => recentMenu.insertItem(index+3,object)
                        onObjectRemoved: (index,object) => recentMenu.removeItem(object)
                    }
                }
            }
            Tool { text: "Save"; glyph: "save"; compact: win.narrow; onClicked: win.save() }
            Tool {
                objectName: "insertVariable"
                text: win.narrow ? "x" : "Variables"
                font.italic: win.narrow
                hint: "Insert variable" + (win.bindings.insert.label ? "  " + win.bindings.insert.label : "")
                onClicked: variables.show()
            }
            Item { Layout.fillWidth: true }
            Tool { text: "Export Markdown"; glyph: "export"; compact: win.narrow; onClicked: exportDialog.open() }
            Tool { text: "Settings"; glyph: "settings"; compact: true; onClicked: prefs.open() }
        }
    }
    Menu {
        id: prefs
        x: win.width-width-12
        y: 0
        MenuItem { text: "Theme"; enabled: false }
        Repeater {
            model: ["System", "Light", "Dark"]
            MenuItem { required property int index; required property string modelData
                text: modelData; checkable: true; checked: win.theme === index; onTriggered: win.theme=index }
        }
        MenuSeparator {}
        MenuItem { text: "Show tape measure"; checkable: true; checked: win.tapeVisible; onTriggered: win.tapeVisible=checked }
        MenuItem { text: "Keyboard shortcuts…"; onTriggered: keySettings.open() }
        MenuSeparator {}
        MenuItem { text: "About ThickMarks"; onTriggered: about.open() }
    }
    GridLayout {
        anchors.fill: parent
        anchors.topMargin: 1
        anchors.bottomMargin: 1
        columns: win.narrow ? 1 : 2
        rowSpacing: 1
        columnSpacing: 1
        Rectangle {
            Layout.fillHeight: true
            Layout.fillWidth: true
            Layout.minimumHeight: 125
            color: win.paper
            id: sheet
            property int gutter: Math.min(190,width*0.3)
            Rectangle {
                id: heading
                width: parent.width
                height: 40
                color: win.surface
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
                    function reveal() {
                        const r=edit.cursorRectangle
                        if (r.y < contentY) contentY=r.y
                        if (r.y+r.height > contentY+height-12) contentY=r.y+r.height-height+12
                        if (r.x < contentX) contentX=r.x
                        if (r.x > contentX+width-20) contentX=r.x-width+20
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
            Layout.fillHeight: !win.narrow
            Layout.fillWidth: win.narrow
            Layout.preferredWidth: win.narrow ? 1 : Math.min(464,win.width*0.4)
            Layout.preferredHeight: win.narrow ? Math.min(430,win.height*0.48) : 1
            host: win
            delayed: settle.running
        }
    }
    footer: Rectangle {
        height: 28
        color: win.surface
        Label { x: 14; anchors.verticalCenter: parent.verticalCenter; text: "Line "+(win.line+1)+"   /   "+edit.lineCount; color: win.muted; font.pixelSize: 12 }
        Label { id: feedback; anchors.centerIn: parent; color: win.ink; font.pixelSize: 12 }
        Label { anchors.right: parent.right; anchors.rightMargin: 15; anchors.verticalCenter: parent.verticalCenter; text: "UTF-8   ·   Local"; color: win.muted; font.pixelSize: 12 }
    }
}
