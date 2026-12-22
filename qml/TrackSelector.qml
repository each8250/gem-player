import QtQuick

// Compact chip for the current audio / subtitle track.
Item {
    id: root

    property string prefix: "AUD"
    property string value: "—"
    property bool menuOpen: false

    signal clicked()

    implicitWidth: Math.min(132, Math.max(62, textItem.implicitWidth + 24))
    implicitHeight: 36
    opacity: enabled ? 1.0 : 0.45

    Rectangle {
        anchors.fill: parent
        radius: 9
        color: pointer.containsMouse || root.menuOpen ? "#2B303B" : "#191E26"
        border.width: 1
        border.color: root.menuOpen ? "#5B8CFF" : "#2F3741"

        Behavior on color { ColorAnimation { duration: 120 } }
        Behavior on border.color { ColorAnimation { duration: 120 } }

        Text {
            id: textItem
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 20)
            text: root.prefix + " · " + root.value
            color: "#E8EDF4"
            font.family: "sans-serif"
            font.pixelSize: 12
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }

        MouseArea {
            id: pointer
            anchors.fill: parent
            hoverEnabled: true
            enabled: root.enabled
            cursorShape: Qt.PointingHandCursor
            onPressed: root.clicked()
        }
    }
}
