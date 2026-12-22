import QtQuick

// In-scene popup menu. A Controls Popup would open a separate native window
// on Windows, which breaks positioning and input targeting.
Item {
    id: root

    property bool opened: false
    property var items: []
    property int menuWidth: 240
    property int itemHeight: 32

    signal activated(var id)

    width: menuWidth
    height: items.length > 0
            ? items.length * itemHeight + (items.length - 1) * 2 + 12
            : 0
    visible: opened && items.length > 0
    z: 40

    Rectangle {
        anchors.fill: parent
        radius: 10
        color: "#F21A1D22"
        border.width: 1
        border.color: "#2F3741"
    }

    Column {
        id: column
        anchors.fill: parent
        anchors.margins: 6
        spacing: 2

        Repeater {
            model: root.items

            delegate: Rectangle {
                id: row

                property var itemData: modelData

                width: column.width
                height: root.itemHeight
                radius: 6
                color: pointer.containsMouse
                       ? "#2B303B"
                       : (row.itemData.selected ? "#24314D" : "transparent")

                Behavior on color { ColorAnimation { duration: 80 } }

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    text: row.itemData.selected ? "✓" : ""
                    color: "#9DBBFF"
                    font.family: "sans-serif"
                    font.pixelSize: 12
                }

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 26
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.itemData.label
                    color: row.itemData.selected ? "#9DBBFF" : "#DCE4EF"
                    font.family: "sans-serif"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }

                MouseArea {
                    id: pointer
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPressed: {
                        root.opened = false;
                        root.activated(row.itemData.id);
                    }
                }
            }
        }
    }
}
