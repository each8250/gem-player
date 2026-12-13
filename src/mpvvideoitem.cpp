#include "mpvvideoitem.h"

#include "playercontroller.h"

#include <QDebug>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLFramebufferObject>
#include <QSize>

#include <mpv/client.h>
#include <mpv/render.h>
#include <mpv/render_gl.h>

#include <atomic>

namespace {

/**
 * Resolves GL entry points through the Qt context that is current on the
 * scene graph render thread. mpv calls this during mpv_render_context_create().
 */
void *mpvGetProcAddress(void *context, const char *name)
{
    Q_UNUSED(context)
    QOpenGLContext *const glContext = QOpenGLContext::currentContext();
    if (!glContext)
        return nullptr;
    return reinterpret_cast<void *>(glContext->getProcAddress(name));
}

} // namespace

class MpvRenderer final : public QQuickFramebufferObject::Renderer
{
public:
    MpvRenderer() = default;
    ~MpvRenderer() override { releaseContext(); }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        // mpv's OpenGL renderer renders one non-multisampled RGBA texture.
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
        format.setSamples(0);
        format.setMipmap(false);
        return new QOpenGLFramebufferObject(size, format);
    }

    void synchronize(QQuickFramebufferObject *item) override
    {
        // Transfer the controller pointer from the GUI thread to the render
        // thread exactly once per frame, as required by Qt Quick.
        auto *videoItem = static_cast<MpvVideoItem *>(item);
        m_player.store(videoItem->player(), std::memory_order_release);
        m_mediaActive.store(videoItem->mediaActive(), std::memory_order_release);
    }

    void render() override
    {
        PlayerController *const player = m_player.load(std::memory_order_acquire);

        if (player != m_ctxPlayer) {
            releaseContext();
            m_ctxPlayer = player;
            m_initFailed = false;
        }

        if (!player || !player->handle())
            return;

        if (!m_ctx) {
            if (m_initFailed)
                return;
            if (!createContext(player)) {
                m_initFailed = true;
                return;
            }
        }

        QOpenGLFramebufferObject *const fbo = framebufferObject();
        if (!fbo || fbo->size().isEmpty())
            return;

        const QSize size = fbo->size();

        // When no media is loaded (startup, after EOF / stop), something must
        // overwrite the last rendered frame. mpv leaves the final frame in the
        // FBO, so clear it ourselves.
        if (!m_mediaActive.load(std::memory_order_acquire)) {
            clearFramebuffer(size);
            return;
        }

        mpv_opengl_fbo target{};
        target.fbo = static_cast<int>(fbo->handle());
        target.w = size.width();
        target.h = size.height();
        // Tell mpv the real texture format; 0 means "unknown" and still works.
        target.internal_format = static_cast<int>(fbo->format().internalTextureFormat());

        // Qt's FBO is composed with the same bottom-up orientation that mpv's
        // OpenGL renderer uses by default, so no vertical flip is applied.
        // (Verified empirically with a top-red/bottom-blue test clip.)
        int flipY = 0;

        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &target},
            {MPV_RENDER_PARAM_FLIP_Y, &flipY},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };

        mpv_render_context_render(m_ctx, params);
    }

private:
    bool createContext(PlayerController *player)
    {
        mpv_opengl_init_params initParams{};
        initParams.get_proc_address = &mpvGetProcAddress;
        initParams.get_proc_address_ctx = nullptr;

        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_API_TYPE,
             const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &initParams},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };

        mpv_render_context *context = nullptr;
        const int rc = mpv_render_context_create(&context, player->handle(), params);
        if (rc < 0) {
            const QString message =
                QStringLiteral("Не удалось инициализировать видео-рендер mpv: %1")
                    .arg(QString::fromUtf8(mpv_error_string(rc)));
            qWarning().noquote() << message;
            QMetaObject::invokeMethod(
                player, [player, message] { player->reportRenderError(message); },
                Qt::QueuedConnection);
            return false;
        }

        m_ctx = context;
        qInfo() << "libmpv OpenGL render context created.";
        mpv_render_context_set_update_callback(m_ctx, &MpvRenderer::onRenderUpdate, this);

        // Tell the controller that "vo=libmpv" can now be initialized. File
        // requests that arrived before this point are queued there.
        QMetaObject::invokeMethod(
            player, [player] { player->setRenderContextReady(true); },
            Qt::QueuedConnection);

        // mpv may be idle; force one scene graph update so the surface is
        // cleared and the first frame is drawn as soon as it is decoded.
        player->requestVideoUpdate();
        return true;
    }

    void releaseContext()
    {
        if (!m_ctx)
            return;
        mpv_render_context_free(m_ctx);
        m_ctx = nullptr;
    }

    static void clearFramebuffer(const QSize &size)
    {
        QOpenGLContext *const context = QOpenGLContext::currentContext();
        if (!context)
            return;
        QOpenGLFunctions *const functions = context->functions();
        functions->glViewport(0, 0, size.width(), size.height());
        functions->glDisable(GL_SCISSOR_TEST);
        functions->glClearColor(0.031f, 0.035f, 0.043f, 1.0f); // #08090B
        functions->glClear(GL_COLOR_BUFFER_BIT);
    }

    static void onRenderUpdate(void *data)
    {
        // Invoked from an mpv-internal thread. Never touch Qt/GL state here.
        auto *const self = static_cast<MpvRenderer *>(data);
        if (PlayerController *const player =
                self->m_player.load(std::memory_order_acquire)) {
            player->requestVideoUpdate();
        }
    }

    std::atomic<PlayerController *> m_player{nullptr};
    std::atomic_bool m_mediaActive{false};
    PlayerController *m_ctxPlayer = nullptr;
    mpv_render_context *m_ctx = nullptr;
    bool m_initFailed = false;
};

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : QQuickFramebufferObject(parent)
{
    // Re-create the FBO whenever the item (and therefore the window) resizes.
    setTextureFollowsItemSize(true);
    setFlag(QQuickItem::ItemHasContents, true);
}

void MpvVideoItem::setPlayer(PlayerController *player)
{
    if (m_player == player)
        return;

    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);

    m_player = player;

    if (m_player) {
        // The signal is always emitted on the GUI thread; keep the connection
        // strictly queued so QQuickItem::update() is guaranteed to run there.
        connect(m_player, &PlayerController::videoUpdateRequested, this,
                [this] { update(); }, Qt::QueuedConnection);
    }

    update();
    emit playerChanged();
}

void MpvVideoItem::setMediaActive(bool active)
{
    if (m_mediaActive == active)
        return;
    m_mediaActive = active;
    // Repaint immediately: entering the idle state must clear the last frame.
    update();
    emit mediaActiveChanged();
}

QQuickFramebufferObject::Renderer *MpvVideoItem::createRenderer() const
{
    // The player pointer is transferred in synchronize(), never read here:
    // createRenderer() runs on the render thread.
    return new MpvRenderer();
}
