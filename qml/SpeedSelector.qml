import QtQuick

// Compact speed chip. The actual rate list is an in-scene overlay owned by
// Main.qml (a Popup would open a separate native window on Windows).
Item {
    id: root

    property real speed: 1.0
    property bool menuOpen: false
    readonly property var speeds: [0.5, 1.0, 1.25, 1.5, 2.0]

    signal clicked()

    implicitWidth: 64
    implicitHeight: 36
    opacity: enabled ? 1.0 : 0.45

    function labelFor(value) {
        var tenths = value * 10;
        var text = Math.abs(tenths - Math.round(tenths)) < 1e-6
                 ? value.toFixed(1)
                 : value.toFixed(2);
        return text + "x";
    }

    Rectangle {
        id: chip
        anchors.fill: parent
        radius: 9
        color: pointer.containsMouse || root.menuOpen ? "#2B303B" : "#191E26"
        border.width: 1
        border.color: root.menuOpen ? "#5B8CFF" : "#2F3741"

        Behavior on color { ColorAnimation { duration: 120 } }
        Behavior on border.color { ColorAnimation { duration: 120 } }

        Text {
            anchors.centerIn: parent
            text: root.labelFor(root.speed)
            color: "#E8EDF4"
            font.family: "sans-serif"
            font.pixelSize: 12
            font.weight: Font.DemiBold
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
