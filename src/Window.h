#pragma once
// Win32 window, input and a few platform helpers.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <filesystem>
#include <string>
#include <string_view>

// One-shot actions and relative mouse motion since the previous frame.
struct Input {
    float dx{}, dy{};
    bool audio{}, jump{}, path{}, help{}, hud{}, rate{}, reset{}, fire{}, use{};
    int weapon{};          // 1 to 8 if that key was pressed
    int step{};            // -1 for the up arrow, 1 for the down arrow
    bool accept{}, back{}; // Enter; Esc
};

class Window {
  public:
    // Client size in physical pixels, excluding the caption and borders. A window that is not hidden opens
    // over the whole screen; F11 or Alt+Enter changes between that and a window of this size.
    Window(std::wstring_view title, int width, int height, bool hidden = false);
    ~Window();
    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;

    // While the game loads: paints a dark picture with a bar filled to `fraction` (0 .. 1) and `what` under
    // it, and dispatches pending messages so that the window stays alive.
    void show_progress(float fraction, std::wstring_view what);
    // The game draws the window itself from now on.
    void endProgress() { loading_ = -1; }
    // Dispatches pending messages; returns false once the window should close.
    bool process_messages();
    // Blocks until a message arrives (used while idle).
    static void wait_for_messages();
    // Returns the input gathered since the last call and starts afresh.
    [[nodiscard]] Input take_input();

    [[nodiscard]] HWND handle() const { return hwnd_; }
    [[nodiscard]] HINSTANCE instance() const { return instance_; }
    // Client area in pixels; zero while minimised.
    // True while the window holds the mouse.
    [[nodiscard]] bool captured() const { return grabbed_; }
    [[nodiscard]] UINT width() const;
    [[nodiscard]] UINT height() const;
    bool confirm_restart();
    void capture_mouse_if_focused();
    // Covers the whole monitor without a frame, or goes back to the window it was.
    void setFullscreen(bool on);
    // Makes processMessages() return false from now on.
    void close() {
        open_ = false;
        grab_mouse(false);
    }
    void set_title(const std::wstring &title) const;

  private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handle_message(UINT message, WPARAM wParam, LPARAM lParam);
    void on_key_down(WPARAM key);
    // Confines and hides the cursor for mouse look, or gives it back.
    void grab_mouse(bool on);
    void destroy() noexcept;

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    bool open_ = true;
    bool grabbed_ = false;
    bool cursorClipped_ = false;
    bool captureOnFocus_ = false;
    bool fullscreen_ = false;
    WINDOWPLACEMENT windowed_{.length = sizeof(WINDOWPLACEMENT)}; // where the window was before it filled the screen
    void paint_progress(HDC dc) const;
    float loading_ = -1; // 0 .. 1 while the bar is shown
    std::wstring loadingText_;
    Input input_;
};

// UTF-8 to UTF-16 for the Win32 API.
[[nodiscard]] std::wstring widen(std::string_view utf8);

// Folder of the running executable (shaders are looked up next to it).
[[nodiscard]] std::filesystem::path executable_directory();
