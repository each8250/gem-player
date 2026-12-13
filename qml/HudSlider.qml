import QtQuick
import QtQuick.Controls

// Thin dark slider used both for the timeline and for the volume control.
Slider {
    id: control

    property bool compact: false

    hoverEnabled: true
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    implicitHeight: compact ? 18 : 24

    background: Rectangle {
        x: control.leftPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        width: control.availableWidth
        height: control.compact ? 3 : 4
        radius: height / 2
        color: "#26FFFFFF"

        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: parent.radius
            color: !control.enabled ? "#3AFFFFFF"
                                  : (control.compact ? "#C9D4E5" : "#5B8CFF")
        }
    }

    handle: Rectangle {
        x: control.leftPadding
           + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + (control.availableHeight - height) / 2
        implicitWidth: control.compact ? 11 : 14
        implicitHeight: implicitWidth
        radius: width / 2
        color: "#F2F5F9"
        border.width: control.compact ? 0 : 2
        border.color: "#5B8CFF"
        scale: control.pressed ? 1.18 : (control.hovered ? 1.08 : 1.0)

        Behavior on scale { NumberAnimation { duration: 90 } }
    }
}
