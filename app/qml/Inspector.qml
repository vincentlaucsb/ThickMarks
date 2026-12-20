import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: panel
    required property var host
    required property bool delayed
    property var detail: pad.busy ? ({}) : pad.detail
    readonly property bool lengthResult: !!detail.mark
    color: host.surface
    component Caption: Label {
        font.pixelSize: 11
        font.weight: Font.Bold
        font.letterSpacing: 1.3
        color: panel.host.muted
    }
    component Stat: RowLayout {
        property string title
        property string value
        Layout.fillWidth: true
        Label { text: parent.title; color: panel.host.muted; font.pixelSize: 13 }
        Label { Layout.fillWidth: true; text: parent.value; font.family: pad.mono; font.pixelSize: 15
            horizontalAlignment: Text.AlignRight; wrapMode: Text.WrapAnywhere }
    }
    ScrollView {
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        contentHeight: stack.implicitHeight+40
        ColumnLayout {
            id: stack
            x: 20
            y: 18
            width: panel.width-40
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Caption { text: "LINE "+(panel.host.line+1)+"   /   "+(panel.detail.category || "Result").toUpperCase() }
                Item { Layout.fillWidth: true }
                Label { visible: !!panel.detail.value; text: !!panel.detail.value && (!panel.detail.exact || panel.detail.choice==="decimal-in" && panel.detail.value.endsWith("…\"")) ? "≈  Approximate" : "=  Exact"
                    font.pixelSize: 13; color: panel.host.muted }
            }
            Label {
                Layout.fillWidth: true
                visible: !panel.detail.value
                text: panel.detail.error ? (panel.delayed ? "" : panel.detail.error) : (pad.busy ? "" : "Select a calculation to inspect its result.")
                color: panel.detail.error ? panel.host.warning : panel.host.muted
                wrapMode: Text.Wrap
                font.pixelSize: 15
            }
            RowLayout {
                visible: !!panel.detail.value
                Layout.fillWidth: true
                Label {
                    objectName: "activeResult"
                    Layout.fillWidth: true
                    text: panel.detail.value || ""
                    font.family: pad.mono
                    font.pixelSize: 38
                    font.bold: true
                    minimumPixelSize: 18
                    fontSizeMode: Text.HorizontalFit
                    wrapMode: Text.WrapAnywhere
                }
                Tool { glyph: "copy"; compact: true; hint: "Copy displayed result"; onClicked: panel.host.copy(panel.detail.value) }
            }
            Stat {
                visible: !!panel.detail.decimal && panel.detail.value!==panel.detail.decimal && !panel.lengthResult
                title: "Decimal"
                value: panel.detail.decimal || ""
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                visible: !!panel.detail.choices && panel.detail.choices.length>1
                Repeater {
                    model: panel.detail.choices || []
                    Tool {
                        required property var modelData
                        objectName: "convert_"+modelData.id
                        text: modelData.label
                        accent: panel.detail.choice===modelData.id
                        onClicked: pad.convert(modelData.id)
                    }
                }
            }
            Rectangle { visible: panel.lengthResult; Layout.fillWidth: true; height: 1; color: panel.host.edge; Layout.topMargin: 5 }
            Stat { visible: panel.lengthResult; title: panel.detail.exact ? "Exact inches" : "Approx. inches"; value: panel.detail.inches || "" }
            Stat { visible: panel.lengthResult && panel.detail.inches!==panel.detail.decimalIn; title: "Decimal"; value: panel.detail.decimalIn || "" }
            ColumnLayout {
                visible: panel.lengthResult && panel.host.tapeVisible
                Layout.fillWidth: true
                spacing: 12
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Caption { text: "TAPE MEASURE" }
                    Item { Layout.fillWidth: true }
                    Tool { text: "−"; hint: "Zoom out"; enabled: ruler.zoom>0.8; onClicked: ruler.zoom=Math.max(0.8,ruler.zoom-0.2) }
                    Tool { text: "+"; hint: "Zoom in"; enabled: ruler.zoom<1.6; onClicked: ruler.zoom=Math.min(1.6,ruler.zoom+0.2) }
                }
                Tape { id: ruler; Layout.fillWidth: true; Layout.preferredHeight: 115; dataSet: panel.detail; divisions: panel.host.divisions }
                RowLayout {
                    Label { color: panel.host.warning; text: "▼  Tape mark"; font.pixelSize: 12 }
                    Rectangle { visible: !!panel.detail.between; width: 8; height: 8; rotation: 45; color: panel.host.dark ? "#9dc6fa" : "#123957"; Layout.leftMargin: 7 }
                    Label { visible: !!panel.detail.between; text: "Calculated"; font.pixelSize: 12 }
                    Item { Layout.fillWidth: true }
                    Label { text: "Not to scale"; color: panel.host.muted; font.pixelSize: 12 }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: [2,4,8,16,32,64]
                        Tool {
                            required property int modelData
                            objectName: "precision"+modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: "1/"+modelData
                            hint: text+" inch"
                            accent: panel.host.divisions===modelData
                            onClicked: panel.host.divisions=modelData
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Repeater {
                        model: ["Nearest","Down","Up"]
                        Tool {
                            required property string modelData
                            required property int index
                            objectName: "mode"+index
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: modelData
                            accent: panel.host.rounding===index
                            onClicked: panel.host.rounding=index
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        objectName: "mark"
                        Layout.fillWidth: true
                        text: panel.detail.mark || ""
                        font.family: pad.mono
                        font.pixelSize: 25
                        font.bold: true
                        wrapMode: Text.WrapAnywhere
                    }
                    Tool { text: "Copy mark"; glyph: "copy"; onClicked: panel.host.copy(panel.detail.mark) }
                }
                Stat { title: "Difference"; value: panel.detail.difference || "" }
                Tool { text: panel.detail.exact ? "Copy exact inches" : "Copy calculated inches"; glyph: "copy"; onClicked: panel.host.copy(panel.detail.inches) }
            }
        }
    }
}
