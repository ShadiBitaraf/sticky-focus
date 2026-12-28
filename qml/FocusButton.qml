import QtQuick
import QtQuick.Controls

Button {
    id: control
    property bool primary: false
    property bool onDarkSurface: false
    leftPadding: 13
    rightPadding: 13
    topPadding: 9
    bottomPadding: 9
    font.weight: Font.DemiBold
    hoverEnabled: true
    contentItem: Text {
        text: control.text
        font: control.font
        textFormat: Text.PlainText
        color: !control.enabled ? "#59695D" : control.onDarkSurface ? "#193C2A" : control.primary ? "#FFFFFF" : "#20362C"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        implicitWidth: 88
        implicitHeight: 40
        radius: 8
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? "#84631A" : control.onDarkSurface ? "#C5D8B7" : control.primary ? "#285A40" : "#79917C"
        color: !control.enabled ? "#E3E8DF"
            : control.onDarkSurface ? (control.down ? "#C7D6C1" : control.hovered ? "#E1ECD7" : "#F7F5EF")
            : control.primary ? (control.down ? "#1C432F" : control.hovered ? "#214D36" : "#285A40")
            : control.down ? "#C7D6C1" : control.hovered ? "#D6E1CF" : "#E5EBDD"
    }
}
