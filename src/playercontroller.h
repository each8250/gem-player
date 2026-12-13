#pragma once

#include "mpvcore.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QQmlEngine>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <functional>
#include <thread>

// Windows registry helper (only on Windows)
#if defined(Q_OS_WIN)
#include <QUrl>
#include <QCoreApplication>
#endif

/**
 * QML-facing playback controller.
 *
 * Ownership / threading:
 *  - PlayerController lives on the GUI thread and owns MpvCore (RAII).
 *  - A dedicated std::thread blocks in mpv_wait_event() and forwards every
 *    interesting event to the GUI thread through queued invocations, so no
 *    libmpv call ever blocks the UI.
 *  - Observed properties (pause, idle-active, media-title, ...) are the single
 *    source of truth; commands only ask mpv to change them.
 */
class PlayerController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Player)
    QML_SINGLETON
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY isPlayingChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY hasMediaChanged)
    Q_PROPERTY(QString mediaTitle READ mediaTitle NOTIFY mediaTitleChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY audioTracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY subtitleTracksChanged)
    Q_PROPERTY(int activeAudioId READ activeAudioId NOTIFY activeAudioIdChanged)
    Q_PROPERTY(int activeSubtitleId READ activeSubtitleId NOTIFY activeSubtitleIdChanged)
    Q_PROPERTY(QVariantList playlistItems READ playlistItems NOTIFY playlistChanged)
    Q_PROPERTY(int playlistCount READ playlistCount NOTIFY playlistChanged)
    Q_PROPERTY(int currentPlaylistIndex READ currentPlaylistIndex NOTIFY currentPlaylistIndexChanged)

    /** Autoplay after EOF: 5-second countdown with "Go now"/"Cancel" buttons.
     *  If cancelled or no next item, the caller should show the EOF overlay menu.
     *  Caller must connect to positionRestored for OSD updates.
     */
    Q_INVOKABLE void setEofAutoSkipEnabled(bool enabled);
    Q_INVOKABLE bool eofAutoSkipEnabled() const;

    /** Trigger the 5-second countdown at EOF. Call when playback reaches EOF. */
    Q_INVOKABLE void triggerEofCountdown();

    /** Show the EOF overlay menu with the specified items.
      *  Items format: QList<QVariantMap> with "id" and "label" keys.
      *  The selected id is returned via activated(int) signal.
     */
    Q_INVOKABLE void showEofMenu(const QVariantList &items);

    /** Video equalizer controls */
    Q_INVOKABLE void setVideoBrightness(double value);
    Q_INVOKABLE void setVideoContrast(double value);
    Q_INVOKABLE void setVideoSaturation(double value);
    Q_INVOKABLE void setVideoGamma(double value);
    Q_INVOKABLE void setHwdecMode(const QString &mode); // "auto-safe" or "no"

    /** Audio/subtitle delay control (±0.1s steps) */
    Q_INVOKABLE void setAudioDelay(double seconds);
    Q_INVOKABLE void setSubtitleDelay(double seconds);

    /** A-B repeat loop */
    Q_INVOKABLE void setAbLoopEnabled(bool enabled);
    Q_INVOKABLE bool abLoopEnabled() const;
    Q_INVOKABLE void setAbLoopPointA();
    Q_INVOKABLE void setAbLoopPointB();
    Q_INVOKABLE void clearAbLoop();

    /** Playlist repeat modes */
public:
    enum PlaylistRepeatMode {
        None = 0,
        Track = 1,
        List = 2,
    };
    Q_ENUM(PlaylistRepeatMode)
    Q_PROPERTY(PlaylistRepeatMode playlistRepeatMode READ playlistRepeatMode NOTIFY playlistRepeatModeChanged)
    int m_playlistRepeatMode = 0; // 0=None, 1=Track, 2=List
    Q_INVOKABLE PlaylistRepeatMode playlistRepeatMode() const;
    Q_INVOKABLE void setPlaylistRepeatMode(PlaylistRepeatMode mode);

    /** Screenshot functions */
    Q_INVOKABLE void takeScreenshot();
    Q_INVOKABLE QString lastScreenshotPath() const;

    // --- Windows media file association ---
    Q_INVOKABLE void associateMediaFiles(); // Register file types in HKCU\Software\Classes
    Q_INVOKABLE bool isMediaAssociated(const QString &extension) const;
    Q_INVOKABLE void disassociateMediaFiles(); // Remove registration from HKCU\Software\Classes

public:
    explicit PlayerController(QObject *parent);
    ~PlayerController() override;

    PlayerController(const PlayerController &) = delete;
    PlayerController &operator=(const PlayerController &) = delete;

    /**
     * QML singleton provider. Returns the controller owned by main(), which
     * outlives the QML engine. Ownership stays with C++.
     */
    static PlayerController *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    static void setInstance(PlayerController *instance);

    [[nodiscard]] mpv_handle *handle() const noexcept { return m_core.handle(); }

    [[nodiscard]] bool isPlaying() const noexcept { return m_hasMedia && !m_paused; }
    [[nodiscard]] bool hasMedia() const noexcept { return m_hasMedia; }
    [[nodiscard]] QString mediaTitle() const { return m_mediaTitle; }
    [[nodiscard]] QString errorMessage() const { return m_errorMessage; }
    [[nodiscard]] double position() const noexcept { return m_position; }
    [[nodiscard]] double duration() const noexcept { return m_duration; }
    [[nodiscard]] double volume() const noexcept { return m_volume; }
    [[nodiscard]] bool muted() const noexcept { return m_muted; }
    [[nodiscard]] double speed() const noexcept { return m_speed; }
    [[nodiscard]] QVariantList audioTracks() const { return m_audioTracks; }
    [[nodiscard]] QVariantList subtitleTracks() const { return m_subtitleTracks; }
    [[nodiscard]] int activeAudioId() const noexcept { return m_activeAudioId; }
    [[nodiscard]] int activeSubtitleId() const noexcept { return m_activeSubtitleId; }
    [[nodiscard]] QVariantList playlistItems() const;
    [[nodiscard]] int playlistCount() const noexcept { return static_cast<int>(m_playlist.size()); }
    [[nodiscard]] int currentPlaylistIndex() const noexcept { return m_currentIndex; }

    Q_INVOKABLE void loadFile(const QUrl &url);
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();

    Q_INVOKABLE void seekAbsolute(double seconds);
    Q_INVOKABLE void seekRelative(double seconds);
    Q_INVOKABLE void setVolume(double value);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void setSpeed(double value);
    Q_INVOKABLE void stepFrame(bool forward);

    /// Track selection. -1 disables audio / hides subtitles.
    Q_INVOKABLE void setAudioTrack(int id);
    Q_INVOKABLE void setSubtitleTrack(int id);
    Q_INVOKABLE void addSubtitleFile(const QUrl &url);

    /// Opens a file or scans a folder and appends the result to the playlist.
    Q_INVOKABLE void openMedia(const QUrl &url);
    Q_INVOKABLE void addToPlaylist(const QUrl &url);
    Q_INVOKABLE void playPlaylistItem(int index);
    Q_INVOKABLE void playNext();
    Q_INVOKABLE void playPrevious();
    Q_INVOKABLE void removePlaylistItem(int index);
    Q_INVOKABLE void clearPlaylist();

    /// Persistent window geometry (QSettings).
    Q_INVOKABLE void saveWindowGeometry(int x, int y, int width, int height, bool maximized);
    Q_INVOKABLE QVariantMap windowGeometry() const;

    /// Formats a number of seconds as "MM:SS" or "HH:MM:SS".
    Q_INVOKABLE QString formatTime(double seconds) const;

    /**
     * Called (queued) by the video renderer once mpv's render context has been
     * created on the scene graph thread. Files loaded earlier are queued until
     * the renderer is ready; otherwise mpv would try to open "vo=libmpv"
     * without a context and fail.
     */
    void setRenderContextReady(bool ready);

    /**
     * Thread-safe. Called from the mpv render update callback (render thread)
     * to schedule a scene-graph update on the GUI thread.
     */
    void requestVideoUpdate();

    /**
     * Must be called on the GUI thread. Used by the video renderer to surface
     * initialization failures in QML.
     */
    void reportRenderError(const QString &message);

signals:
    void isPlayingChanged();
    void hasMediaChanged();
    void mediaTitleChanged();
    void errorMessageChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void audioTracksChanged();
    void subtitleTracksChanged();
    void activeAudioIdChanged();
    void activeSubtitleIdChanged();
    void playlistChanged();
    void currentPlaylistIndexChanged();
    void positionRestored(double seconds);
    void videoUpdateRequested();

    // --- EOF auto-skip / countdown ---
    void eofCountdownStarted();
    void eofCountdownCancelled();
    void eofMenuShown();

    // --- A-B repeat loop ---
    void abLoopEnabledChanged();
    void abLoopPointsCleared();

    // --- Playlist repeat mode ---
    void playlistRepeatModeChanged();

    // --- Screenshot ---
    void screenshotTaken(const QString &path);

private:
    void eventLoop();
    void handleEvent(const mpv_event &event);
    void queueStateUpdate(const std::function<void()> &update);
    void startPlayback(const QString &path);
    void playPath(const QString &path);
    void refreshTracks();
    void resetPlaybackState();
    void playIndex(int index);
    void finishPlayback(bool eof, int error);
    void setPause(bool paused);
    void applyPaused(bool paused);
    void setHasMedia(bool hasMedia);
    void setMediaTitle(const QString &title);
    void setErrorMessage(const QString &message);
    void applyPosition(double position);
    void applyDuration(double duration);
    void applyVolume(double volume);
    void applyMuted(bool muted);
    void applySpeed(double speed);
    void applyTrackState(const QVariantList &audio, const QVariantList &subtitles);
    void applyActiveAudio(int id);
    void applyActiveSubtitle(int id);
    void setCurrentIndex(int index);

    [[nodiscard]] QStringList mediaFilesInDirectory(const QString &path) const;
    int appendPlaylistPath(const QString &path);
    [[nodiscard]] int indexOfPath(const QString &path) const;
    void savePositionNow();
    void maybeRestorePosition();
    [[nodiscard]] double savedPosition(const QString &path) const;
    void loadSettings();
    void flushSettings();
    [[nodiscard]] static QString positionKey(const QString &path);

    MpvCore m_core;
    QSettings m_settings;
    QTimer m_settingsTimer;
    QElapsedTimer m_positionSaveClock;
    std::thread m_eventThread;
    std::atomic_bool m_running{false};

    bool m_hasMedia = false;
    bool m_paused = true;
    bool m_renderReady = false;
    QString m_pendingPlayPath;
    QString m_mediaTitle;
    QString m_errorMessage;
    double m_position = 0.0;
    double m_duration = 0.0;
    double m_volume = 100.0;
    bool m_muted = false;
    double m_speed = 1.0;
    QVariantList m_audioTracks;
    QVariantList m_subtitleTracks;
    int m_activeAudioId = -1;
    int m_activeSubtitleId = -1;
    QStringList m_playlist;
    int m_currentIndex = -1;
    QString m_currentPath;
    double m_pendingRestore = 0.0;

    // --- EOF auto-skip / countdown ---
    bool m_eofAutoSkip = false;
    bool m_eofCountdownActive = false;
    double m_eofCountdownRemaining = 5.0;
    QTimer m_eofCountdownTimer;

    // --- EOF overlay menu ---
    QVariantList m_eofMenuItems;
    bool m_eofMenuActive = false;

    // --- EOF countdown methods ---
    void cancelEofCountdown();
    void maybeStartEofCountdown();

    // --- Video equalizer ---
    // Brightness/contrast/saturation/gamma/hwdec are set via mpv properties;
    // no extra C++ state needed beyond what mpv tracks.

    // --- Audio/subtitle delay ---
    // mpv properties "audio-delay" and "sub-delay" are observed/managed by caller.

    // --- A-B repeat loop ---
    bool m_abLoopEnabled = false;
    // Points stored in QSettings under "ab/pointA" / "ab/pointB"

    // --- Screenshot ---
    QString m_lastScreenshotPath;

    // --- Windows media file association ---
#if defined(Q_OS_WIN)
    bool m_mediaAssociated = false;
    QStringList m_associatedExtensions;
#endif

    // --- Replay / advanced ---
    // (additional helpers as needed)

    static PlayerController *s_instance;
};
