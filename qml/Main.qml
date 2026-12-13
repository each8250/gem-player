import QtQuick
import QtQuick.Window
import QtQuick.Dialogs
import QtQuick.Controls
import GemPlayer

Window {
    id: root

    width: 1120
    height: 700
    minimumWidth: 880
    minimumHeight: 420
    visible: false
    color: "#08090B"

    readonly property color accentColor: "#5B8CFF"
    readonly property bool fullscreen: visibility === Window.FullScreen
    property bool chromeVisible: true
    property bool playlistVisible: false
    property string openMenuKind: ""
    property var menuItems: []

    // Last windowed geometry, saved so fullscreen/maximized state does not
    // overwrite the normal window position.
    property int windowedX: 0
    property int windowedY: 0
    property int windowedWidth: width
    property int windowedHeight: height

    title: Player.hasMedia && Player.mediaTitle.length > 0
           ? Player.mediaTitle + " — GemPlayer"
           : "GemPlayer"

    // ------------------------------------------------------------------
    // OSD helpers
    // ------------------------------------------------------------------
    function showOsd(message) {
        if (message.length === 0)
            return;
        osdText.text = message;
        osd.opacity = 1.0;
        osdTimer.restart();
    }

    function showChrome() {
        chromeVisible = true;
        if (Player.isPlaying)
            hideTimer.restart();
    }

    function hideChrome() {
        if (!Player.isPlaying)
            return;
        closeMenu();
        chromeVisible = false;
    }

    function closeMenu() {
        openMenuKind = "";
        menuItems = [];
    }

    function placeMenu(anchor, width) {
        if (openMenuKind === "" || !anchor)
            return;

        var origin = anchor.mapToItem(root.contentItem, 0, 0);
        var itemCount = menuItems.length;
        var menuHeight = itemCount * 32 + Math.max(0, itemCount - 1) * 2 + 12;

        var x = origin.x + (anchor.width - width) / 2;
        x = Math.max(12, Math.min(root.width - width - 12, x));
        var y = origin.y - menuHeight - 10;
        if (y < 12)
            y = origin.y + anchor.height + 10;

        menuOverlay.x = x;
        menuOverlay.y = y;
    }

    function openMenu(kind, anchor, items, width) {
        if (openMenuKind === kind) {
            closeMenu();
            return;
        }
        playlistVisible = false;
        openMenuKind = kind;
        menuItems = items;
        menuOverlay.menuWidth = width;
        placeMenu(anchor, width);
        showChrome();
    }

    function menuLabelFor(id) {
        for (var i = 0; i < menuItems.length; ++i) {
            if (menuItems[i].id === id)
                return menuItems[i].label;
        }
        return "";
    }

    function activateMenuItem(id) {
        if (openMenuKind === "speed") {
            selectSpeed(id);
        } else if (openMenuKind === "audio") {
            Player.setAudioTrack(id);
            showChrome();
            showOsd(qsTr("Аудио: ") + menuLabelFor(id));
        } else if (openMenuKind === "sub") {
            Player.setSubtitleTrack(id);
            showChrome();
            showOsd(id < 0 ? qsTr("Субтитры выключены")
                           : qsTr("Субтитры: ") + menuLabelFor(id));
        } else if (openMenuKind === "settings") {
            showOsd(qsTr("Настройки — в разработке"));
            closeMenu();
        }
        closeMenu();
    }

    function showSpeedMenu() {
        var items = [];
        for (var i = 0; i < speedSelector.speeds.length; ++i) {
            var value = speedSelector.speeds[i];
            items.push({
                id: value,
                label: speedSelector.labelFor(value),
                selected: Math.abs(Player.speed - value) < 0.001
            });
        }
        openMenu("speed", speedSelector, items, 120);
    }

    function showTracksMenu() {
        root.openMenuKind = "tracks";
        root.showChrome();
    }

    function showSettingsMenu() {
        root.openMenuKind = "settings";
        root.showChrome();
    }

    function showAudioMenu() {
        if (Player.audioTracks.length === 0) {
            showOsd(qsTr("Аудиодорожек нет"));
            return;
        }
        var items = [];
        for (var i = 0; i < Player.audioTracks.length; ++i) {
            var track = Player.audioTracks[i];
            items.push({
                id: track.id,
                label: track.label,
                selected: track.id === Player.activeAudioId
            });
        }
        openMenu("audio", audioSelector, items, 280);
    }

    function showSubtitleMenu() {
        var items = [{
            id: -1,
            label: qsTr("Выключить"),
            selected: Player.activeSubtitleId < 0
        }];
        for (var i = 0; i < Player.subtitleTracks.length; ++i) {
            var track = Player.subtitleTracks[i];
            items.push({
                id: track.id,
                label: track.label + (track.external ? qsTr(" (внешние)") : ""),
                selected: track.id === Player.activeSubtitleId
            });
        }
        openMenu("sub", subtitleSelector, items, 300);
    }

    function trackLabel(list, id, fallback) {
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === id)
                return list[i].label;
        }
        return fallback;
    }

    function togglePlaylist() {
        playlistVisible = !playlistVisible;
        closeMenu();
        showChrome();
    }

    function restoreWindowGeometry() {
        var geometry = Player.windowGeometry();
        if (geometry.width >= minimumWidth && geometry.height >= minimumHeight) {
            width = geometry.width;
            height = geometry.height;
        }
        var minX = Screen.virtualX - width + 100;
        var maxX = Screen.virtualX + Screen.virtualWidth - 100;
        var minY = Screen.virtualY - 20;
        var maxY = Screen.virtualY + Screen.virtualHeight - 100;
        if (geometry.x >= minX && geometry.x <= maxX
                && geometry.y >= minY && geometry.y <= maxY) {
            x = geometry.x;
            y = geometry.y;
        }
        windowedX = x;
        windowedY = y;
        windowedWidth = width;
        windowedHeight = height;
        if (geometry.maximized)
            visibility = Window.Maximized;
    }

    function persistGeometry() {
        if (fullscreen)
            return;
        Player.saveWindowGeometry(windowedX, windowedY, windowedWidth, windowedHeight,
                                  visibility === Window.Maximized);
    }

    function togglePlayback() {
        if (!Player.hasMedia)
            return;
        var willPlay = !Player.isPlaying;
        Player.togglePlayPause();
        showChrome();
        showOsd(willPlay ? qsTr("Воспроизведение") : qsTr("Пауза"));
    }

    function changeVolume(delta) {
        var value = Math.max(0, Math.min(100, Player.volume + delta));
        Player.setVolume(value);
        showChrome();
        showOsd(qsTr("Громкость: ") + Math.round(value) + "%");
    }

    function toggleMute() {
        var willMute = !Player.muted;
        Player.toggleMute();
        showChrome();
        showOsd(willMute ? qsTr("Звук выключен") : qsTr("Звук включён"));
    }

    function seekBy(seconds) {
        if (!Player.hasMedia)
            return;
        Player.seekRelative(seconds);
        showChrome();
        showOsd((seconds > 0 ? "+" : "") + seconds + qsTr(" с"));
    }

    function selectSpeed(value) {
        Player.setSpeed(value);
        showChrome();
        showOsd(qsTr("Скорость: ") + speedSelector.labelFor(value));
    }

    function stepFrame(forward) {
        if (!Player.hasMedia)
            return;
        Player.stepFrame(forward);
        showChrome();
        showOsd(forward ? qsTr("Кадр вперёд") : qsTr("Кадр назад"));
    }

    function toggleFullscreen() {
        var willFullscreen = !fullscreen;
        if (willFullscreen)
            playlistVisible = false;
        visibility = willFullscreen ? Window.FullScreen : Window.Windowed;
        showChrome();
        showOsd(willFullscreen ? qsTr("Полный экран") : qsTr("Оконный режим"));
    }

    function exitFullscreen() {
        if (!fullscreen)
            return;
        visibility = Window.Windowed;
        showChrome();
        showOsd(qsTr("Оконный режим"));
    }

    // Hide the chrome 2.5 s after the last pointer/key activity, but only
    // while something is actually playing.
    Timer {
        id: hideTimer
        interval: 2500
        repeat: false
        onTriggered: {
            if (Player.isPlaying
                    && !hudHover.hovered
                    && !timeline.pressed
                    && !volumeSlider.pressed
                    && root.openMenuKind === ""
                    && !root.playlistVisible) {
                root.hideChrome();
            }
        }
    }

    // ------------------------------------------------------------------
    // Video surface (libmpv renders into this QQuickFramebufferObject)
    // ------------------------------------------------------------------
    MpvVideoItem {
        id: videoItem
        anchors.fill: parent
        player: Player
        mediaActive: Player.hasMedia
    }

    // Click to toggle playback, double click for fullscreen, wheel for volume.
    MouseArea {
        id: videoMouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        cursorShape: root.chromeVisible || !Player.isPlaying
                     ? Qt.ArrowCursor
                     : Qt.BlankCursor

        onEntered: root.showChrome()
        onPositionChanged: root.showChrome()
        onPressed: root.showChrome()
        onClicked: clickTimer.restart()
        onDoubleClicked: {
            clickTimer.stop();
            root.toggleFullscreen();
        }
        onWheel: (wheel) => {
            if (wheel.angleDelta.y === 0)
                return;
            root.changeVolume(wheel.angleDelta.y > 0 ? 3 : -3);
            wheel.accepted = true;
        }
    }

    Timer {
        id: clickTimer
        interval: 240
        onTriggered: root.togglePlayback()
    }

    // ------------------------------------------------------------------
    // Drag and drop
    // ------------------------------------------------------------------
    DropArea {
        id: dropArea
        anchors.fill: parent

        onDropped: (drop) => {
            if (!drop.hasUrls || drop.urls.length === 0)
                return;

            var startIndex = Player.playlistCount;
            for (var i = 0; i < drop.urls.length; ++i)
                Player.addToPlaylist(drop.urls[i]);

            var added = Player.playlistCount - startIndex;
            if (added > 0) {
                if (!Player.hasMedia)
                    Player.playPlaylistItem(startIndex);
                root.showChrome();
                root.showOsd(qsTr("Добавлено в плейлист: ") + added);
            }
            drop.acceptProposedAction();
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 8
        radius: 10
        color: "transparent"
        border.width: 2
        border.color: root.accentColor
        visible: dropArea.containsDrag
    }

    // ------------------------------------------------------------------
    // Empty state
    // ------------------------------------------------------------------
    Column {
        id: emptyState
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -30
        width: Math.min(root.width - 120, 460)
        spacing: 16
        visible: !Player.hasMedia

        Rectangle {
            width: 86
            height: 86
            radius: 43
            anchors.horizontalCenter: parent.horizontalCenter
            color: "#14FFFFFF"
            border.width: 1
            border.color: "#26FFFFFF"

            Canvas {
                anchors.centerIn: parent
                width: 34
                height: 34

                onPaint: {
                    var ctx = getContext("2d");
                    ctx.clearRect(0, 0, width, height);
                    ctx.fillStyle = "#DCE4EF";
                    ctx.beginPath();
                    ctx.moveTo(6, 2);
                    ctx.lineTo(29, 17);
                    ctx.lineTo(6, 32);
                    ctx.closePath();
                    ctx.fill();
                }
            }
        }

        Text {
            width: parent.width
            text: "GemPlayer"
            color: "#F2F5F9"
            font.family: "Segoe UI"
            font.pixelSize: 28
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
        }

        Text {
            width: parent.width
            text: qsTr("Перетащите видео или аудиофайл в окно")
            color: "#8E99A8"
            font.family: "Segoe UI"
            font.pixelSize: 14
            horizontalAlignment: Text.AlignHCenter
        }

        Item {
            width: parent.width
            height: 44

            PillButton {
                anchors.centerIn: parent
                label: qsTr("Открыть файл")
                accented: true
                onClicked: openDialog.open()
            }
        }
    }

    // Paused indicator in the middle of the picture.
    Rectangle {
        anchors.centerIn: parent
        width: 96
        height: 96
        radius: 48
        color: "#66000000"
        border.width: 1
        border.color: "#22FFFFFF"
        visible: Player.hasMedia && !Player.isPlaying

        Canvas {
            anchors.centerIn: parent
            width: 30
            height: 34

            onPaint: {
                var ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                ctx.fillStyle = "#F2F5F9";
                ctx.beginPath();
                ctx.moveTo(4, 2);
                ctx.lineTo(27, 17);
                ctx.lineTo(4, 32);
                ctx.closePath();
                ctx.fill();
            }
        }
    }

    // ------------------------------------------------------------------
    // Bottom HUD / OSD panel
    // ------------------------------------------------------------------
    Item {
        id: hud
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 158
        opacity: root.chromeVisible ? 1.0 : 0.0
        visible: opacity > 0

        Behavior on opacity {
            NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
        }

        HoverHandler {
            id: hudHover
            onHoveredChanged: {
                if (hovered)
                    root.showChrome();
                else if (Player.isPlaying)
                    hideTimer.restart();
            }
        }

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#0008090B" }
                GradientStop { position: 0.5; color: "#B308090B" }
                GradientStop { position: 1.0; color: "#F708090B" }
            }
        }

        // --------------------------------------------------------------
        // Timeline row
        // --------------------------------------------------------------
        Item {
            id: timelineRow
            anchors.top: parent.top
            anchors.topMargin: 20
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            height: 24

            Text {
                id: currentTime
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 62
                text: Player.formatTime(timeline.pressed
                                        ? timeline.value
                                        : Player.position)
                color: "#C7D0DD"
                font.family: "Consolas"
                font.pixelSize: 12
                horizontalAlignment: Text.AlignLeft
            }

            HudSlider {
                id: timeline
                anchors.left: currentTime.right
                anchors.leftMargin: 10
                anchors.right: durationTime.left
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                from: 0
                to: Math.max(Player.duration, 1)
                enabled: Player.hasMedia && Player.duration > 0

                onMoved: {
                    if (Player.hasMedia)
                        Player.seekAbsolute(value);
                }
            }

            Text {
                id: durationTime
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 62
                text: Player.hasMedia && Player.duration > 0
                      ? Player.formatTime(Player.duration)
                      : "00:00"
                color: "#8B96A5"
                font.family: "Consolas"
                font.pixelSize: 12
                horizontalAlignment: Text.AlignRight
            }
        }

        // --------------------------------------------------------------
        // Controls row
        // --------------------------------------------------------------
        Item {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            anchors.bottomMargin: 18
            height: 46

            PillButton {
                id: openButton
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                label: qsTr("Открыть файл")
                onClicked: openDialog.open()
                visible: !Player.hasMedia
                width: Player.hasMedia ? 0 : implicitWidth
                opacity: Player.hasMedia ? 0.0 : 1.0
                Behavior on width { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
                Behavior on opacity { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
            }

            PlayPauseButton {
                id: playButton
                anchors.left: openButton.right
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                playing: Player.isPlaying
                enabled: Player.hasMedia
                onClicked: root.togglePlayback()
            }

            MuteButton {
                id: muteButton
                anchors.left: playButton.right
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                muted: Player.muted
                enabled: Player.hasMedia
                onClicked: root.toggleMute()
            }

            HudSlider {
                id: volumeSlider
                anchors.left: muteButton.right
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                width: 96
                compact: true
                from: 0
                to: 100
                enabled: Player.hasMedia

                onMoved: {
                    Player.setVolume(value);
                    root.showChrome();
                    root.showOsd(qsTr("Громкость: ") + Math.round(value) + "%");
                }
            }

            SpeedSelector {
                id: speedSelector
                anchors.left: volumeSlider.right
                anchors.leftMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                speed: Player.speed
                menuOpen: root.openMenuKind === "speed"
                enabled: Player.hasMedia
                onClicked: root.showSpeedMenu()
            }

            // Combined track button (subtitle/audio menu).
            ToolButton {
                id: trackButton
                anchors.left: speedSelector.right
                anchors.leftMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                icon: Player.activeSubtitleId >= 0 ? "cc" : "cc+"
                enabled: Player.hasMedia
                onClicked: root.openMenuKind === "tracks" ? root.closeMenu() : root.showTracksMenu()
            }

            // Tracks menu – sub + audio.
            MouseArea {
                id: tracksMenuArea
                anchors.fill: parent
                visible: root.openMenuKind === "tracks"
                onPressed: {
                    root.closeMenu();
                    root.showChrome();
                }
            }

            MenuOverlay {
                id: tracksMenu
                items: [
                    // Subtitle section
                    {label: qsTr("Субтитры"), disabled: true},
                    {label: qsTr("—")},
                    {label: qsTr("Выключить"),
                     id: "sub-off",
                     selected: Player.activeSubtitleId < 0,
                     onActivated: Player.setSubtitleTrack(-1)},
                    ...(Player.subtitleTracks.length > 0
                         ? Player.subtitleTracks.map(function(t) {
                             return {
                                 label: t.label + (t.external ? qsTr(" (внешние)") : ""),
                                 id: t.id,
                                 selected: t.id === Player.activeSubtitleId,
                                 onActivated: Player.setSubtitleTrack
                             };
                         }) : [])
                    // Audio section
                    {label: qsTr("Аудиодорожек нет"), disabled: true},
                    {label: qsTr("—")},
                    ...(Player.audioTracks.length > 0
                         ? Player.audioTracks.map(function(t) {
                             return {
                                 label: t.label,
                                 id: t.id,
                                 selected: t.id === Player.activeAudioId,
                                 onActivated: Player.setAudioTrack
                             };
                         }) : [])
                ]
                onActivated: (id) => {
                    if (id === "sub-off") {
                        Player.setSubtitleTrack(-1);
                    } else if (id !== undefined) {
                        Player.setSubtitleTrack(id);
                    }
                    root.closeMenu();
                }
            }

            ToolButton {
                id: playlistButton
                anchors.leftMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                prefix: "AUD"
                value: root.trackLabel(Player.audioTracks, Player.activeAudioId, "—")
                menuOpen: root.openMenuKind === "audio"
                enabled: Player.hasMedia && Player.audioTracks.length > 0
                onClicked: root.showAudioMenu()
            }

            TrackSelector {
                id: subtitleSelector
                anchors.left: audioSelector.right
                anchors.leftMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                prefix: "CC"
                value: Player.activeSubtitleId >= 0
                       ? root.trackLabel(Player.subtitleTracks,
                                         Player.activeSubtitleId, "—")
                       : qsTr("выкл")
                menuOpen: root.openMenuKind === "sub"
                enabled: Player.hasMedia
                onClicked: root.showSubtitleMenu()
            }

            ToolButton {
                id: subtitleButton
                anchors.left: subtitleSelector.right
                anchors.leftMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                icon: "cc+"
                enabled: Player.hasMedia
                onClicked: subtitleDialog.open()
            }

            ToolButton {
                id: playlistButton
                anchors.right: parent.right
                anchors.rightMargin: 24
                anchors.verticalCenter: parent.verticalCenter
                icon: "list"
                highlighted: root.playlistVisible
                onClicked: root.togglePlaylist()
            }

            ToolButton {
                id: settingsButton
                anchors.right: playlistButton.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                icon: "settings"
                enabled: Player.hasMedia
                onClicked: root.showSettingsMenu()
            }
        }
    }

    // ------------------------------------------------------------------
    // Popup menus (in-scene so they stay inside the native window)
    // ------------------------------------------------------------------
    MouseArea {
        anchors.fill: parent
        visible: root.openMenuKind !== ""
        z: 39
        onPressed: {
            root.closeMenu();
            root.showChrome();
        }
    }

    MenuOverlay {
        id: menuOverlay
        items: root.menuItems
        opened: root.openMenuKind !== ""
        onActivated: (id) => root.activateMenuItem(id)
    }

    // ------------------------------------------------------------------
    // Playlist drawer – closed by Escape, close button, P key,
    // fullscreen transition, or clicking outside the drawer area.
    // The former full-window MouseArea onPressed was swallowing clicks
    // inside the drawer (buttons, list items), so we removed it and
    // rely on the dedicated signals/shortcuts instead.
    // ------------------------------------------------------------------

    PlaylistPanel {
        id: playlistPanel
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 340
        x: root.playlistVisible ? root.width - width : root.width
        visible: x < root.width
        opened: root.playlistVisible
        items: Player.playlistItems
        currentIndex: Player.currentPlaylistIndex

        Behavior on x {
            NumberAnimation { duration: 240; easing.type: Easing.OutCubic }
        }

        onItemActivated: (index) => {
            Player.playPlaylistItem(index);
            root.showChrome();
        }
        onRemoveRequested: (index) => Player.removePlaylistItem(index)
        onAddFilesRequested: playlistFileDialog.open()
        onAddFolderRequested: playlistFolderDialog.open()
        onClearRequested: Player.clearPlaylist()
        onCloseRequested: root.playlistVisible = false
    }

    // Keep the slider positions in sync with mpv, but never fight the user
    // while a slider is being dragged.
    Connections {
        target: Player

        function onIsPlayingChanged() {
            if (Player.isPlaying) {
                root.chromeVisible = true;
                hideTimer.restart();
            } else {
                root.chromeVisible = true;
                hideTimer.stop();
            }
        }

        function onPositionChanged() {
            if (!timeline.pressed)
                timeline.value = Player.position;
        }

        function onDurationChanged() {
            if (!timeline.pressed)
                timeline.value = Math.min(Player.position, timeline.to);
        }

        function onVolumeChanged() {
            if (!volumeSlider.pressed)
                volumeSlider.value = Player.volume;
        }

        function onPositionRestored(seconds) {
            root.showOsd(qsTr("Позиция: ") + Player.formatTime(seconds));
        }
    }

    Component.onCompleted: {
        restoreWindowGeometry();
        timeline.value = Player.position;
        volumeSlider.value = Player.volume;
        visible = true;
    }

    // ------------------------------------------------------------------
    // Window geometry persistence
    // ------------------------------------------------------------------
    onXChanged: {
        if (visibility === Window.Windowed) {
            windowedX = x;
            geometrySaveTimer.restart();
        }
    }

    onYChanged: {
        if (visibility === Window.Windowed) {
            windowedY = y;
            geometrySaveTimer.restart();
        }
    }

    onWidthChanged: {
        if (visibility === Window.Windowed) {
            windowedWidth = width;
            geometrySaveTimer.restart();
        }
        if (openMenuKind !== "")
            closeMenu();
    }

    onHeightChanged: {
        if (visibility === Window.Windowed) {
            windowedHeight = height;
            geometrySaveTimer.restart();
        }
        if (openMenuKind !== "")
            closeMenu();
    }

    onVisibilityChanged: {
        if (fullscreen) {
            playlistVisible = false;
            closeMenu();
        }
    }

    onClosing: (close) => persistGeometry();

    Timer {
        id: geometrySaveTimer
        interval: 1000
        onTriggered: root.persistGeometry()
    }

    // Small brand chip, only over actual video while the chrome is shown.
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 18
        width: brandText.implicitWidth + 22
        height: 28
        radius: 8
        color: "#66000000"
        border.width: 1
        border.color: "#1AFFFFFF"
        visible: Player.hasMedia && root.chromeVisible

        Text {
            id: brandText
            anchors.centerIn: parent
            text: "GemPlayer"
            color: "#AEB9C7"
            font.family: "Segoe UI"
            font.pixelSize: 11
            font.letterSpacing: 1.2
        }
    }

    // ------------------------------------------------------------------
    // Transient OSD message (volume, speed, seek, play/pause...)
    // ------------------------------------------------------------------
    Rectangle {
        id: osd
        z: 45
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 20
        anchors.rightMargin: 20
        width: osdText.implicitWidth + 34
        height: 38
        radius: 10
        color: "#D9101216"
        border.width: 1
        border.color: "#26FFFFFF"
        opacity: 0.0
        visible: opacity > 0

        Behavior on opacity {
            NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
        }

        Text {
            id: osdText
            anchors.centerIn: parent
            color: "#F2F5F9"
            font.family: "Segoe UI"
            font.pixelSize: 13
            font.weight: Font.Medium
        }
    }

    Timer {
        id: osdTimer
        interval: 1200
        onTriggered: osd.opacity = 0.0
    }

    // ------------------------------------------------------------------
    // Error banner
    // ------------------------------------------------------------------
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 18
        width: Math.min(root.width - 200, errorText.implicitWidth + 36)
        height: 38
        radius: 9
        color: "#D92A1B20"
        border.width: 1
        border.color: "#55FF6B6B"
        visible: Player.errorMessage.length > 0

        Text {
            id: errorText
            anchors.centerIn: parent
            width: parent.width - 24
            text: Player.errorMessage
            color: "#FFD7D9"
            font.family: "Segoe UI"
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }
    }

    // ------------------------------------------------------------------
    // Dialogs and shortcuts
    // ------------------------------------------------------------------
    FileDialog {
        id: openDialog
        title: qsTr("Открыть медиафайл")
        fileMode: FileDialog.OpenFile
        nameFilters: [
            qsTr("Видео и аудио (*.mp4 *.mkv *.webm *.avi *.mov *.m4v *.mpg *.mpeg *.ts *.m2ts *.mp3 *.flac *.wav *.ogg *.opus *.m4a *.aac *.wma)"),
            qsTr("Все файлы (*)")
        ]
        onAccepted: Player.openMedia(selectedFile)
    }

    FileDialog {
        id: subtitleDialog
        title: qsTr("Открыть файл субтитров")
        fileMode: FileDialog.OpenFile
        nameFilters: [
            qsTr("Субтитры (*.srt *.ass *.ssa *.vtt *.sub *.idx *.sup)"),
            qsTr("Все файлы (*)")
        ]
        onAccepted: {
            Player.addSubtitleFile(selectedFile);
            root.showChrome();
            root.showOsd(qsTr("Субтитры загружены"));
        }
    }

    FileDialog {
        id: playlistFileDialog
        title: qsTr("Добавить файлы в плейлист")
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            qsTr("Видео и аудио (*.mp4 *.m4v *.mkv *.webm *.avi *.mov *.mpg *.mpeg *.ts *.m2ts *.mp3 *.flac *.wav *.ogg *.opus *.m4a *.aac *.wma)"),
            qsTr("Все файлы (*)")
        ]
        onAccepted: {
            var before = Player.playlistCount;
            for (var i = 0; i < selectedFiles.length; ++i)
                Player.addToPlaylist(selectedFiles[i]);
            root.showChrome();
            if (Player.playlistCount > before) {
                root.showOsd(qsTr("Добавлено в плейлист: ")
                             + (Player.playlistCount - before));
            }
        }
    }

    FolderDialog {
        id: playlistFolderDialog
        title: qsTr("Добавить папку в плейлист")
        onAccepted: {
            var before = Player.playlistCount;
            Player.addToPlaylist(selectedFolder);
            root.showChrome();
            if (Player.playlistCount > before) {
                root.showOsd(qsTr("Добавлено в плейлист: ")
                             + (Player.playlistCount - before));
            }
        }
    }

    Shortcut {
        sequence: "Space"
        onActivated: root.togglePlayback()
    }

    Shortcut {
        sequence: "Left"
        autoRepeat: true
        onActivated: root.seekBy(-5)
    }

    Shortcut {
        sequence: "Shift+Left"
        autoRepeat: true
        onActivated: root.seekBy(-30)
    }

    Shortcut {
        sequence: "Right"
        autoRepeat: true
        onActivated: root.seekBy(5)
    }

    Shortcut {
        sequence: "Shift+Right"
        autoRepeat: true
        onActivated: root.seekBy(30)
    }

    Shortcut {
        sequence: "Up"
        autoRepeat: true
        onActivated: root.changeVolume(5)
    }

    Shortcut {
        sequence: "Down"
        autoRepeat: true
        onActivated: root.changeVolume(-5)
    }

    Shortcut {
        sequence: "M"
        onActivated: root.toggleMute()
    }

    Shortcut {
        sequence: "F"
        onActivated: root.toggleFullscreen()
    }

    Shortcut {
        sequence: "P"
        onActivated: root.togglePlaylist()
    }

    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (root.playlistVisible)
                root.playlistVisible = false;
            else if (root.openMenuKind !== "")
                root.closeMenu();
            else
                root.exitFullscreen();
        }
    }

    Shortcut {
        sequence: "."
        onActivated: root.stepFrame(true)
    }

    // Same physical keys on a Russian keyboard layout produce "ю"/"б".
    Shortcut {
        sequence: "ю"
        onActivated: root.stepFrame(true)
    }

    Shortcut {
        sequence: ","
        onActivated: root.stepFrame(false)
    }

    Shortcut {
        sequence: "б"
        onActivated: root.stepFrame(false)
    }

    Shortcut {
        sequences: [StandardKey.Open]
        onActivated: openDialog.open()
    }
}
