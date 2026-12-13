import QtQuick

Rectangle {
    id: control

    property bool playing: false

    signal clicked()

    implicitWidth: 46
    implicitHeight: 46
    width: implicitWidth
    height: implicitHeight
    radius: width / 2
    color: pointer.containsMouse && control.enabled ? "#7FA5FF" : "#5B8CFF"
    opacity: control.enabled ? 1.0 : 0.38

    Behavior on color { ColorAnimation { duration: 120 } }

    Canvas {
        id: glyph
        anchors.centerIn: parent
        width: 20
        height: 20

        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            ctx.fillStyle = "#0A0C10";
            if (control.playing) {
                ctx.fillRect(4, 2, 4, 16);
                ctx.fillRect(12, 2, 4, 16);
            } else {
                ctx.beginPath();
                ctx.moveTo(4, 2);
                ctx.lineTo(17, 10);
                ctx.lineTo(4, 18);
                ctx.closePath();
                ctx.fill();
            }
        }
    }

    onPlayingChanged: glyph.requestPaint()

    MouseArea {
        id: pointer
        anchors.fill: parent
        hoverEnabled: true
        enabled: control.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
