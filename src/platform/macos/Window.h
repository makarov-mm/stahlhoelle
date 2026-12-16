#pragma once
#include "platform/Input.h"
#include <SDL3/SDL.h>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

enum class Language;

class Window {
  public:
    Window(std::wstring_view title, int width, int height, bool hidden = false, bool startFullscreen = true);
    ~Window();
    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;
    bool processMessages();
    void waitForMessages();
    Input takeInput();
    bool captured() const;
    bool keyHeld(int code) const;
    SDL_Gamepad *gamepad();
    bool minimized() const;
    unsigned width() const;
    unsigned height() const;
    bool confirmRestart(Language language);
    void warnSave(const char *message) const;
    void captureMouseIfFocused();
    void setFullscreen(bool on);
    [[nodiscard]] bool fullscreen() const;
    void close() { open_ = false; }
    void setTitle(const std::wstring &title) const;
    void showProgress(float fraction, std::wstring_view what);
    void endProgress();
    SDL_Window *native() const { return window_; }
    void *metalLayer() const;

  private:
    struct ProgressSurface;
    void event(const SDL_Event &event);
    void paintProgress();
    SDL_Gamepad *pad_{};
    Uint64 nextProbe_{};
    SDL_Window *window_{};
    SDL_MetalView view_{};
    std::unique_ptr<ProgressSurface> progress_;
    bool open_ = true;
    bool captureOnFocus_ = false; // a capture was asked for before the window had the keyboard focus
    unsigned width_, height_;
    Input input_;
    float wheelRemainder_{};
    float loading_ = -1.f;
    std::wstring loadingText_;
};
std::wstring widen(std::string_view text);
void showError(std::string_view message);
std::filesystem::path resourceDirectory();
