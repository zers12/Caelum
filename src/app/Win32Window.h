#pragma once

#include <Windows.h>
#include <cstdint>
#include <functional>
#include <string>

namespace caelum::app {

class Win32Window {
public:
    using ResizeCallback = std::function<void(uint32_t, uint32_t)>;

    Win32Window() = default;
    ~Win32Window();

    Win32Window(const Win32Window&) = delete;
    Win32Window& operator=(const Win32Window&) = delete;

    void Initialize(HINSTANCE instance, const std::wstring& title, uint32_t width, uint32_t height, bool showWindow);
    void Shutdown();

    bool PumpMessages();

    void SetResizeCallback(ResizeCallback callback) { m_resizeCallback = std::move(callback); }
    HWND GetHwnd() const { return m_hwnd; }
    void* GetNativeHandle() const { return static_cast<void*>(m_hwnd); }
    uint32_t GetWidth() const { return m_width; }
    uint32_t GetHeight() const { return m_height; }

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    HWND m_hwnd = nullptr;
    HINSTANCE m_instance = nullptr;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    ResizeCallback m_resizeCallback;
};

} // namespace caelum::app
