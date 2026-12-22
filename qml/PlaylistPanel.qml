import QtQuick

// Right-side playlist drawer. Opening/closing is animated by the owner.
Rectangle {
    id: root

    property bool opened: false
    property var items: []
    property int currentIndex: -1

    signal itemActivated(int index)
    signal removeRequested(int index)
    signal addFilesRequested()
    signal addFolderRequested()
    signal clearRequested()
    signal closeRequested()

    width: 340
    color: "#F7101216"

    Rectangle {
        anchors.right: parent.left
        width: 20
        height: parent.height
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "#00000000" }
            GradientStop { position: 1.0; color: "#88000000" }
        }
    }

    Rectangle {
        width: 1
        height: parent.height
        color: "#1FFFFFFF"
    }

    Item {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 18
        anchors.rightMargin: 12
        anchors.topMargin: 18
        height: 30

        Text {
            id: titleText
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Плейлист")
            color: "#F2F5F9"
            font.family: "sans-serif"
            font.pixelSize: 17
            font.weight: Font.DemiBold
        }

        Text {
            anchors.left: titleText.right
            anchors.leftMargin: 8
            anchors.baseline: titleText.baseline
            text: root.items.length
            color: "#7E8A9A"
            font.family: "sans-serif"
            font.pixelSize: 12
        }

        Rectangle {
            id: closeButton
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 28
            height: 28
            radius: 7
            color: closePointer.containsMouse ? "#2B303B" : "transparent"

            Text {
                anchors.centerIn: parent
                text: "×"
                color: closePointer.containsMouse ? "#FFFFFF" : "#8B96A5"
                font.family: "sans-serif"
                font.pixelSize: 18
            }

            MouseArea {
                id: closePointer
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.closeRequested()
            }
        }
    }

    Row {
        id: actions
        anchors.top: header.bottom
        anchors.topMargin: 14
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        spacing: 8

        PanelButton {
            width: (actions.width - actions.spacing) / 2
            label: qsTr("Добавить файлы")
            onClicked: root.addFilesRequested()
        }

        PanelButton {
            width: (actions.width - actions.spacing) / 2
            label: qsTr("Добавить папку")
            onClicked: root.addFolderRequested()
        }
    }

    ListView {
        id: list
        anchors.top: actions.bottom
        anchors.topMargin: 14
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: footer.top
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.bottomMargin: 12
        clip: true
        model: root.items
        spacing: 2

        onCountChanged: {
            if (root.currentIndex >= 0)
                positionViewAtIndex(root.currentIndex, ListView.Center);
        }

        delegate: Rectangle {
            id: entry
            required property int index
            required property var modelData

            width: ListView.view ? ListView.view.width : 0
            height: 50
            radius: 7
            color: entry.index === root.currentIndex
                   ? "#24314D"
                   : (entryPointer.containsMouse ? "#1B2028" : "transparent")

            Behavior on color { ColorAnimation { duration: 90 } }

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.top: parent.top
                anchors.topMargin: 7
                width: parent.width - 54
                text: (entry.index + 1) + ". " + entry.modelData.name
                color: entry.index === root.currentIndex ? "#9DBBFF" : "#DCE4EF"
                font.family: "sans-serif"
                font.pixelSize: 12
                font.weight: Font.Medium
                elide: Text.ElideMiddle
            }

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 6
                width: parent.width - 54
                visible: entry.index === root.currentIndex
                text: qsTr("Сейчас играет")
                color: "#6F7B8A"
                font.family: "sans-serif"
                font.pixelSize: 10
            }

            MouseArea {
                id: entryPointer
                anchors.fill: parent
                anchors.rightMargin: 32
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.itemActivated(entry.index)
            }

            Rectangle {
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 24
                height: 24
                radius: 6
                color: removePointer.containsMouse ? "#3A2026" : "transparent"

                Text {
                    anchors.centerIn: parent
                    text: "×"
                    color: removePointer.containsMouse ? "#FF8A8A" : "#6F7B8A"
                    font.family: "sans-serif"
                    font.pixelSize: 16
                }

                MouseArea {
                    id: removePointer
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.removeRequested(entry.index)
                }
            }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 70
        visible: root.items.length === 0
        text: qsTr("Плейлист пуст.\nДобавьте файлы, папку\nили перетащите их в окно.")
        color: "#7E8A9A"
        font.family: "sans-serif"
        font.pixelSize: 12
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        lineHeight: 1.35
    }

    Item {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        anchors.bottomMargin: 16
        height: 38

        PanelButton {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 108
            height: 34
            label: qsTr("Очистить")
            enabled: root.items.length > 0
            onClicked: root.clearRequested()
        }

        Text {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: root.items.length + qsTr(" эл.")
            color: "#6F7B8A"
            font.family: "sans-serif"
            font.pixelSize: 11
        }
    }

    Connections {
        target: root

        function onOpenedChanged() {
            if (root.opened && root.currentIndex >= 0)
                list.positionViewAtIndex(root.currentIndex, ListView.Center);
        }

        function onCurrentIndexChanged() {
            if (root.currentIndex >= 0)
                list.positionViewAtIndex(root.currentIndex, ListView.Center);
        }
    }

    component PanelButton: Rectangle {
        id: button

        property string label: ""

        signal clicked()

        height: 32
        radius: 7
        color: button.enabled
               ? (pointer.containsMouse ? "#2B303B" : "#191E26")
               : "#15181D"
        border.width: 1
        border.color: "#2F3741"
        opacity: button.enabled ? 1.0 : 0.5

        Behavior on color { ColorAnimation { duration: 120 } }

        Text {
            anchors.centerIn: parent
            text: button.label
            color: "#DCE4EF"
            font.family: "sans-serif"
            font.pixelSize: 12
            font.weight: Font.Medium
        }

        MouseArea {
            id: pointer
            anchors.fill: parent
            hoverEnabled: true
            enabled: button.enabled
            cursorShape: Qt.PointingHandCursor
            onClicked: button.clicked()
        }
    }
}
