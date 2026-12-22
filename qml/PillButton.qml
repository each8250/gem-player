import QtQuick

Rectangle {
    id: control

    property string label: ""
    property bool accented: false

    signal clicked()

    implicitWidth: textItem.implicitWidth + 36
    implicitHeight: 40
    width: implicitWidth
    height: implicitHeight
    radius: 10
    color: accented
           ? (pointer.containsMouse ? "#7FA5FF" : "#5B8CFF")
           : (pointer.containsMouse ? "#2B303B" : "#191E26")
    border.width: accented ? 0 : 1
    border.color: "#2F3741"
    opacity: enabled ? 1.0 : 0.45

    Behavior on color { ColorAnimation { duration: 120 } }

    Text {
        id: textItem
        anchors.centerIn: parent
        text: control.label
        color: control.accented ? "#0A0C10" : "#E8EDF4"
        font.family: "sans-serif"
        font.pixelSize: 14
        font.weight: Font.DemiBold
    }

    MouseArea {
        id: pointer
        anchors.fill: parent
        hoverEnabled: true
        enabled: control.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
