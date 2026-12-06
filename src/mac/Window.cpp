#include "Window.h"
#include <format>
#include <mach-o/dyld.h>
#include <stdexcept>
#include <utility>

std::filesystem::path resource_directory() {
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    if (_NSGetExecutablePath(path.data(), &size))
        throw std::runtime_error("Cannot locate executable");
    return std::filesystem::canonical(path.c_str()).parent_path().parent_path() / "Resources";
}
std::wstring widen(std::string_view text) { return std::filesystem::path(text).wstring(); }

Window::Window(std::wstring_view title, int width, int height, bool hidden, bool startFullscreen)
    : width_(width), height_(height) {
    if (hidden)
        return; // captures render to an offscreen Metal texture
    if (!SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(SDL_GetError());
    const SDL_WindowFlags flags =
        SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | (startFullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    window_ = SDL_CreateWindow(std::filesystem::path(title).string().c_str(), width, height, flags);
    if (!window_) {
        std::string error = SDL_GetError();
        SDL_Quit();
        throw std::runtime_error(error);
    }
}
Window::~Window() {
    if (window_) {
        SDL_DestroyWindow(window_);
        SDL_Quit();
    }
}
unsigned Window::width() const { return width_; }
unsigned Window::height() const { return height_; }
bool Window::minimized() const { return window_ && (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED); }
bool Window::captured() const { return window_ && SDL_GetWindowRelativeMouseMode(window_); }
bool Window::held(HeldKey key) const {
    if (!window_ || SDL_GetKeyboardFocus() != window_)
        return false;
    if (key == HeldKey::Walk) {
        const auto *keys = SDL_GetKeyboardState(nullptr);
        return keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
    }
    if (key == HeldKey::Fire)
        return SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK;
    constexpr SDL_Scancode codes[]{SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_TAB};
    return SDL_GetKeyboardState(nullptr)[codes[static_cast<int>(key)]];
}
void Window::capture_mouse_if_focused() {
    if (window_ && SDL_GetKeyboardFocus() == window_)
        SDL_SetWindowRelativeMouseMode(window_, true);
}
void Window::setFullscreen(bool on) {
    if (window_)
        SDL_SetWindowFullscreen(window_, on);
}
bool Window::fullscreen() const { return window_ && (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0; }
void Window::event(const SDL_Event &e) {
    switch (e.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        close();
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        SDL_SetWindowRelativeMouseMode(window_, false);
        input_ = {};
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (captured()) {
            input_.dx += e.motion.xrel;
            input_.dy += e.motion.yrel;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
            if (captured())
                input_.fire = true;
            else
                capture_mouse_if_focused();
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        if (e.key.repeat && e.key.scancode != SDL_SCANCODE_UP && e.key.scancode != SDL_SCANCODE_DOWN &&
            e.key.scancode != SDL_SCANCODE_LEFT && e.key.scancode != SDL_SCANCODE_RIGHT)
            break;
        switch (e.key.scancode) {
        case SDL_SCANCODE_ESCAPE:
            SDL_SetWindowRelativeMouseMode(window_, false);
            input_.back = true;
            break;
        case SDL_SCANCODE_RETURN:
            if (!(e.key.mod & SDL_KMOD_ALT)) {
                input_.accept = true;
                break;
            }
            [[fallthrough]];
        case SDL_SCANCODE_F11:
            SDL_SetWindowFullscreen(window_, !(SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN));
            break;
        case SDL_SCANCODE_UP:
            input_.step = -1;
            break;
        case SDL_SCANCODE_DOWN:
            input_.step = 1;
            break;
        case SDL_SCANCODE_LEFT:
            input_.adjust = -1;
            break;
        case SDL_SCANCODE_RIGHT:
            input_.adjust = 1;
            break;
        case SDL_SCANCODE_SPACE:
            input_.jump = true;
            break;
        case SDL_SCANCODE_E:
            input_.use = true;
            break;
        case SDL_SCANCODE_M:
            input_.audio = true;
            break;
        case SDL_SCANCODE_R:
            input_.reset = true;
            break;
        case SDL_SCANCODE_F1:
            input_.help = true;
            break;
        case SDL_SCANCODE_F2:
            input_.path = true;
            break;
        case SDL_SCANCODE_F3:
            input_.hud = true;
            break;
        case SDL_SCANCODE_F4:
            input_.rate = true;
            break;
        default:
            if (e.key.scancode >= SDL_SCANCODE_1 && e.key.scancode <= SDL_SCANCODE_8)
                input_.weapon = 1 + e.key.scancode - SDL_SCANCODE_1;
        }
    }
}
bool Window::process_messages() {
    if (window_) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            event(e);
        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(window_, &w, &h);
        width_ = w;
        height_ = h;
    }
    return open_;
}
void Window::wait_for_messages() {
    SDL_Event e;
    if (SDL_WaitEvent(&e))
        event(e);
}
Input Window::take_input() { return std::exchange(input_, {}); }
void Window::set_title(const std::wstring &title) const {
    if (window_)
        SDL_SetWindowTitle(window_, std::filesystem::path(title).string().c_str());
}
void Window::show_progress(float fraction, std::wstring_view what) {
    if (!window_)
        return;
    const int percent = int(fraction * 100);
    if (lastProgress_ != percent) {
        set_title(std::format(L"Verhängnis | {} | {}%", what, percent));
        process_messages();
        lastProgress_ = percent;
    }
}
void Window::endProgress() { lastProgress_ = -1; }
void Window::warn_save() const {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Verhängnis", "Could not write the game save.", window_);
}
bool Window::confirm_restart() {
    const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
                                                {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Restart"}};
    const SDL_MessageBoxData dialog{
        SDL_MESSAGEBOX_WARNING, window_, "Verhängnis", "Restart the game?", 2, buttons, nullptr};
    int id = 0;
    return SDL_ShowMessageBox(&dialog, &id) && id == 1;
}
