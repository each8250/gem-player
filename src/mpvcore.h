#pragma once

#include <mpv/client.h>

#include <string>

/**
 * Minimal RAII owner for an mpv_handle.
 *
 * The handle is created and fully initialized in the constructor and is
 * destroyed with mpv_terminate_destroy() in the destructor, after the owning
 * player controller has stopped its event thread. All libmpv client API calls
 * are thread-safe, so the raw handle may be handed to the render thread.
 */
class MpvCore
{
public:
    MpvCore();
    ~MpvCore();

    MpvCore(const MpvCore &) = delete;
    MpvCore &operator=(const MpvCore &) = delete;

    [[nodiscard]] mpv_handle *handle() const noexcept { return m_handle; }
    [[nodiscard]] bool isValid() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] const std::string &creationError() const noexcept { return m_error; }

private:
    static bool setOption(mpv_handle *handle, const char *name, const char *value);

    mpv_handle *m_handle = nullptr;
    std::string m_error;
};
