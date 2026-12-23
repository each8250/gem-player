#include "playercontroller.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTextStream>
#include <QUrl>

#include <cstdio>
#include <clocale>

#if defined(Q_OS_WIN)
#  include <windows.h>
#  include <shobjidl.h>
#endif

namespace {

/**
 * Loads the application icon from the embedded Qt resource first, then from
 * disk next to the executable. The resource copy is what makes the icon work
 * for both build/ and deploy/, independently of the working directory.
 */
QIcon loadApplicationIcon()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        QStringLiteral(":/assets/gem-player.ico"),
        QStringLiteral(":/assets/icon.png"),
        appDir + QStringLiteral("/assets/gem-player.ico"),
        appDir + QStringLiteral("/assets/icon.png"),
        appDir + QStringLiteral("/gem-player.ico"),
    };

    for (const QString &candidate : candidates) {
        if (!candidate.startsWith(QLatin1Char(':')) && !QFileInfo::exists(candidate))
            continue;
        const QIcon icon(candidate);
        if (!icon.isNull())
            return icon;
    }
    return QIcon();
}

/**
 * WIN32 GUI applications have no usable stderr, so Qt diagnostics and libmpv
 * warnings are mirrored into gem-player.log next to the executable.
 */
void messageHandler(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    const char *level = "info";
    switch (type) {
    case QtDebugMsg:
        level = "debug";
        break;
    case QtInfoMsg:
        level = "info";
        break;
    case QtWarningMsg:
        level = "warn";
        break;
    case QtCriticalMsg:
        level = "critical";
        break;
    case QtFatalMsg:
        level = "fatal";
        break;
    }

    std::fprintf(stderr, "[%s] %s\n", level, message.toLocal8Bit().constData());
    std::fflush(stderr);

#if defined(Q_OS_WIN)
    // WIN32 GUI applications have no usable stderr, so mirror diagnostics into
    // a log file next to the executable. On Linux stderr is enough.
    if (!QCoreApplication::instance())
        return;

    QFile logFile(QDir(QCoreApplication::applicationDirPath())
                      .filePath(QStringLiteral("gem-player.log")));
    if (logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        QTextStream stream(&logFile);
        stream << QDateTime::currentDateTime().toString(Qt::ISODate) << " [" << level
               << "] " << message << '\n';
    }
#endif
}

} // namespace

int main(int argc, char *argv[])
{
    qInstallMessageHandler(messageHandler);

    // The native Windows Controls style does not allow customizing Slider
    // backgrounds/handles, which this UI relies on. Select the Basic style
    // before Qt Quick Controls is initialized.
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");

    // libmpv's render backend needs a desktop OpenGL context. Request core
    // profile 3.3 before any window/context is created.
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(0);
    format.setStencilBufferSize(0);
    format.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(format);

    // Qt 6 uses Direct3D 11 for Qt Quick on Windows by default, but
    // QQuickFramebufferObject (and therefore mpv's OpenGL render API) only
    // works with the OpenGL scene graph backend. This must happen before the
    // first QQuickWindow is created.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QGuiApplication app(argc, argv);

    // libmpv parses numbers with strtod and rejects non-C locales
    // ("Non-C locale detected" -> mpv_create() fails). Force LC_NUMERIC=C.
    // This must happen *after* QGuiApplication is constructed: Qt's
    // application init resets LC_NUMERIC to the system locale, which would
    // otherwise undo an earlier setlocale() call.
    std::setlocale(LC_NUMERIC, "C");
    QGuiApplication::setApplicationName(QStringLiteral("GemPlayer"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("GemPlayer"));
    QGuiApplication::setOrganizationName(QStringLiteral("GemPlayer"));
    QGuiApplication::setApplicationVersion(QStringLiteral("0.3.0"));
    // Deliberately no setDesktopFileName(): the xdg-desktop-portal registration
    // it triggers fails on this system ("Connection already associated with an
    // application ID") and only emits a warning on every launch. The launcher
    // icon is provided by the installed io.github.each8250.GemPlayer.desktop
    // file, independent of this call.

#if defined(Q_OS_WIN)
    // Without an explicit AppUserModelID Windows may group the window with the
    // launching process and show that process's taskbar icon instead of ours.
    SetCurrentProcessExplicitAppUserModelID(L"GemPlayer.GemPlayer");
#endif

    const QIcon appIcon = loadApplicationIcon();
    if (appIcon.isNull())
        qWarning() << "Application icon could not be loaded";
    else
        QGuiApplication::setWindowIcon(appIcon);

    PlayerController controller(nullptr);
    PlayerController::setInstance(&controller);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    // Deployed builds keep the Qt QML modules in <appdir>/qml (populated by
    // windeployqt). Add that directory explicitly so the engine finds them
    // even when the Qt installation used at build time is not on this machine.
    const QString deployedQmlDir =
        QCoreApplication::applicationDirPath() + QStringLiteral("/qml");
    if (QFileInfo::exists(deployedQmlDir))
        engine.addImportPath(deployedQmlDir);

    engine.loadFromModule("GemPlayer", "Main");
    if (engine.rootObjects().isEmpty())
        return -1;

    // Apply the icon to the concrete native window as well. QGuiApplication's
    // window icon is only a fallback; an explicit QQuickWindow icon is what
    // Windows uses for both the title bar and the taskbar button.
    for (QObject *rootObject : engine.rootObjects()) {
        if (auto *window = qobject_cast<QQuickWindow *>(rootObject)) {
            if (!appIcon.isNull())
                window->setIcon(appIcon);
        }
    }

    // Media files/folders from the command line form the initial playlist.
    // Double-clicking a file in Explorer passes the path as a positional
    // argument; leading dash-options are skipped so they can never be
    // mistaken for a file name. "--" terminates option parsing explicitly.
    QStringList mediaArguments;
    bool positionalOnly = false;
    const QStringList arguments = QCoreApplication::arguments();
    for (int i = 1; i < arguments.size(); ++i) {
        const QString &argument = arguments.at(i);
        if (!positionalOnly && argument == QLatin1String("--")) {
            positionalOnly = true;
            continue;
        }
        if (!positionalOnly && argument.startsWith(QLatin1Char('-'))
            && !QFileInfo::exists(argument)) {
            qWarning().noquote() << "Ignoring unknown command line option:" << argument;
            continue;
        }
        mediaArguments.append(argument);
    }

    for (const QString &argument : mediaArguments) {
        const QString nativePath = QDir::fromNativeSeparators(argument);
        const QFileInfo info(nativePath);
        const QUrl url = info.exists()
                             ? QUrl::fromLocalFile(info.absoluteFilePath())
                             : QUrl::fromUserInput(argument);
        qInfo().noquote() << "Opening media from command line:" << url.toString();
        controller.addToPlaylist(url);
    }

    // Deferred until the QML scene has created mpv's render context, so the
    // video surface is never asked to render before "vo=libmpv" is ready.
    if (controller.playlistCount() > 0)
        controller.playPlaylistItem(0);

    return app.exec();
}
