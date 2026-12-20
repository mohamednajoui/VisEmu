import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Button {
    required property var theme
    id: control
    property bool primary: false
    property string glyph: ""
    property string hint: ""
    property bool flatStyle: false
    readonly property color foreground: primary ? theme.ink : theme.paper
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.description: hint
    implicitHeight: Math.max(52, contentItem.implicitHeight + 20)
    implicitWidth: contentItem.implicitWidth + 28
    padding: 10
    ToolTip.visible: hovered && hint !== ""
    ToolTip.text: hint
    ToolTip.delay: 650
    Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
    Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
    background: Rectangle {
        radius: 8
        color: control.primary ? (control.down ? "#95d7aa" : control.hovered ? "#c7f5d4" : theme.mint)
             : control.down ? "#414d48" : control.hovered ? "#353e3f"
             : control.flatStyle ? "transparent" : theme.panel
        border.width: control.activeFocus ? 2 : 0
        border.color: control.activeFocus ? theme.focusRing : "#74848d"
    }
    contentItem: RowLayout {
        spacing: 10
        Text {
            font.family: "Font Awesome 6 Free"
            font.weight: Font.Black
            font.pixelSize: 21
            Accessible.ignored: true
            visible: control.glyph !== ""; text: control.glyph; color: control.foreground
        }
        Text {
            font.family: control.theme.font.family
            font.pixelSize: 20
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: control.text
            font.weight: Font.DemiBold
            color: control.foreground
        }
    }
    onActiveFocusChanged: if (activeFocus) theme.reveal(control)
}
