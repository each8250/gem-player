#include "mpvcore.h"

#include <QDebug>

#include <mpv/client.h>

#include <string>

MpvCore::MpvCore()
{
    m_handle = mpv_create();
    if (!m_handle) {
        m_error = "mpv_create() failed";
        qCritical() << "libmpv:" << QString::fromStdString(m_error);
        return;
    }

    // Embedding options. Note that these must be set before initialize().
    // "vo=libmpv" routes video frames to the render API instead of opening a
    // separate window; the QQuickFramebufferObject renderer is the actual VO.
    setOption(m_handle, "vo", "libmpv");
    setOption(m_handle, "gpu-api", "opengl");

    // Never let a user's mpv.conf change the embedded vo/window behaviour.
    setOption(m_handle, "config", "no");
    setOption(m_handle, "terminal", "no");
    setOption(m_handle, "idle", "yes");

    // Decode with the GPU where possible, but copy frames back to system
    // memory. Direct D3D11/VAAPI surface interop is not available through the
    // OpenGL render API on this platform; auto-copy-safe degrades gracefully
    // to software decoding.
    if (!setOption(m_handle, "hwdec", "auto-copy-safe"))
        setOption(m_handle, "hwdec", "no");

    setOption(m_handle, "osc", "no");
    setOption(m_handle, "osd-level", "0");
    setOption(m_handle, "input-default-bindings", "no");
    setOption(m_handle, "input-vo-keyboard", "no");

    const int rc = mpv_initialize(m_handle);
    if (rc < 0) {
        m_error = std::string("mpv_initialize() failed: ") + mpv_error_string(rc);
        qCritical().noquote() << "libmpv:" << QString::fromStdString(m_error);
        mpv_terminate_destroy(m_handle);
        m_handle = nullptr;
    }
}

MpvCore::~MpvCore()
{
    if (m_handle)
        mpv_terminate_destroy(m_handle);
}

bool MpvCore::setOption(mpv_handle *handle, const char *name, const char *value)
{
    const int rc = mpv_set_option_string(handle, name, value);
    if (rc < 0) {
        qWarning().noquote() << "libmpv: cannot set option" << name << "=" << value
                             << ":" << mpv_error_string(rc);
        return false;
    }
    return true;
}
