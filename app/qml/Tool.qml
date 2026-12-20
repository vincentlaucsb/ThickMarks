import QtQuick
import QtQuick.Controls.Basic

Button {
    id: control
    property bool accent: false
    property string glyph
    property bool compact: false
    property string hint: text
    implicitHeight: 32
    implicitWidth: Math.max(32, contentItem.implicitWidth + 20)
    hoverEnabled: true
    font.pixelSize: 13
    font.weight: Font.Medium
    Accessible.name: hint
    ToolTip.visible: hovered && hint.length > 0
    ToolTip.text: hint
    ToolTip.delay: 600
    icon.source: glyph ? "qrc:/icons/" + glyph + ".svg" : ""
    icon.width: 17
    icon.height: 17
    icon.color: accent || !ApplicationWindow.window ? "#202124" : ApplicationWindow.window.ink
    display: compact ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
    background: Rectangle {
        radius: 5
        color: control.accent ? (control.down ? "#e9bb00" : "#ffd400") :
               control.down ? control.palette.mid : control.hovered ? control.palette.light : control.palette.button
        border.color: control.visualFocus ? "#3684d3" : control.accent ? "#dbb900" : control.palette.mid
        border.width: control.visualFocus ? 2 : 1
    }
    palette.buttonText: accent ? "#202124" : (ApplicationWindow.window ? ApplicationWindow.window.ink : "#202124")
}
