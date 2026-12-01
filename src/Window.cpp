#include "Window.h"

#include <hidusage.h>

#include <stdexcept>
#include <utility>

namespace {

constexpr wchar_t kClassName[] = L"UndertowStationWindow";
constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;
constexpr LONG kMinTrackSize = 160;            // keeps the swapchain from degenerating
constexpr LPARAM kKeyRepeat = LPARAM{1} << 30; // WM_KEYDOWN: the key was already down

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

    // The destructor does not run if the constructor throws.
    try {
        const std::wstring caption{title};
        CreateWindowExW(0, kClassName, caption.c_str(), kStyle, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                        CW_USEDEFAULT, nullptr, nullptr, instance_, this); // windowProc sets hwnd_
        if (!hwnd_)
            throw std::runtime_error("CreateWindowExW failed");
        // Windows has now picked the startup monitor. Only the non-client frame scales with its DPI.
        SIZE frame{};
        if (!frameSizeForClient({0, 0, width, height}, GetDpiForWindow(hwnd_), frame) ||
            !SetWindowPos(hwnd_, nullptr, 0, 0, frame.cx, frame.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE))
            throw std::runtime_error("Could not set the initial client size");
        const RAWINPUTDEVICE mouse{.usUsagePage = HID_USAGE_PAGE_GENERIC,
                                   .usUsage = HID_USAGE_GENERIC_MOUSE,
                                   .dwFlags = 0,
                                   .hwndTarget = hwnd_};
        if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse)))
            throw std::runtime_error("Raw mouse input unavailable");
    } catch (...) {
        destroy();
        throw;
    }
    if (!hidden)
        ShowWindow(hwnd_, SW_SHOWDEFAULT);
}

Window::~Window() { destroy(); }

void Window::destroy() noexcept {
    grabMouse(false);
    if (hwnd_)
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
    RECT rect{};
    GetClientRect(hwnd_, &rect);
    return static_cast<UINT>(rect.right - rect.left);
}

UINT Window::height() const {
    RECT rect{};
    GetClientRect(hwnd_, &rect);
    return static_cast<UINT>(rect.bottom - rect.top);
}

bool Window::confirmRestart() {
    const bool captured = grabbed_;
    grabMouse(false);
    const int choice = MessageBoxW(hwnd_, L"Start again at the intake and replace your saved progress?",
                                   L"Restart Undertow", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION);
    if (captured && GetForegroundWindow() == hwnd_)
        grabMouse(true);
    return choice == IDYES;
}
void Window::setTitle(const std::wstring &title) const { SetWindowTextW(hwnd_, title.c_str()); }

LRESULT CALLBACK Window::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto *self = static_cast<Window *>(reinterpret_cast<const CREATESTRUCTW *>(lParam)->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto *self = reinterpret_cast<Window *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self)
        return DefWindowProcW(hwnd, message, wParam, lParam);
    const LRESULT result = self->handleMessage(message, wParam, lParam);
    if (message == WM_NCDESTROY) { // the last message: the handle is gone
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
    }
    return result;
}

void Window::grabMouse(bool on) {
    if (on == grabbed_)
        return;
    grabbed_ = on;
    if (on) {
        RECT r{};
        GetClientRect(hwnd_, &r);
        MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT *>(&r), 2);
        ClipCursor(&r);
        SetCursor(nullptr);
    } else {
        ClipCursor(nullptr);
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }
}

void Window::onKeyDown(WPARAM key) {
    switch (key) {
    case VK_ESCAPE:
        // Gives the mouse back and opens the menu, or leaves a page of it.
        grabMouse(false);
        input_.back = true;
        break;
    case VK_RETURN:
        input_.accept = true;
        break;
    case VK_UP:
        input_.step = -1;
        break;
    case VK_DOWN:
        input_.step = 1;
        break;
    case VK_SPACE:
        input_.jump = true;
        break;
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
        input_.weapon = static_cast<int>(key - '0');
        break;
    case 'M':
        input_.audio = true;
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
    case 'R':
        input_.reset = true;
        break;
    default:
        break;
    }
}

LRESULT Window::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CLOSE:
        open_ = false; // the owner tears everything down, then destroys the window
        return 0;
    case WM_KEYDOWN:
        if (!(lParam & kKeyRepeat))
            onKeyDown(wParam);
        return 0;
    case WM_LBUTTONDOWN:
        if (grabbed_)
            input_.fire = true;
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
        // Relative mouse motion for mouse look. Larger packets come from other devices and are not read.
        RAWINPUT raw{};
        UINT size = sizeof(raw);
        if (grabbed_ &&
            GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) !=
                static_cast<UINT>(-1) &&
            raw.header.dwType == RIM_TYPEMOUSE && !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            input_.dx += float(raw.data.mouse.lLastX);
            input_.dy += float(raw.data.mouse.lLastY);
        }
        break; // DefWindowProc releases the packet
    }
    case WM_GETDPISCALEDSIZE: {
        // Keep the client area, not the frame, at the same pixel size on a monitor with another DPI.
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
    default:
        break;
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
