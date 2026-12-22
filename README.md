## Screenshots

![GemPlayer screenshot 1](hty1.png)
![GemPlayer screenshot 2](hty2.png)

# GemPlayer

Minimal cross-platform desktop media player built with **C++20**, **Qt 6 Quick/QML**
and **libmpv** (embedded video via the mpv OpenGL render API).

## Overview

**GemPlayer** is a lightweight media player focused on clean playback, easy
file management, and standalone deployment on Windows. The project has been
renamed from `MpvPlayer` to `GemPlayer` with updated branding and icon.

## Features

### Playback
- Full-window embedded video/audio playback through libmpv
- Open a file via button, `Ctrl+O`, drag & drop, or CLI argument
- Play/pause via button, click on video, or `Space`
- Seeking: full-width timeline with current/duration time, `Left`/`Right`
  (±5 s) and `Shift+Left`/`Shift+Right` (±30 s)
- Volume: mute button, compact volume slider, `Up`/`Down` (±5%) and the mouse
  wheel over the video; `M` toggles mute
- Playback speed selector (0.5x, 1.0x, 1.25x, 1.5x, 2.0x) using mpv's pitch-
  preserving speed control
- Frame stepping with `.` / `,` (backward stepping pauses first)
- Fullscreen via `F`, double-click on the video, or the window button; `Esc`
  leaves fullscreen
- Auto-hiding bottom HUD and mouse cursor after 2.5 s of inactivity during
  playback; any mouse movement or control key brings them back instantly
- Transient OSD plate for volume, speed, seeks and play/pause

### Audio & Subtitle Tracks
- Track selection menu (audio and subtitles) with `O` hotkey
- Switch between available audio tracks; `-1` disables audio
- Switch between subtitle tracks; `-1` hides subtitles
- External subtitle loading via file dialog (`S` hotkey or menu)
- OSD message showing current track name on switching

### Playlist
- Add files manually or via drag & drop into the window
- Scan a folder for popular media formats (.mkv .mp4 .avi .mov .flac .wav)
- `Play Next` / `Play Previous` buttons and hotkeys (`N`, `P`)
- Circular navigation when at the ends of the list
- Select track by index from the playlist panel
- Clear playlist and remove individual items
- Automatic opening of files passed as CLI arguments
- **EOF auto-skip**: 5-second countdown with "Go now"/"Cancel" buttons;
  auto-plays next file if not cancelled

### Settings Persistence
- Remember `volume`, `muted`, `playback speed`, window geometry
- Remember last playback position per file (via SHA-1 of canonical path)
- Position saved every ~5 seconds, on pause, file change, or exit
- Restore position on startup if file was not watched almost to the end

### Advanced Playback Features (IINA / PotPlayer style)
- **Video equalizer**: brightness, contrast, saturation, gamma controls;
  `hwdec` mode switcher (`auto-safe` / `no`)
- **Audio/subtitle delay**: `audio-delay` and `sub-delay` with ±0.1s step
  via hotkeys and OSD display
- **A-B repeat loop**: set points A and B for segment looping; reset
  functionality
- **Playlist repeat modes**: `None` / `Track` (repeat current) / `List`
  (repeat all)
- **Screenshots**: capture frame to file in Pictures folder with OSD
  notification and timecode

### Windows Media File Association

Windows-only: association is registered in `HKEY_CURRENT_USER\Software\Classes`.
On Linux use the desktop environment's own file association settings (the
installed `.desktop` file declares the supported media types).
- Register popular media formats (.mp4, .mkv, .avi, .mov, .webm, .m4v,
  .mp3, .flac, .ogg, .wav) to open with GemPlayer via double-click
- Association stored in `HKEY_CURRENT_USER\Software\Classes` (no admin
  required)
- Button/action to register/remove associations in the application menu
- Double-click from any folder correctly passes the file path to GemPlayer

## Controls

| Input | Action |
| --- | --- |
| `Space` | Play / pause |
| `Left` / `Right` | Seek −5 s / +5 s |
| `Shift+Left` / `Shift+Right` | Seek −30 s / +30 s |
| `Up` / `Down` | Volume +5% / −5% |
| Mouse wheel over video | Volume ±3% per notch |
| `M` | Mute / unmute |
| `F` or double-click video | Toggle fullscreen |
| `Esc` | Close the speed menu, otherwise exit fullscreen |
| `.` / `,` | Step one frame forward / backward |
| `O` | Open audio/subtitle track menu |
| `S` | Load external subtitle file |
| `N` | Play Next |
| `P` | Play Previous |

On a non-Latin keyboard layout the physical `.`/`,` keys are also accepted
through their Cyrillic characters (`ю`/`б`), which is how Qt reports them.

The bottom HUD fades out after 2.5 s without input while playback is running.
Volume, speed, seek and play/pause actions display a short message in the
top-right corner (OSD).

## Layout

| File | Purpose |
| --- | --- |
| `CMakeLists.txt` | Build config, Qt QML module, deploy target, registry helper |
| `src/main.cpp` | OpenGL backend selection, singleton wiring, CLI file argument |
| `src/mpvcore.h/.cpp` | RAII wrapper around `mpv_handle`, embedding options |
| `src/playercontroller.h/.cpp` | QML singleton `Player`: commands, properties, EOF countdown, video equalizer, delays, A-B repeat, playlist repeat modes, registry association |
| `src/mpvvideoitem.h/.cpp` | `MpvVideoItem` (`QQuickFramebufferObject`) + mpv GL renderer |
| `qml/Main.qml` | Window, video surface, drop area, HUD, OSD, speed menu, dialogs, shortcuts |
| `qml/PillButton.qml` | Flat pill-shaped button |
| `qml/PlayPauseButton.qml` | Circular play/pause icon button with hover state |
| `qml/HudSlider.qml` | Thin dark slider (timeline and volume) |
| `qml/MuteButton.qml` | Canvas speaker icon with mute cross |
| `qml/SpeedSelector.qml` | Speed chip bound to the current mpv rate |
| `qml/MenuOverlay.qml` | Root-level menu for speed/audio/subtitle selection |
| `qml/TrackSelector.qml` | Track list selector component |
| `qml/ToolButton.qml` | Generic icon button component |
| `qml/PlaylistPanel.qml` | Playlist management panel |

## Architecture

- **`MpvCore`** creates the mpv handle and applies embedding options
  (`vo=libmpv`, `gpu-api=opengl`, `config=no`, `idle=yes`, no OSC/input bindings)
  before `mpv_initialize()`. The destructor calls `mpv_terminate_destroy()`.
- **`PlayerController`** is exported to QML as the `Player` singleton. It starts a
  dedicated `std::thread` that blocks in `mpv_wait_event()` and forwards property
  changes and file events to the GUI thread with queued invocations. Besides
  `pause`, `idle-active` and `media-title`, it observes `time-pos`, `duration`,
  `volume`, `mute` and `speed`, so QML state is always driven by mpv rather than
  by optimistic UI updates. `isPlaying`, `hasMedia`, `mediaTitle`,
  `errorMessage`, `position`, `duration`, `volume`, `muted` and `speed` are
  read-only properties; playback changes go through invokable commands
  (`seekAbsolute`, `seekRelative`, `setVolume`, `toggleMute`, `setSpeed`,
  `stepFrame`). Numeric command arguments are formatted with a
  locale-independent conversion. `formatTime()` renders `MM:SS` or `HH:MM:SS`
  for the HUD.
- **`MpvVideoItem`** is a `QQuickFramebufferObject`; its `MpvRenderer` creates an
  `mpv_render_context` on the scene-graph thread and renders each frame directly
  into the item's FBO via `mpv_render_context_render()`. Qt is forced to the
  OpenGL RHI backend in `main.cpp`, since `QQuickFramebufferObject` does not work
  with the default D3D11 backend. The FBO is cleared when no media is active.
- File open requests that arrive before the render context exists are deferred
  until the renderer reports readiness, so mpv never opens `vo=libmpv` without a
  context.

## Build

Requires Qt 6.5+, libmpv and a C++20 compiler. On Windows the project detects a
standard MSYS2 UCRT64 installation automatically.

### Linux

Arch packages: `qt6-base qt6-declarative qt6-wayland mpv cmake ninja gcc`.

```bash
cmake -G Ninja -B build
cmake --build build

# Run
./build/GemPlayer
# or open a file directly:
./build/GemPlayer /path/to/video.mp4

# Install system-wide (binary + .desktop entry + icons)
cmake --install build
```

After `cmake --install`, the player appears in application launchers and can be
set as default handler for media files via the desktop environment's file
association settings.

### Windows

```powershell
# Configure
cmake -G Ninja -B build

# Build (0 warnings with -Wall -Wextra -Wpedantic)
cmake --build build

# Deploy: copy all runtime dependencies next to the executable
cmake --build build --target deploy

# Run
.\build\GemPlayer.exe
# or open a file directly:
.\build\GemPlayer.exe "C:\path\to\video.mp4"
```

The `deploy` target copies the following to the directory containing `GemPlayer.exe`:

- MSYS2 UCRT64 runtime DLLs (libpng, libjpeg, libssl, zlib, etc.) from
  `C:\msys64\ucrt64\bin`
- Qt platform plugins (`libqwindows.dll`, imageformat plugins, styles)
- QML module files from the `qml/` directory

```powershell
# Run from MSYS2 shell (PATH already set)
.\build\GemPlayer.exe
# or open a file directly:
.\build\GemPlayer.exe "C:\path\to\video.mp4"
```

When running from an MSYS2 shell, prepend `C:\msys64\ucrt64\bin` to `PATH`.
Diagnostics are written to `build/mpvplayer.log` (on Linux they go to stderr).

## Icon

The application uses a custom icon (`assets/gem-player.ico`) featuring a
husk-style design with a purple crystal/granules motif, provided by the user.
On Windows, the icon is displayed in File Explorer and the taskbar via the
`.rc` resource file (`src/gem_player_icon.rc`).
