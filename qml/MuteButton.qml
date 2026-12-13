import QtQuick

// Speaker button with a live-drawn icon; crossing lines when muted.
Rectangle {
    id: control

    property bool muted: false

    signal clicked()

    implicitWidth: 40
    implicitHeight: 40
    width: implicitWidth
    height: implicitHeight
    radius: 9
    color: pointer.containsMouse && control.enabled ? "#2B303B" : "#191E26"
    border.width: 1
    border.color: "#2F3741"
    opacity: control.enabled ? 1.0 : 0.45

    Behavior on color { ColorAnimation { duration: 120 } }

    Canvas {
        id: glyph
        anchors.centerIn: parent
        width: 22
        height: 20

        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            ctx.fillStyle = control.muted ? "#8B96A5" : "#E8EDF4";
            ctx.strokeStyle = ctx.fillStyle;
            ctx.lineWidth = 1.8;

            // Speaker body.
            ctx.beginPath();
            ctx.moveTo(2, 7);
            ctx.lineTo(6, 7);
            ctx.lineTo(11, 3);
            ctx.lineTo(11, 17);
            ctx.lineTo(6, 13);
            ctx.lineTo(2, 13);
            ctx.closePath();
            ctx.fill();

            if (control.muted) {
                ctx.strokeStyle = "#FF6B6B";
                ctx.lineWidth = 2;
                ctx.beginPath();
                ctx.moveTo(13, 6);
                ctx.lineTo(20, 14);
                ctx.moveTo(20, 6);
                ctx.lineTo(13, 14);
                ctx.stroke();
            } else {
                // Two sound waves.
                ctx.beginPath();
                ctx.arc(12, 10, 4, -0.75, 0.75);
                ctx.stroke();
                ctx.beginPath();
                ctx.arc(12, 10, 7, -0.7, 0.7);
                ctx.stroke();
            }
        }
    }

    onMutedChanged: glyph.requestPaint()

    MouseArea {
        id: pointer
        anchors.fill: parent
        hoverEnabled: true
        enabled: control.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
