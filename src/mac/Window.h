#pragma once
#include "../Input.h"
#include <SDL3/SDL.h>
#include <filesystem>
#include <string>

class Window {
  public:
    Window(std::wstring_view title, int width, int height, bool hidden = false, bool startFullscreen = true);
    ~Window();
    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;
    bool process_messages();
    void wait_for_messages();
    Input take_input();
    bool captured() const;
    bool held(HeldKey key) const;
    bool minimized() const;
    unsigned width() const;
    unsigned height() const;
    bool confirm_restart();
    void warn_save() const;
    void capture_mouse_if_focused();
    void setFullscreen(bool on);
    [[nodiscard]] bool fullscreen() const;
    void close() { open_ = false; }
    void set_title(const std::wstring &title) const;
    void show_progress(float fraction, std::wstring_view what);
    void endProgress();
    SDL_Window *native() const { return window_; }

  private:
    void event(const SDL_Event &event);
    SDL_Window *window_{};
    bool open_ = true;
    unsigned width_, height_;
    Input input_;
    int lastProgress_ = -1;
};
std::wstring widen(std::string_view text);
std::filesystem::path resource_directory();
