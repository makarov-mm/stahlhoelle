#include "Window.h"

#include <windowsx.h>

#include <stdexcept>
#include <utility>

namespace {

constexpr wchar_t kClassName[] = L"UndertowStationWindow";
constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;
constexpr LONG kMinTrackSize = 160; // keeps the swapchain from degenerating

bool frameSizeForClient(RECT client, UINT dpi, SIZE &size) {
    if (!AdjustWindowRectExForDpi(&client, kStyle, FALSE, 0, dpi))
        return false;
    size = {client.right - client.left, client.bottom - client.top};
    return true;
}

} // namespace

Window::Window(std::wstring_view title, int width, int height, bool hidden) : instance_{GetModuleHandleW(nullptr)} {
    const WNDCLASSEXW windowClass{
        .cbSize = sizeof(WNDCLASSEXW),
        .lpfnWndProc = windowProc,
        .hInstance = instance_,
        .hCursor = LoadCursorW(nullptr, IDC_ARROW),
        .lpszClassName = kClassName,
    };
    if (!RegisterClassExW(&windowClass))
        throw std::runtime_error("RegisterClassExW failed");

    const std::wstring caption{title};
    CreateWindowExW(0, kClassName, caption.c_str(), kStyle, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                    nullptr, nullptr, instance_, this);
    if (!hwnd_) {
        UnregisterClassW(kClassName, instance_);
        throw std::runtime_error("CreateWindowExW failed");
    }
    // Windows has now picked the startup monitor. Only the non-client frame scales with its DPI.
    SIZE frame{};
    if (!frameSizeForClient({0, 0, width, height}, GetDpiForWindow(hwnd_), frame) ||
        !SetWindowPos(hwnd_, nullptr, 0, 0, frame.cx, frame.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE)) {
        DestroyWindow(hwnd_);
        UnregisterClassW(kClassName, instance_);
        throw std::runtime_error("Could not set the initial client size");
    }
    RAWINPUTDEVICE mouse{1, 2, 0, hwnd_};
    if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse)))
        throw std::runtime_error("Raw mouse input unavailable");
    if (!hidden)
        ShowWindow(hwnd_, SW_SHOWDEFAULT);
}

Window::~Window() {
    grabMouse(false);
    DestroyWindow(hwnd_);
    UnregisterClassW(kClassName, instance_);
}

bool Window::processMessages() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT)
            open_ = false;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return open_;
}

void Window::waitForMessages() const { WaitMessage(); }

Input Window::takeInput() { return std::exchange(input_, {}); }

UINT Window::width() const {
    RECT rect;
    GetClientRect(hwnd_, &rect);
    return static_cast<UINT>(rect.right - rect.left);
}

UINT Window::height() const {
    RECT rect;
    GetClientRect(hwnd_, &rect);
    return static_cast<UINT>(rect.bottom - rect.top);
}

void Window::setTitle(const std::wstring &title) const { SetWindowTextW(hwnd_, title.c_str()); }

LRESULT CALLBACK Window::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto *self = static_cast<Window *>(reinterpret_cast<const CREATESTRUCTW *>(lParam)->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (auto *self = reinterpret_cast<Window *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA))) {
        return self->handleMessage(message, wParam, lParam);
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void Window::grabMouse(bool on) {
    if (on == grabbed_)
        return;
    grabbed_ = on;
    if (on) {
        RECT r;
        GetClientRect(hwnd_, &r);
        MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT *>(&r), 2);
        ClipCursor(&r);
        SetCursor(nullptr);
    } else {
        ClipCursor(nullptr);
        SetCursor(LoadCursor(nullptr, IDC_ARROW));
    }
}

LRESULT Window::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CLOSE:
        open_ = false; // the owner tears everything down, then destroys the window
        return 0;
    case WM_KEYDOWN:
        if (lParam & (1LL << 30))
            return 0;
        switch (wParam) {
        case VK_ESCAPE:
            if (grabbed_)
                grabMouse(false);
            else
                open_ = false;
            break;
        case VK_SPACE:
            input_.jump = true;
            break;
        case 'E':
            input_.interact = true;
            break;
        case VK_F1:
            input_.help = true;
            break;
        case VK_F2:
            input_.path = true;
            break;
        case VK_F3:
            input_.hud = true;
            break;
        case 'F':
            input_.grab = true;
            break;
        case VK_BACK:
            input_.localReset = true;
            break;
        case 'R':
            input_.reset = true;
            break;
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (grabbed_)
            input_.ripple = true;
        else
            grabMouse(true);
        return 0;
    case WM_KILLFOCUS:
    case WM_ENTERSIZEMOVE:
        grabMouse(false);
        input_ = {};
        return 0;
    case WM_SETCURSOR:
        if (grabbed_) {
            SetCursor(nullptr);
            return TRUE;
        }
        break;
    case WM_INPUT: {
        RAWINPUT raw{};
        UINT size = sizeof(raw);
        if (grabbed_ &&
            GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) ==
                sizeof(raw) &&
            raw.header.dwType == RIM_TYPEMOUSE && !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            input_.dx += float(raw.data.mouse.lLastX);
            input_.dy += float(raw.data.mouse.lLastY);
        }
        return DefWindowProcW(hwnd_, message, wParam, lParam);
    }
    case WM_GETDPISCALEDSIZE: {
        RECT client{};
        if (!IsZoomed(hwnd_) && GetClientRect(hwnd_, &client) &&
            frameSizeForClient(client, static_cast<UINT>(wParam), *reinterpret_cast<SIZE *>(lParam)))
            return TRUE;
        break;
    }
    case WM_DPICHANGED: {
        const auto *suggested = reinterpret_cast<const RECT *>(lParam);
        SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                     suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO *>(lParam)->ptMinTrackSize = {kMinTrackSize, kMinTrackSize};
        return 0;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

std::wstring widen(std::string_view utf8) {
    if (utf8.empty())
        return {};
    const int size = static_cast<int>(utf8.size());
    std::wstring result(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, utf8.data(), size, nullptr, 0)),
                        L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), size, result.data(), static_cast<int>(result.size()));
    return result;
}

std::string narrow(std::wstring_view utf16) {
    if (utf16.empty())
        return {};
    const int size = static_cast<int>(utf16.size());
    std::string result(
        static_cast<std::size_t>(WideCharToMultiByte(CP_UTF8, 0, utf16.data(), size, nullptr, 0, nullptr, nullptr)),
        '\0');
    WideCharToMultiByte(CP_UTF8, 0, utf16.data(), size, result.data(), static_cast<int>(result.size()), nullptr,
                        nullptr);
    return result;
}

std::filesystem::path executableDirectory() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size()) {
            path.resize(length);
            return std::filesystem::path{path}.parent_path();
        }
        path.resize(path.size() * 2); // truncated: retry with a larger buffer
    }
}
