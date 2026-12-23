import QtQuick

// Small square icon button used for playlist and subtitle loading.
Rectangle {
    id: control

    property string icon: "list"
    property bool highlighted: false

    signal clicked()

    implicitWidth: 36
    implicitHeight: 36
    width: implicitWidth
    height: implicitHeight
    radius: 9
    color: pointer.containsMouse && control.enabled ? "#2B303B" : "#191E26"
    border.width: 1
    border.color: control.highlighted ? "#5B8CFF" : "#2F3741"
    opacity: control.enabled ? 1.0 : 0.45

    Behavior on color { ColorAnimation { duration: 120 } }
    Behavior on border.color { ColorAnimation { duration: 120 } }

    Canvas {
        id: canvas
        anchors.centerIn: parent
        width: 18
        height: 18

        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            ctx.strokeStyle = control.enabled ? "#DCE4EF" : "#6E7785";
            ctx.fillStyle = ctx.strokeStyle;
            ctx.lineWidth = 1.6;

            if (control.icon === "list") {
                for (var i = 0; i < 3; ++i) {
                    var y = 4 + i * 5;
                    ctx.beginPath();
                    ctx.arc(2.5, y, 1.2, 0, Math.PI * 2);
                    ctx.fill();
                    ctx.beginPath();
                    ctx.moveTo(7, y);
                    ctx.lineTo(16, y);
                    ctx.stroke();
                }
            } else if (control.icon === "cc+") {
                ctx.font = "bold 10px sans-serif";
                ctx.fillText("CC", 0, 9);
                ctx.beginPath();
                ctx.moveTo(12, 12.5);
                ctx.lineTo(17, 12.5);
                ctx.moveTo(14.5, 10);
                ctx.lineTo(14.5, 15);
                ctx.stroke();
            } else if (control.icon === "camera") {
                // Camera body with lens circle and viewfinder bump.
                ctx.beginPath();
                ctx.rect(1, 6, 16, 10);
                ctx.stroke();
                ctx.beginPath();
                ctx.arc(9, 11, 3, 0, Math.PI * 2);
                ctx.stroke();
                ctx.beginPath();
                ctx.moveTo(6, 6);
                ctx.lineTo(7, 4);
                ctx.lineTo(11, 4);
                ctx.lineTo(12, 6);
                ctx.stroke();
            }
        }
    }

    onIconChanged: canvas.requestPaint()
    onEnabledChanged: canvas.requestPaint()

    MouseArea {
        id: pointer
        anchors.fill: parent
        hoverEnabled: true
        enabled: control.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
