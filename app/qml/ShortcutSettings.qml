import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Popup {
    id: panel
    objectName: "shortcutSettings"
    required property var host
    property string recording
    property string warning
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 16
    width: Math.min(host.width-30,464)
    height: stack.implicitHeight + padding*2
    closePolicy: Popup.CloseOnPressOutside | (recording ? Popup.NoAutoClose : Popup.CloseOnEscape)
    onClosed: { recording=""; warning="" }
    background: Rectangle { color: panel.host.paper; border.color: panel.host.edge; radius: 7 }

    contentItem: ColumnLayout {
        id: stack
        spacing: 7
        Keys.onShortcutOverride: event => event.accepted = panel.recording !== ""
        Keys.onPressed: event => {
            if (!panel.recording) return
            event.accepted=true
            if(event.isAutoRepeat || [Qt.Key_Shift,Qt.Key_Alt,Qt.Key_Control,Qt.Key_Meta,Qt.Key_AltGr].includes(event.key))return
            panel.warning=event.key===Qt.Key_Escape ? "" : pad.shortcuts.assign(panel.recording,event.key,event.modifiers)
            if (!panel.warning) panel.recording=""
        }
        Label { text: "Keyboard shortcuts"; font.bold: true; font.pixelSize: 17 }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: panel.warning || (panel.recording ? "Press a shortcut, Backspace to clear or Esc to cancel." : "Select a shortcut to change it.")
            color: panel.warning ? panel.host.warning : panel.host.muted
        }
        Repeater {
            model: pad.shortcuts.actions
            RowLayout {
                id: row
                required property string modelData
                readonly property var binding: pad.shortcuts.bindings[modelData]
                Layout.fillWidth: true
                Label { text: row.binding.title; Layout.fillWidth: true }
                Tool {
                    objectName: "shortcut_"+row.modelData
                    accent: panel.recording===row.modelData
                    text: accent ? "Press keys…" : row.binding.label || "Unassigned"
                    hint: row.binding.title+" · "+text
                    Layout.minimumWidth: 126
                    onClicked: {
                        panel.recording=row.modelData
                        panel.warning=""
                        stack.forceActiveFocus()
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 8
            Tool { text: "Restore defaults"; onClicked: { pad.shortcuts.reset(); panel.recording=""; panel.warning="" } }
            Item { Layout.fillWidth: true }
            Tool { text: "Done"; accent: true; onClicked: panel.close() }
        }
    }
}
