#include "playercontroller.h"

#include "mpvcore.h"

#include <QByteArray>
#include <QCoreApplication>
#include <string>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJSEngine>
#include <QMetaObject>
#include <QStandardPaths>
#include <QTime>

#include <mpv/client.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

// ---------------------------------------------------------------------------
// Windows registry helper (wide versions) - global static functions
// ---------------------------------------------------------------------------

#if defined(Q_OS_WIN)
static bool registryWriteStringW(HKEY hKey, const QString &subKey, const QString &valueName, const QString &value)
{
    const std::wstring subKeyW = subKey.toStdWString();
    const std::wstring valueNameW = valueName.toStdWString();
    const std::wstring valueW = value.toStdWString();
    HKEY hSubKey;
    LONG result = RegCreateKeyExW(hKey, subKeyW.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &hSubKey, nullptr);
    if (result != ERROR_SUCCESS) return false;
    result = RegSetValueExW(hSubKey, valueNameW.c_str(), 0, REG_SZ,
                            reinterpret_cast<const BYTE *>(valueW.c_str()),
                            static_cast<DWORD>((valueW.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hSubKey);
    return result == ERROR_SUCCESS;
}

// RegDeleteTreeW removes the key together with any subkeys, unlike
// RegDeleteKeyA which fails on keys that still have children.
static bool registryDeleteKeyW(HKEY hKey, const QString &subKey)
{
    const std::wstring subKeyW = subKey.toStdWString();
    LONG result = RegDeleteTreeW(hKey, subKeyW.c_str());
    return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
}
#endif

// ---------------------------------------------------------------------------
// Small libmpv / path helpers shared by the controller and its event thread.
// All mpv_* accessors below are thread-safe and return copies, so they may be
// used both on the GUI thread and on the event thread.
// ---------------------------------------------------------------------------

namespace {

QString localPathFromUrl(const QUrl &url)
{
    if (url.isLocalFile())
        return QDir::fromNativeSeparators(url.toLocalFile());
    return url.toString();
}

QString getStringProperty(mpv_handle *handle, const char *name)
{
    char *value = nullptr;
    if (mpv_get_property(handle, name, MPV_FORMAT_STRING, &value) < 0 || !value)
        return QString();
    const QString result = QString::fromUtf8(value);
    mpv_free(value);
    return result;
}

double getDoubleProperty(mpv_handle *handle, const char *name, double fallback)
{
    double value = fallback;
    if (mpv_get_property(handle, name, MPV_FORMAT_DOUBLE, &value) < 0)
        return fallback;
    return value;
}

bool getFlagProperty(mpv_handle *handle, const char *name, bool fallback)
{
    int value = fallback ? 1 : 0;
    if (mpv_get_property(handle, name, MPV_FORMAT_FLAG, &value) < 0)
        return fallback;
    return value != 0;
}

mpv_node *nodeMapValue(mpv_node *map, const char *key)
{
    if (!map || map->format != MPV_FORMAT_NODE_MAP || !map->u.list || !map->u.list->keys)
        return nullptr;
    mpv_node_list *const list = map->u.list;
    for (int i = 0; i < list->num; ++i) {
        if (qstrcmp(list->keys[i], key) == 0)
            return &list->values[i];
    }
    return nullptr;
}

QString nodeMapString(mpv_node *map, const char *key)
{
    const mpv_node *const value = nodeMapValue(map, key);
    if (value && value->format == MPV_FORMAT_STRING && value->u.string)
        return QString::fromUtf8(value->u.string);
    return QString();
}

qint64 nodeMapInt(mpv_node *map, const char *key, qint64 fallback)
{
    const mpv_node *const value = nodeMapValue(map, key);
    if (value && value->format == MPV_FORMAT_INT64)
        return value->u.int64;
    return fallback;
}

bool nodeMapFlag(mpv_node *map, const char *key)
{
    const mpv_node *const value = nodeMapValue(map, key);
    return value && value->format == MPV_FORMAT_FLAG && value->u.flag != 0;
}

bool isMediaFileSuffix(const QString &suffix)
{
    static const QStringList extensions = {
        QStringLiteral("mp4"),  QStringLiteral("m4v"),  QStringLiteral("mkv"),
        QStringLiteral("webm"), QStringLiteral("avi"),  QStringLiteral("mov"),
        QStringLiteral("mpg"),  QStringLiteral("mpeg"), QStringLiteral("ts"),
        QStringLiteral("m2ts"), QStringLiteral("mp3"),  QStringLiteral("flac"),
        QStringLiteral("wav"),  QStringLiteral("ogg"),  QStringLiteral("opus"),
        QStringLiteral("m4a"),  QStringLiteral("aac"),  QStringLiteral("wma"),
    };
    return extensions.contains(suffix.toLower());
}

} // namespace

// ---------------------------------------------------------------------------
// EOF auto-skip / countdown
// ---------------------------------------------------------------------------

void PlayerController::setEofAutoSkipEnabled(bool enabled)
{
    m_eofAutoSkip = enabled;
}

bool PlayerController::eofAutoSkipEnabled() const
{
    return m_eofAutoSkip;
}

void PlayerController::triggerEofCountdown()
{
    if (m_eofCountdownActive) return;

    m_eofCountdownActive = true;
    m_eofCountdownRemaining = 5.0;
    m_eofCountdownTimer.start(1000); // 1-second interval

    emit eofCountdownStarted();
}

void PlayerController::cancelEofCountdown()
{
    m_eofCountdownActive = false;
    m_eofCountdownRemaining = 5.0;
    m_eofCountdownTimer.stop();

    emit eofCountdownCancelled();
}

void PlayerController::showEofMenu(const QVariantList &items)
{
    m_eofMenuItems = items;
    m_eofMenuActive = true;
    emit eofMenuShown();
}

void PlayerController::maybeStartEofCountdown()
{
    if (!m_eofAutoSkip || m_playlist.isEmpty() || m_currentIndex + 1 >= m_playlist.size()) {
        // No next item – show menu instead
        cancelEofCountdown();
        QVariantList menuItems;
        menuItems << QVariantMap{{"id", "repeat"}, {"label", tr("Повторить")}}
                  << QVariantMap{{"id", "playlist"}, {"label", tr("Открыть плейлист")}}
                  << QVariantMap{{"id", "next"}, {"label", tr("Открыть следующий")}}
                  << QVariantMap{{"id", "file"}, {"label", tr("Открыть файл")}};
        showEofMenu(menuItems);
        return;
    }

    // There is a next item – start the 5s countdown
    triggerEofCountdown();
}

// ---------------------------------------------------------------------------
// Video equalizer controls
// ---------------------------------------------------------------------------

void PlayerController::setVideoBrightness(double value)
{
    mpv_set_property(m_core.handle(), "brightness", MPV_FORMAT_DOUBLE, &value);
}

void PlayerController::setVideoContrast(double value)
{
    mpv_set_property(m_core.handle(), "contrast", MPV_FORMAT_DOUBLE, &value);
}

void PlayerController::setVideoSaturation(double value)
{
    mpv_set_property(m_core.handle(), "saturation", MPV_FORMAT_DOUBLE, &value);
}

void PlayerController::setVideoGamma(double value)
{
    mpv_set_property(m_core.handle(), "gamma", MPV_FORMAT_DOUBLE, &value);
}

void PlayerController::setHwdecMode(const QString &mode)
{
    QByteArray modeBA = mode.toUtf8();
    if (modeBA.isEmpty()) return;
    char* raw = modeBA.data();
    mpv_set_property(m_core.handle(), "hwdec", MPV_FORMAT_STRING, &raw);
}

// ---------------------------------------------------------------------------
// Audio/subtitle delay control (±0.1s step)
// ---------------------------------------------------------------------------

void PlayerController::setAudioDelay(double seconds)
{
    // Clamp to reasonable range and round to 0.1s step
    double clamped = qBound(-60.0, seconds, 60.0);
    clamped = qRound(clamped * 10.0) / 10.0;
    mpv_set_property(m_core.handle(), "audio-delay", MPV_FORMAT_DOUBLE, &clamped);
}

void PlayerController::setSubtitleDelay(double seconds)
{
    // Clamp to reasonable range and round to 0.1s step
    double clamped = qBound(-60.0, seconds, 60.0);
    clamped = qRound(clamped * 10.0) / 10.0;
    mpv_set_property(m_core.handle(), "sub-delay", MPV_FORMAT_DOUBLE, &clamped);
}

// ---------------------------------------------------------------------------
// A-B repeat loop
// ---------------------------------------------------------------------------

void PlayerController::setAbLoopEnabled(bool enabled)
{
    m_abLoopEnabled = enabled;
    int val = enabled ? 1 : 0;
    mpv_set_property(m_core.handle(), "ab-loop", MPV_FORMAT_INT64, &val);
    emit abLoopEnabledChanged();
}

bool PlayerController::abLoopEnabled() const
{
    return m_abLoopEnabled;
}

void PlayerController::setAbLoopPointA()
{
    // Set point A at current position
    double pos = position();
    mpv_set_property(m_core.handle(), "ab-loop-a", MPV_FORMAT_DOUBLE, &pos);
}

void PlayerController::setAbLoopPointB()
{
    // Set point B at current position
    double pos = position();
    mpv_set_property(m_core.handle(), "ab-loop-b", MPV_FORMAT_DOUBLE, &pos);
}

void PlayerController::clearAbLoop()
{
    m_abLoopEnabled = false;
    int val = 0;
    mpv_set_property(m_core.handle(), "ab-loop", MPV_FORMAT_INT64, &val);
    emit abLoopEnabledChanged();
    emit abLoopPointsCleared();
}

// ---------------------------------------------------------------------------
// Playlist repeat modes
// ---------------------------------------------------------------------------

void PlayerController::setPlaylistRepeatMode(PlaylistRepeatMode mode)
{
    m_playlistRepeatMode = static_cast<int>(mode);
    emit playlistRepeatModeChanged();
}

PlayerController::PlaylistRepeatMode PlayerController::playlistRepeatMode() const
{
    return static_cast<PlaylistRepeatMode>(m_playlistRepeatMode);
}

// ---------------------------------------------------------------------------
// Screenshot functions
// ---------------------------------------------------------------------------

void PlayerController::takeScreenshot()
{
    // Take screenshot using mpv's screenshot-to-file command.
    // The command requires a filename argument; write it into the temp dir
    // with a timestamp so successive shots do not overwrite each other.
    const QString path = QStringLiteral("%1/gemplayer-%2.png")
        .arg(QDir::tempPath())
        .arg(QTime::currentTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));

    const char *args[] = { "screenshot-to-file", path.toUtf8().constData(), nullptr };
    const int rc = mpv_command(m_core.handle(), args);

    if (rc == 0) {
        m_lastScreenshotPath = path;
        emit screenshotTaken(path);
    } else {
        setErrorMessage(QStringLiteral("Screenshot failed (mpv error %1)").arg(rc));
    }
}

QString PlayerController::lastScreenshotPath() const
{
    return m_lastScreenshotPath;
}

// ---------------------------------------------------------------------------
// Windows media file association
// ---------------------------------------------------------------------------

void PlayerController::associateMediaFiles()
{
#if defined(Q_OS_WIN)
    if (m_mediaAssociated) return;

    // Extensions to associate with gem-player
    const QStringList extensions = {
        ".mp4", ".mkv", ".avi", ".mov", ".webm", ".m4v",
        ".mp3", ".flac", ".ogg", ".wav"
    };

    QString appPath = QCoreApplication::applicationFilePath();

    for (const QString &ext : extensions) {
        // HKCU\Software\Classes\<ext>\shell\open\command is the per-user
        // "open with" command; DefaultIcon points at our executable icon.
        const QString shellKey = QStringLiteral("Software\\Classes\\%1\\shell\\open\\command").arg(ext);
        const QString iconKey = QStringLiteral("Software\\Classes\\%1\\DefaultIcon").arg(ext);
        QString command = QString("\"%1\" \"%%1\"").arg(appPath);

        if (!registryWriteStringW(HKEY_CURRENT_USER, shellKey, QString(), command))
            continue;
        registryWriteStringW(HKEY_CURRENT_USER, iconKey, QString(), appPath);

        m_associatedExtensions.append(ext);
    }

    m_mediaAssociated = true;
#endif
}

bool PlayerController::isMediaAssociated(const QString &extension) const
{
#if defined(Q_OS_WIN)
    QString normalized = extension.trimmed();
    if (!normalized.startsWith(QLatin1Char('.')))
        normalized.prepend(QLatin1Char('.'));
    return m_associatedExtensions.contains(normalized, Qt::CaseInsensitive);
#else
    Q_UNUSED(extension);
    return false;
#endif
}

void PlayerController::disassociateMediaFiles()
{
#if defined(Q_OS_WIN)
    if (!m_mediaAssociated) return;

    const QStringList extensions = {
        ".mp4", ".mkv", ".avi", ".mov", ".webm", ".m4v",
        ".mp3", ".flac", ".ogg", ".wav"
    };

    for (const QString &ext : extensions) {
        // Remove only the keys we created; entries belonging to other
        // applications under Software\Classes\<ext> must stay untouched.
        registryDeleteKeyW(HKEY_CURRENT_USER, QStringLiteral("Software\\Classes\\%1\\shell\\open\\command").arg(ext));
        registryDeleteKeyW(HKEY_CURRENT_USER, QStringLiteral("Software\\Classes\\%1\\DefaultIcon").arg(ext));
    }

    m_associatedExtensions.clear();
    m_mediaAssociated = false;
#endif
}

// ---------------------------------------------------------------------------
// Helper: format time
// ---------------------------------------------------------------------------

QString PlayerController::formatTime(double seconds) const
{
    if (seconds < 0) seconds = 0;
    int totalSec = static_cast<int>(seconds);
    int hours = totalSec / 3600;
    int minutes = (totalSec % 3600) / 60;
    int secs = totalSec % 60;
    
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    } else {
        return QStringLiteral("%1:%2")
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
}

// ---------------------------------------------------------------------------
// EOF event handler
// ---------------------------------------------------------------------------

void PlayerController::finishPlayback(bool eof, int error)
{
    Q_UNUSED(error);
    if (eof && m_eofAutoSkip && !m_eofCountdownActive) {
        // EOF reached with auto-skip enabled – start countdown
        maybeStartEofCountdown();
    } else {
        // Normal EOF or error – reset countdown and show menu if needed
        cancelEofCountdown();
        // Show EOF menu if there's a next item or always show
        if (!m_playlist.isEmpty() && m_currentIndex + 1 < m_playlist.size()) {
            QVariantList items;
            items << QVariantMap{{"id", "next"}, {"label", tr("Открыть следующий")}}
                  << QVariantMap{{"id", "repeat"}, {"label", tr("Повторить")}};
            showEofMenu(items);
        }
    }
}

// ---------------------------------------------------------------------------
// Track selection helpers
// ---------------------------------------------------------------------------

void PlayerController::setAudioTrack(int id)
{
    if (id < 0) {
        mpv_set_property_string(m_core.handle(), "aid", "no");
        m_activeAudioId = -1;
        emit activeAudioIdChanged();
        return;
    }
    int64_t idVal = id;
    mpv_set_property(m_core.handle(), "aid", MPV_FORMAT_INT64, &idVal);
    m_activeAudioId = id;
    emit activeAudioIdChanged();
}

void PlayerController::setSubtitleTrack(int id)
{
    if (id < 0) {
        mpv_set_property_string(m_core.handle(), "sid", "no");
        m_activeSubtitleId = -1;
        emit activeSubtitleIdChanged();
        return;
    }
    int64_t idVal = id;
    mpv_set_property(m_core.handle(), "sid", MPV_FORMAT_INT64, &idVal);
    m_activeSubtitleId = id;
    emit activeSubtitleIdChanged();
}

void PlayerController::addSubtitleFile(const QUrl &url)
{
    const QByteArray path = QDir::toNativeSeparators(localPathFromUrl(url)).toUtf8();
    const char *args[] = {"sub-add", path.constData(), "select", nullptr};
    mpv_command(m_core.handle(), args);
}

// ---------------------------------------------------------------------------
// Playlist operations
// ---------------------------------------------------------------------------

void PlayerController::openMedia(const QUrl &url)
{
    // Clear playlist and load new file
    clearPlaylist();
    addToPlaylist(url);
    playIndex(0);
}

void PlayerController::loadFile(const QUrl &url)
{
    openMedia(url);
}

void PlayerController::togglePlayPause()
{
    if (m_hasMedia && !m_paused) {
        pause();
    } else {
        play();
    }
}

void PlayerController::play()
{
    if (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_playlist.size())) {
        int paused = 0;
        mpv_set_property(m_core.handle(), "pause", MPV_FORMAT_FLAG, &paused);
    }
}

void PlayerController::pause()
{
    int paused = 1;
    mpv_set_property(m_core.handle(), "pause", MPV_FORMAT_FLAG, &paused);
    setPause(true);
}

void PlayerController::stepFrame(bool forward)
{
    const char *args[] = {forward ? "frame-step" : "frame-back-step", nullptr};
    mpv_command(m_core.handle(), args);
}

void PlayerController::setRenderContextReady(bool ready)
{
    m_renderReady = ready;
    if (ready && !m_pendingPlayPath.isEmpty())
        startPlayback(m_pendingPlayPath);
}

void PlayerController::requestVideoUpdate()
{
    Q_EMIT videoUpdateRequested();
}

// ---------------------------------------------------------------------------
// Static member definition for QML singleton pattern
// ---------------------------------------------------------------------------

PlayerController *PlayerController::s_instance = nullptr;

PlayerController::PlayerController(QObject *parent)
    : QObject(parent)
    , m_hasMedia(false)
    , m_paused(true)
    , m_renderReady(false)
    , m_activeAudioId(-1)
    , m_activeSubtitleId(-1)
    , m_currentIndex(-1)
{
    // QSettings needs organization / application name to locate the registry / INI file.
    // The names are already set in main() before this controller is created,
    // but we initialise here so the controller can be used stand‑alone as well.

    if (!m_core.isValid()) {
        m_errorMessage = QString::fromStdString(m_core.creationError());
        qCritical().noquote() << "libmpv initialisation failed:" << m_errorMessage;
        return;
    }

    // Load previously saved settings (volume, mute, speed, playlist, position).
    loadSettings();

    // Observe the properties the UI is bound to. Events are delivered on the
    // dedicated event thread below and marshalled to the GUI thread.
    mpv_handle *const handle = m_core.handle();
    mpv_observe_property(handle, 1, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(handle, 2, "media-title", MPV_FORMAT_STRING);
    mpv_observe_property(handle, 3, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(handle, 4, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(handle, 5, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(handle, 6, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(handle, 7, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(handle, 8, "aid", MPV_FORMAT_INT64);
    mpv_observe_property(handle, 9, "sid", MPV_FORMAT_INT64);
    mpv_observe_property(handle, 10, "track-list", MPV_FORMAT_NODE);

    // Surface libmpv/ffmpeg warnings and errors through the Qt message
    // handler (and therefore gem-player.log).
    mpv_request_log_messages(handle, "warn");

    m_running.store(true, std::memory_order_release);
    m_eventThread = std::thread(&PlayerController::eventLoop, this);
}

PlayerController::~PlayerController()
{
    // Save settings before shutting down the event thread.
    flushSettings();

    m_running.store(false, std::memory_order_release);
    if (m_core.isValid())
        mpv_wakeup(m_core.handle());
    if (m_eventThread.joinable())
        m_eventThread.join();
}

// ---------------------------------------------------------------------------
// libmpv event thread
// ---------------------------------------------------------------------------

void PlayerController::eventLoop()
{
    mpv_handle *const handle = m_core.handle();
    if (!handle)
        return;

    while (m_running.load(std::memory_order_acquire)) {
        mpv_event *const event = mpv_wait_event(handle, 0.1);
        if (!event)
            break;
        if (event->event_id == MPV_EVENT_NONE)
            continue;
        if (event->event_id == MPV_EVENT_SHUTDOWN)
            break;
        handleEvent(*event);
    }
}

void PlayerController::handleEvent(const mpv_event &event)
{
    mpv_handle *const handle = m_core.handle();
    if (!handle)
        return;

    switch (event.event_id) {
    case MPV_EVENT_PROPERTY_CHANGE: {
        const auto *const property =
            static_cast<const mpv_event_property *>(event.data);
        if (!property || !property->name || !property->data)
            return;

        if (qstrcmp(property->name, "pause") == 0
            && property->format == MPV_FORMAT_FLAG) {
            const bool paused = *static_cast<const int *>(property->data) != 0;
            queueStateUpdate([this, paused] { applyPaused(paused); });
        } else if (qstrcmp(property->name, "time-pos") == 0
                   && property->format == MPV_FORMAT_DOUBLE) {
            const double position = *static_cast<const double *>(property->data);
            queueStateUpdate([this, position] { applyPosition(position); });
        } else if (qstrcmp(property->name, "duration") == 0
                   && property->format == MPV_FORMAT_DOUBLE) {
            const double duration = *static_cast<const double *>(property->data);
            queueStateUpdate([this, duration] { applyDuration(duration); });
        } else if (qstrcmp(property->name, "volume") == 0
                   && property->format == MPV_FORMAT_DOUBLE) {
            const double volume = *static_cast<const double *>(property->data);
            queueStateUpdate([this, volume] { applyVolume(volume); });
        } else if (qstrcmp(property->name, "speed") == 0
                   && property->format == MPV_FORMAT_DOUBLE) {
            const double speed = *static_cast<const double *>(property->data);
            queueStateUpdate([this, speed] { applySpeed(speed); });
        } else if (qstrcmp(property->name, "mute") == 0
                   && property->format == MPV_FORMAT_FLAG) {
            const bool muted = *static_cast<const int *>(property->data) != 0;
            queueStateUpdate([this, muted] { applyMuted(muted); });
        } else if (qstrcmp(property->name, "media-title") == 0
                   && property->format == MPV_FORMAT_STRING) {
            const char *const raw = *static_cast<char *const *>(property->data);
            const QString title = raw ? QString::fromUtf8(raw) : QString();
            queueStateUpdate([this, title] { setMediaTitle(title); });
        } else if (qstrcmp(property->name, "aid") == 0
                   && property->format == MPV_FORMAT_INT64) {
            const int id = static_cast<int>(
                *static_cast<const int64_t *>(property->data));
            queueStateUpdate([this, id] { applyActiveAudio(id); });
        } else if (qstrcmp(property->name, "sid") == 0
                   && property->format == MPV_FORMAT_INT64) {
            const int id = static_cast<int>(
                *static_cast<const int64_t *>(property->data));
            queueStateUpdate([this, id] { applyActiveSubtitle(id); });
        } else if (qstrcmp(property->name, "track-list") == 0) {
            refreshTracks();
        }
        break;
    }
    case MPV_EVENT_FILE_LOADED: {
        const QString title = getStringProperty(handle, "media-title");
        const QString filename = getStringProperty(handle, "filename");
        const double duration = getDoubleProperty(handle, "duration", 0.0);
        const double volume = getDoubleProperty(handle, "volume", 100.0);
        const double speed = getDoubleProperty(handle, "speed", 1.0);
        const bool paused = getFlagProperty(handle, "pause", false);

        queueStateUpdate([this, title, filename, duration, volume, speed, paused] {
            setHasMedia(true);
            setErrorMessage(QString());
            setMediaTitle(title.isEmpty() ? filename : title);
            applyDuration(duration);
            applyPosition(0.0);
            applyVolume(volume);
            applySpeed(speed);
            applyPaused(paused);
        });
        refreshTracks();
        break;
    }
    case MPV_EVENT_END_FILE: {
        const auto *const end =
            static_cast<const mpv_event_end_file *>(event.data);
        const int reason = end ? end->reason : MPV_END_FILE_REASON_QUIT;
        const int error = end ? end->error : 0;

        if (reason == MPV_END_FILE_REASON_ERROR) {
            const QString message =
                error < 0 ? QString::fromUtf8(mpv_error_string(error))
                          : tr("Не удалось воспроизвести файл");
            queueStateUpdate([this, message] {
                resetPlaybackState();
                setErrorMessage(message);
                qWarning().noquote() << "libmpv: playback error:" << message;
            });
        } else if (reason == MPV_END_FILE_REASON_EOF) {
            queueStateUpdate([this] { resetPlaybackState(); });
        }
        // STOP / QUIT / REDIRECT are part of a normal file switch and are
        // followed by FILE_LOADED for the next item, so keep the state.
        break;
    }
    case MPV_EVENT_LOG_MESSAGE: {
        const auto *const message =
            static_cast<const mpv_event_log_message *>(event.data);
        if (!message || !message->text)
            break;
        const QString prefix =
            message->prefix ? QString::fromUtf8(message->prefix) : QString();
        const QString level =
            message->level ? QString::fromUtf8(message->level) : QString();
        const QString text = QString::fromUtf8(message->text).trimmed();
        queueStateUpdate([prefix, level, text] {
            qWarning().noquote() << QStringLiteral("libmpv[%1] %2: %3")
                                        .arg(prefix, level, text);
        });
        break;
    }
    default:
        break;
    }
}

void PlayerController::queueStateUpdate(const std::function<void()> &update)
{
    QMetaObject::invokeMethod(this, update, Qt::QueuedConnection);
}

void PlayerController::refreshTracks()
{
    mpv_handle *const handle = m_core.handle();
    if (!handle)
        return;

    QVariantList audioTracks;
    QVariantList subtitleTracks;

    mpv_node node{};
    if (mpv_get_property(handle, "track-list", MPV_FORMAT_NODE, &node) >= 0) {
        if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
            for (int i = 0; i < node.u.list->num; ++i) {
                mpv_node *const entry = &node.u.list->values[i];
                if (!entry || entry->format != MPV_FORMAT_NODE_MAP)
                    continue;

                const QString type = nodeMapString(entry, "type");
                if (type != QLatin1String("audio")
                    && type != QLatin1String("sub"))
                    continue;

                const int id = static_cast<int>(nodeMapInt(entry, "id", -1));
                if (id < 0)
                    continue;

                QString label = nodeMapString(entry, "title");
                const QString language = nodeMapString(entry, "lang");
                if (label.isEmpty())
                    label = language;
                if (label.isEmpty())
                    label = QString::number(id);
                else if (!language.isEmpty() && !label.contains(language))
                    label += QStringLiteral(" [%1]").arg(language);

                QVariantMap track;
                track.insert(QStringLiteral("id"), id);
                track.insert(QStringLiteral("label"), label);
                track.insert(QStringLiteral("lang"), language);
                track.insert(QStringLiteral("external"), nodeMapFlag(entry, "external"));

                if (type == QLatin1String("audio"))
                    audioTracks.append(track);
                else
                    subtitleTracks.append(track);
            }
        }
        mpv_free_node_contents(&node);
    }

    int64_t audioId = -1;
    if (mpv_get_property(handle, "aid", MPV_FORMAT_INT64, &audioId) < 0)
        audioId = -1;
    int64_t subtitleId = -1;
    if (mpv_get_property(handle, "sid", MPV_FORMAT_INT64, &subtitleId) < 0)
        subtitleId = -1;

    queueStateUpdate([this, audioTracks, subtitleTracks, audioId, subtitleId] {
        applyTrackState(audioTracks, subtitleTracks);
        applyActiveAudio(static_cast<int>(audioId));
        applyActiveSubtitle(static_cast<int>(subtitleId));
    });
}

// ---------------------------------------------------------------------------
// Playback entry points
// ---------------------------------------------------------------------------

void PlayerController::playPath(const QString &path)
{
    if (path.isEmpty())
        return;
    if (!m_renderReady) {
        // The video render context does not exist yet. Loading "vo=libmpv"
        // before it is ready would make mpv fail immediately, so defer.
        m_pendingPlayPath = path;
        return;
    }
    startPlayback(path);
}

void PlayerController::startPlayback(const QString &path)
{
    // `path` may alias m_pendingPlayPath; keep a copy before clearing it.
    const QString filePath = path;
    m_pendingPlayPath.clear();
    if (!m_core.isValid() || filePath.isEmpty())
        return;

    m_currentPath = filePath;

    int paused = 0;
    mpv_set_property(m_core.handle(), "pause", MPV_FORMAT_FLAG, &paused);

    const QByteArray file = QDir::toNativeSeparators(filePath).toUtf8();
    const char *args[] = {"loadfile", file.constData(), "replace", nullptr};
    const int rc = mpv_command(m_core.handle(), args);
    if (rc < 0) {
        const QString message = tr("Не удалось открыть файл: %1")
                                    .arg(QString::fromUtf8(mpv_error_string(rc)));
        setErrorMessage(message);
        qWarning().noquote() << message;
    }
}

// ---------------------------------------------------------------------------
// State application (always called on the GUI thread)
// ---------------------------------------------------------------------------

void PlayerController::resetPlaybackState()
{
    setHasMedia(false);
    applyPaused(true);
    applyPosition(0.0);
    applyDuration(0.0);
    applyTrackState(QVariantList(), QVariantList());
    applyActiveAudio(-1);
    applyActiveSubtitle(-1);
}

void PlayerController::setHasMedia(bool hasMedia)
{
    if (m_hasMedia == hasMedia)
        return;
    m_hasMedia = hasMedia;
    emit hasMediaChanged();
    emit isPlayingChanged();
}

void PlayerController::setMediaTitle(const QString &title)
{
    if (m_mediaTitle == title)
        return;
    m_mediaTitle = title;
    emit mediaTitleChanged();
}

void PlayerController::setErrorMessage(const QString &message)
{
    if (m_errorMessage == message)
        return;
    m_errorMessage = message;
    emit errorMessageChanged();
}

void PlayerController::setPause(bool paused)
{
    if (m_paused == paused)
        return;
    m_paused = paused;
    emit isPlayingChanged();
}

void PlayerController::applyPaused(bool paused)
{
    setPause(paused);
}

void PlayerController::applyPosition(double position)
{
    position = qMax(0.0, position);
    if (qAbs(m_position - position) < 0.0005)
        return;
    m_position = position;
    emit positionChanged();
}

void PlayerController::applyDuration(double duration)
{
    duration = qMax(0.0, duration);
    if (qAbs(m_duration - duration) < 0.0005)
        return;
    m_duration = duration;
    emit durationChanged();
}

void PlayerController::applyVolume(double volume)
{
    volume = qBound(0.0, volume, 100.0);
    if (qAbs(m_volume - volume) < 0.0005)
        return;
    m_volume = volume;
    emit volumeChanged();
}

void PlayerController::applyMuted(bool muted)
{
    if (m_muted == muted)
        return;
    m_muted = muted;
    emit mutedChanged();
}

void PlayerController::applySpeed(double speed)
{
    speed = qBound(0.1, speed, 64.0);
    if (qAbs(m_speed - speed) < 0.0005)
        return;
    m_speed = speed;
    emit speedChanged();
}

void PlayerController::applyTrackState(const QVariantList &audio,
                                       const QVariantList &subtitles)
{
    if (m_audioTracks == audio && m_subtitleTracks == subtitles)
        return;
    m_audioTracks = audio;
    m_subtitleTracks = subtitles;
    emit audioTracksChanged();
    emit subtitleTracksChanged();
}

void PlayerController::applyActiveAudio(int id)
{
    if (m_activeAudioId == id)
        return;
    m_activeAudioId = id;
    emit activeAudioIdChanged();
}

void PlayerController::applyActiveSubtitle(int id)
{
    if (m_activeSubtitleId == id)
        return;
    m_activeSubtitleId = id;
    emit activeSubtitleIdChanged();
}

void PlayerController::setCurrentIndex(int index)
{
    if (m_currentIndex == index)
        return;
    m_currentIndex = index;
    emit currentPlaylistIndexChanged();
}


void PlayerController::loadSettings()
{
    // Volume: 0..100, default 100
    double vol = m_settings.value("volume/value", 100.0).toDouble();
    vol = qBound(0.0, vol, 100.0);
    setVolume(vol);

    // Mute: boolean, default false
    bool muted = m_settings.value("volume/muted", false).toBool();
    { int m = muted ? 1 : 0; mpv_set_property(m_core.handle(), "mute", MPV_FORMAT_FLAG, &m); }

    // Speed: 0.1..64, default 1.0
    double spd = m_settings.value("speed/value", 1.0).toDouble();
    spd = qBound(0.1, spd, 64.0);
    setSpeed(spd);

    // Playlist: restore file paths, filtering out missing files
    QStringList savedPlaylist = m_settings.value("playlist/files", QStringList()).toStringList();
    m_playlist.clear();
    m_currentIndex = -1;
    m_currentPath = "";

    for (const QString &path : savedPlaylist) {
        QFileInfo info(path);
        if (info.exists() && isMediaFileSuffix(info.suffix())) {
            appendPlaylistPath(path);
            if (m_currentIndex < 0 && !m_playlist.isEmpty())
                m_currentIndex = 0;
        }
    }

    // If we restored at least one file, select the first; otherwise keep index -1
    if (m_currentIndex < 0 && !m_playlist.isEmpty())
        m_currentIndex = 0;

    // Position: 0.0..duration, default 0.0 (reset on new session)
    m_position = m_settings.value("position/value", 0.0).toDouble();
    m_paused = m_settings.value("position/paused", true).toBool();
    applyPaused(m_paused);
    applyPosition(m_position);

    // EOF auto-skip
    m_eofAutoSkip = m_settings.value("eof/autoSkip", false).toBool();
}

void PlayerController::flushSettings()
{
    // Volume + mute
    m_settings.setValue("volume/value", m_volume);
    m_settings.setValue("volume/muted", m_muted);

    // Speed
    m_settings.setValue("speed/value", m_speed);

    // Playlist: save only existing file paths
    QStringList saved;
    for (const QString &path : m_playlist) {
        QFileInfo info(path);
        if (info.exists()) {
            saved << path;
        }
    }
    m_settings.setValue("playlist/files", saved);

    // Position + paused state
    m_settings.setValue("position/value", m_position);
    m_settings.setValue("position/paused", m_paused);

    // EOF auto-skip
    m_settings.setValue("eof/autoSkip", m_eofAutoSkip);
}

void PlayerController::stop()
{
    if (!m_core.isValid())
        return;
    const char *args[] = {"stop", nullptr};
    mpv_command(m_core.handle(), args);
    flushSettings();
    resetPlaybackState();
    setCurrentIndex(-1);
}

void PlayerController::seekAbsolute(double seconds)
{
    const QByteArray value = QByteArray::number(seconds, 'f', 3);
    const char *args[] = {"seek", value.constData(), "absolute", nullptr};
    mpv_command(m_core.handle(), args);
}

void PlayerController::seekRelative(double seconds)
{
    const QByteArray value = QByteArray::number(seconds, 'f', 3);
    const char *args[] = {"seek", value.constData(), "relative", nullptr};
    mpv_command(m_core.handle(), args);
}

void PlayerController::setVolume(double value)
{
    double clamped = qBound(0.0, value, 100.0);
    mpv_set_property(m_core.handle(), "volume", MPV_FORMAT_DOUBLE, &clamped);
}

void PlayerController::toggleMute()
{
    int muted = m_muted ? 0 : 1;
    mpv_set_property(m_core.handle(), "mute", MPV_FORMAT_FLAG, &muted);
}

void PlayerController::setSpeed(double value)
{
    double clamped = qBound(0.1, value, 64.0);
    mpv_set_property(m_core.handle(), "speed", MPV_FORMAT_DOUBLE, &clamped);
}

void PlayerController::addToPlaylist(const QUrl &url)
{
    if (url.isLocalFile()) {
        const QString path = QDir::fromNativeSeparators(url.toLocalFile());
        const QFileInfo info(path);
        if (info.isDir()) {
            const QStringList files = mediaFilesInDirectory(path);
            for (const QString &file : files)
                appendPlaylistPath(file);
            return;
        }
        appendPlaylistPath(info.absoluteFilePath());
        return;
    }
    appendPlaylistPath(url.toString());
}

void PlayerController::playPlaylistItem(int index)
{
    playIndex(index);
}

void PlayerController::playNext()
{
    playIndex(m_currentIndex + 1);
}

void PlayerController::playPrevious()
{
    if (m_currentIndex > 0)
        playIndex(m_currentIndex - 1);
}

void PlayerController::playIndex(int index)
{
    if (index < 0 || index >= static_cast<int>(m_playlist.size()))
        return;
    setCurrentIndex(index);
    playPath(m_playlist.at(index));
}

void PlayerController::removePlaylistItem(int index)
{
    if (index < 0 || index >= static_cast<int>(m_playlist.size()))
        return;

    const bool wasCurrent = index == m_currentIndex;
    m_playlist.removeAt(index);

    if (m_playlist.isEmpty()) {
        setCurrentIndex(-1);
    } else if (index < m_currentIndex) {
        setCurrentIndex(m_currentIndex - 1);
    } else if (m_currentIndex >= static_cast<int>(m_playlist.size())) {
        setCurrentIndex(static_cast<int>(m_playlist.size()) - 1);
    }

    emit playlistChanged();
    if (wasCurrent && m_currentIndex >= 0)
        playIndex(m_currentIndex);
}

void PlayerController::clearPlaylist()
{
    if (m_playlist.isEmpty() && m_currentIndex < 0)
        return;
    m_playlist.clear();
    setCurrentIndex(-1);
    emit playlistChanged();
}

QStringList PlayerController::mediaFilesInDirectory(const QString &path) const
{
    QStringList files;
    const QDir directory(path);
    const QFileInfoList entries =
        directory.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
    for (const QFileInfo &entry : entries) {
        if (isMediaFileSuffix(entry.suffix()))
            files.append(QDir::fromNativeSeparators(entry.absoluteFilePath()));
    }
    return files;
}

int PlayerController::appendPlaylistPath(const QString &path)
{
    if (path.isEmpty())
        return -1;
    const QString normalized = QDir::fromNativeSeparators(path);
    const int existing = indexOfPath(normalized);
    if (existing >= 0)
        return existing;
    m_playlist.append(normalized);
    emit playlistChanged();
    return static_cast<int>(m_playlist.size()) - 1;
}

int PlayerController::indexOfPath(const QString &path) const
{
    for (int i = 0; i < m_playlist.size(); ++i) {
#ifdef Q_OS_WIN
        if (m_playlist.at(i).compare(path, Qt::CaseInsensitive) == 0)
            return i;
#else
        if (m_playlist.at(i) == path)
            return i;
#endif
    }
    return -1;
}

void PlayerController::saveWindowGeometry(int x, int y, int width, int height, bool maximized)
{
    m_settings.setValue("geometry/x", x);
    m_settings.setValue("geometry/y", y);
    m_settings.setValue("geometry/width", width);
    m_settings.setValue("geometry/height", height);
    m_settings.setValue("geometry/maximized", maximized);
}

QVariantMap PlayerController::windowGeometry() const
{
    QVariantMap geom;
    geom["x"] = m_settings.value("geometry/x", 0).toInt();
    geom["y"] = m_settings.value("geometry/y", 0).toInt();
    geom["width"] = m_settings.value("geometry/width", 800).toInt();
    geom["height"] = m_settings.value("geometry/height", 600).toInt();
    geom["maximized"] = m_settings.value("geometry/maximized", false).toBool();
    return geom;
}

QVariantList PlayerController::playlistItems() const
{
    QVariantList list;
    for (const QString &path : m_playlist) {
        const QFileInfo info(path);
        QVariantMap item;
        item.insert(QStringLiteral("path"), path);
        item.insert(QStringLiteral("name"),
                    info.fileName().isEmpty() ? path : info.fileName());
        list.append(item);
    }
    return list;
}

// ---------------------------------------------------------------------------
// QML singleton provider
// ---------------------------------------------------------------------------

PlayerController *PlayerController::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(scriptEngine);
    // Return the controller owned by main() so CLI playback and QML share the
    // same instance. Fall back to a fresh controller if main() did not set one.
    if (!s_instance)
        s_instance = new PlayerController(nullptr);
    if (engine)
        QQmlEngine::setObjectOwnership(s_instance, QQmlEngine::CppOwnership);
    return s_instance;
}

void PlayerController::setInstance(PlayerController *instance)
{
    s_instance = instance;
}

// ---------------------------------------------------------------------------
// reportRenderError
// ---------------------------------------------------------------------------

void PlayerController::reportRenderError(const QString &message)
{
    qCritical() << "Render error:" << message;
}