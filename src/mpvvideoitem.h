#pragma once

#include <QQuickFramebufferObject>
#include <QtQml/qqmlregistration.h>

#include "playercontroller.h"

/**
 * Video surface for libmpv, embedded in the Qt Quick scene.
 *
 * Why QQuickFramebufferObject + the OpenGL render API?
 *  - libmpv ships a stable, well-documented OpenGL render backend on Windows
 *    (mpv/render_gl.h). It renders directly into an existing FBO, which is
 *    exactly what QQuickFramebufferObject exposes.
 *  - The alternative (QQuickRhiItem + RHI native textures) would require
 *    building an OpenGL texture wrapper and synchronising mpv's GL context
 *    with RHI's, which is far more fragile with MinGW/Qt 6.
 *  - The scene graph is forced to the OpenGL RHI backend in main.cpp, because
 *    QQuickFramebufferObject is not supported by the D3D11 backend that Qt
 *    selects by default on Windows.
 *
 * The item itself is a thin, GUI-thread-only shell; all GL work happens in
 * MpvRenderer on the scene graph render thread.
 */
class MpvVideoItem : public QQuickFramebufferObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(PlayerController *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(bool mediaActive READ mediaActive WRITE setMediaActive NOTIFY mediaActiveChanged)

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);

    [[nodiscard]] PlayerController *player() const noexcept { return m_player; }
    void setPlayer(PlayerController *player);

    [[nodiscard]] bool mediaActive() const noexcept { return m_mediaActive; }
    void setMediaActive(bool active);

    [[nodiscard]] Renderer *createRenderer() const override;

signals:
    void playerChanged();
    void mediaActiveChanged();

private:
    // PlayerController is created before the QML engine in main() and outlives
    // every scene graph object, so a raw pointer is sufficient here.
    PlayerController *m_player = nullptr;
    bool m_mediaActive = false;
};
