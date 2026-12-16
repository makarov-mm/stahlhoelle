#include "platform/macos/Window.h"
#include "ui/Localization.h"
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL_metal.h>
#include <algorithm>
#include <cstdint>
#include <mach-o/dyld.h>
#include <stdexcept>
#include <utility>

namespace {
NSString *toNSString(std::wstring_view text) {
    if (text.empty())
        return @"";
    NSString *str = [[NSString alloc] initWithBytes:text.data()
                                             length:text.size() * sizeof(wchar_t)
                                           encoding:NSUTF32LittleEndianStringEncoding];
    return str ?: @"";
}

// Decodes UTF-8 into Unicode scalar values, replacing malformed byte sequences with U+FFFD.
std::wstring decodeUtf8(std::string_view text) {
    std::wstring out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const auto b0 = static_cast<unsigned char>(text[i]);
        if (b0 < 0x80u) {
            out.push_back(static_cast<wchar_t>(b0));
            ++i;
            continue;
        }
        std::uint32_t cp = 0;
        std::size_t extra = 0;
        std::uint32_t minCp = 0;
        if ((b0 & 0xE0u) == 0xC0u) {
            cp = b0 & 0x1Fu;
            extra = 1;
            minCp = 0x80u;
        } else if ((b0 & 0xF0u) == 0xE0u) {
            cp = b0 & 0x0Fu;
            extra = 2;
            minCp = 0x800u;
        } else if ((b0 & 0xF8u) == 0xF0u) {
            cp = b0 & 0x07u;
            extra = 3;
            minCp = 0x10000u;
        } else {
            out.push_back(L'\uFFFD');
            ++i;
            continue;
        }
        // Consume only the prefix. A non-continuation byte starts the next character.
        ++i;
        while (extra && i < text.size()) {
            const auto bk = static_cast<unsigned char>(text[i]);
            if ((bk & 0xC0u) != 0x80u)
                break;
            cp = (cp << 6u) | (bk & 0x3Fu);
            ++i;
            --extra;
        }
        if (extra || cp < minCp || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
            out.push_back(L'\uFFFD');
            continue;
        }
        out.push_back(static_cast<wchar_t>(cp));
    }
    return out;
}
} // namespace

struct Window::ProgressSurface {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    CAMetalLayer *layer{};
    id<MTLBuffer> staging;
};

std::filesystem::path resourceDirectory() {
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    if (_NSGetExecutablePath(path.data(), &size))
        throw std::runtime_error("Cannot locate executable");
    return std::filesystem::canonical(path.c_str()).parent_path().parent_path() / "Resources";
}
std::wstring widen(std::string_view text) { return decodeUtf8(text); }

Window::Window(std::wstring_view title, int width, int height, bool hidden, bool startFullscreen)
    : width_(static_cast<unsigned>(width)), height_(static_cast<unsigned>(height)) {
    if (hidden)
        return; // captures render to an offscreen Metal texture
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
        throw std::runtime_error(SDL_GetError());
    const SDL_WindowFlags flags =
        SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | (startFullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    @autoreleasepool {
        window_ = SDL_CreateWindow(toNSString(title).UTF8String, width, height, flags);
        if (!window_) {
            std::string error = SDL_GetError();
            SDL_Quit();
            throw std::runtime_error(error);
        }
        view_ = SDL_Metal_CreateView(window_);
        if (!view_) {
            std::string error = SDL_GetError();
            SDL_DestroyWindow(window_);
            window_ = nullptr;
            SDL_Quit();
            throw std::runtime_error(error);
        }
        SDL_ShowWindow(window_);
        SDL_SyncWindow(window_);
        progress_ = std::make_unique<ProgressSurface>();
        progress_->layer = (__bridge CAMetalLayer *)SDL_Metal_GetLayer(view_);
        progress_->device = MTLCreateSystemDefaultDevice();
        if (progress_->device && progress_->layer) {
            progress_->queue = [progress_->device newCommandQueue];
            progress_->layer.device = progress_->device;
            progress_->layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
            progress_->layer.framebufferOnly = NO;
        }
        // The focus arrives some time after the window opens, later still through the full-screen transition.
        captureOnFocus_ = true;
        processMessages();
    }
}

Window::~Window() {
    if (pad_)
        SDL_CloseGamepad(pad_);
    @autoreleasepool {
        progress_.reset();
        if (view_)
            SDL_Metal_DestroyView(view_);
        if (window_) {
            SDL_DestroyWindow(window_);
            SDL_Quit();
        }
    }
}

void *Window::metalLayer() const { return view_ ? SDL_Metal_GetLayer(view_) : nullptr; }
unsigned Window::width() const { return width_; }
unsigned Window::height() const { return height_; }
bool Window::minimized() const { return window_ && (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED); }
bool Window::captured() const { return window_ && SDL_GetWindowRelativeMouseMode(window_); }
bool Window::keyHeld(int code) const {
    if (!window_ || SDL_GetKeyboardFocus() != window_)
        return false;
    const auto *keys = SDL_GetKeyboardState(nullptr);
    if (code == 1)
        return SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK;
    if (code == 17)
        return keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL];
    if (code == 16)
        return keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
    if (code == 9)
        return keys[SDL_SCANCODE_TAB];
    if (code == 32)
        return keys[SDL_SCANCODE_SPACE];
    return code >= 'A' && code <= 'Z' && keys[SDL_SCANCODE_A + code - 'A'];
}
SDL_Gamepad *Window::gamepad() {
    if (!window_ || SDL_GetKeyboardFocus() != window_)
        return nullptr;
    if (pad_ && !SDL_GamepadConnected(pad_)) {
        SDL_CloseGamepad(pad_);
        pad_ = nullptr;
    }
    if (!pad_ && SDL_GetTicks() >= nextProbe_) {
        nextProbe_ = SDL_GetTicks() + 1000;
        int n = 0;
        auto *ids = SDL_GetGamepads(&n);
        if (n > 0)
            pad_ = SDL_OpenGamepad(ids[0]);
        SDL_free(ids);
    }
    return pad_;
}
// Without the focus the request stays pending: processMessages() and the focus event repeat it.
void Window::captureMouseIfFocused() {
    if (!window_)
        return;
    if (SDL_GetKeyboardFocus() == window_)
        SDL_SetWindowRelativeMouseMode(window_, true);
    captureOnFocus_ = !captured();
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
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        if (captureOnFocus_)
            captureMouseIfFocused();
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        SDL_SetWindowRelativeMouseMode(window_, false);
        wheelRemainder_ = 0.f;
        input_ = {};
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        const float dy = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
        wheelRemainder_ += dy;
        const int steps = static_cast<int>(wheelRemainder_);
        wheelRemainder_ -= static_cast<float>(steps);
        input_.wheel += steps;
        break;
    }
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
                captureMouseIfFocused();
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        if (e.key.repeat && e.key.scancode != SDL_SCANCODE_UP && e.key.scancode != SDL_SCANCODE_DOWN &&
            e.key.scancode != SDL_SCANCODE_LEFT && e.key.scancode != SDL_SCANCODE_RIGHT &&
            e.key.scancode != SDL_SCANCODE_EQUALS && e.key.scancode != SDL_SCANCODE_MINUS &&
            e.key.scancode != SDL_SCANCODE_KP_PLUS && e.key.scancode != SDL_SCANCODE_KP_MINUS &&
            e.key.scancode != SDL_SCANCODE_PAGEUP && e.key.scancode != SDL_SCANCODE_PAGEDOWN)
            break;
        if (e.key.scancode >= SDL_SCANCODE_A && e.key.scancode <= SDL_SCANCODE_Z)
            input_.press('A' + e.key.scancode - SDL_SCANCODE_A);
        switch (e.key.scancode) {
        case SDL_SCANCODE_TAB:
            input_.press(9);
            break;
        case SDL_SCANCODE_LSHIFT:
        case SDL_SCANCODE_RSHIFT:
            input_.press(16);
            break;
        case SDL_SCANCODE_F6:
            input_.quickSave = true;
            break;
        case SDL_SCANCODE_F9:
            input_.quickLoad = true;
            break;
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
            input_.press(32);
            input_.jump = true;
            break;
        case SDL_SCANCODE_E:
            input_.use = true;
            break;
        case SDL_SCANCODE_Q:
            input_.quickSwap = true;
            break;
        case SDL_SCANCODE_F:
            input_.focusPick = true;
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
        case SDL_SCANCODE_F5:
            input_.photo = true;
            break;
        case SDL_SCANCODE_F12:
            input_.snapshot = true;
            break;
        case SDL_SCANCODE_EQUALS:
        case SDL_SCANCODE_KP_PLUS:
        case SDL_SCANCODE_PAGEUP:
            input_.zoom = -1;
            break;
        case SDL_SCANCODE_MINUS:
        case SDL_SCANCODE_KP_MINUS:
        case SDL_SCANCODE_PAGEDOWN:
            input_.zoom = 1;
            break;
        default:
            if (e.key.scancode >= SDL_SCANCODE_1 && e.key.scancode <= SDL_SCANCODE_8)
                input_.weapon = 1 + e.key.scancode - SDL_SCANCODE_1;
        }
    }
}
bool Window::processMessages() {
    if (window_) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            event(e);
        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(window_, &w, &h);
        if (w > 0 && h > 0) {
            width_ = static_cast<unsigned>(w);
            height_ = static_cast<unsigned>(h);
        }
        if (open_ && captureOnFocus_)
            captureMouseIfFocused();
    }
    return open_;
}
void Window::waitForMessages() {
    SDL_Event e;
    if (SDL_WaitEvent(&e))
        event(e);
}
Input Window::takeInput() { return std::exchange(input_, {}); }
void Window::setTitle(const std::wstring &title) const {
    if (window_) {
        @autoreleasepool {
            SDL_SetWindowTitle(window_, toNSString(title).UTF8String);
        }
    }
}

void Window::paintProgress() {
    if (!window_ || !progress_ || !progress_->device || !progress_->queue || !progress_->layer)
        return;
    int pixelW = 0, pixelH = 0;
    SDL_GetWindowSizeInPixels(window_, &pixelW, &pixelH);
    if (pixelW <= 0 || pixelH <= 0)
        return;
    width_ = static_cast<unsigned>(pixelW);
    height_ = static_cast<unsigned>(pixelH);

    @autoreleasepool {
        CAMetalLayer *layer = progress_->layer;
        if (!layer.device)
            layer.device = progress_->device;
        layer.displaySyncEnabled = NO;
        layer.drawableSize = CGSizeMake(width_, height_);
        id<CAMetalDrawable> drawable = [layer nextDrawable];
        if (!drawable)
            return;

        const NSUInteger texW = drawable.texture.width;
        const NSUInteger texH = drawable.texture.height;
        if (!texW || !texH)
            return;
        const size_t pitch = (texW * 4 + 255) & ~size_t(255);
        const size_t totalBytes = pitch * texH;
        if (!progress_->staging || progress_->staging.length < totalBytes) {
            progress_->staging = [progress_->device newBufferWithLength:totalBytes
                                                                options:MTLResourceStorageModeShared];
            if (!progress_->staging)
                return;
        }

        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
        const uint32_t bitmapInfo =
            static_cast<uint32_t>(kCGImageAlphaPremultipliedFirst) | static_cast<uint32_t>(kCGBitmapByteOrder32Little);
        CGContextRef ctx = CGBitmapContextCreate(progress_->staging.contents, texW, texH, 8, pitch, space, bitmapInfo);
        if (!ctx) {
            CGColorSpaceRelease(space);
            return;
        }
        CGContextSetShouldAntialias(ctx, true);
        CGContextSetShouldSmoothFonts(ctx, true);

        const int width = static_cast<int>(texW);
        const int height = static_cast<int>(texH);
        const auto fillTopRect = [&](int left, int top, int w, int h, int r, int g, int b) {
            if (w <= 0 || h <= 0)
                return;
            CGContextSetRGBFillColor(ctx, r / 255.0, g / 255.0, b / 255.0, 1.0);
            CGContextFillRect(ctx, CGRectMake(left, double(height) - top - h, w, h));
        };

        fillTopRect(0, 0, width, height, 10, 9, 8);
        // The bar: a bronze frame a third of the window wide, filled from the left.
        const int scale = std::max(1, (height + 540) / 1080);
        const int barWidth = width / 3;
        const int barHeight = std::max(10 * scale, height / 60);
        const int left = (width - barWidth) / 2;
        const int top = height * 58 / 100;
        const int border = 3 * scale;
        const int gap = scale;
        fillTopRect(left - border, top - border, barWidth + border * 2, barHeight + border * 2, 120, 60, 18);
        fillTopRect(left - gap, top - gap, barWidth + gap * 2, barHeight + gap * 2, 10, 9, 8);
        fillTopRect(left, top, static_cast<int>(float(barWidth) * std::clamp(loading_, 0.f, 1.f)), barHeight, 255, 204,
                    107);

        const auto write = [&](std::wstring_view text, double fontSize, int topY, int r, int g, int b) {
            if (text.empty())
                return;
            NSString *str = toNSString(text);
            CTFontRef font = CTFontCreateWithName(CFSTR("Menlo-Bold"), fontSize, nullptr);
            if (!font)
                return;
            const CGFloat comps[]{r / 255.0, g / 255.0, b / 255.0, 1.0};
            CGColorRef color = CGColorCreate(space, comps);
            NSDictionary *attrs = @{
                (__bridge id)kCTFontAttributeName : (__bridge id)font,
                (__bridge id)kCTForegroundColorAttributeName : (__bridge id)color,
            };
            NSAttributedString *attrStr = [[NSAttributedString alloc] initWithString:str attributes:attrs];
            CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attrStr);
            if (line) {
                CGFloat ascent = 0, descent = 0, leading = 0;
                const double lineWidth = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
                CGContextSetTextPosition(ctx, (double(width) - lineWidth) * 0.5, double(height) - topY - ascent);
                CTLineDraw(line, ctx);
                CFRelease(line);
            }
            CGColorRelease(color);
            CFRelease(font);
        };

        write(L"STAHLHÖLLE", height / 10.5, height * 36 / 100, 255, 204, 107);
        write(loadingText_, std::max(14.0 * scale, height / 52.0), top + barHeight + height / 40, 150, 112, 70);

        CGContextRelease(ctx);
        CGColorSpaceRelease(space);

        id<MTLCommandBuffer> cmd = [progress_->queue commandBuffer];
        id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
        [blit copyFromBuffer:progress_->staging
                sourceOffset:0
           sourceBytesPerRow:pitch
         sourceBytesPerImage:totalBytes
                  sourceSize:MTLSizeMake(texW, texH, 1)
                   toTexture:drawable.texture
            destinationSlice:0
            destinationLevel:0
           destinationOrigin:MTLOriginMake(0, 0, 0)];
        [blit endEncoding];
        [cmd presentDrawable:drawable];
        [cmd commit];
        [cmd waitUntilCompleted];
    }
}

void Window::showProgress(float fraction, std::wstring_view what) {
    if (!window_)
        return;
    loading_ = std::clamp(fraction, 0.f, 1.f);
    loadingText_ = what;
    processMessages();
    input_ = {}; // keys pressed while loading are not meant for the game
    if (open_)
        paintProgress();
}

void Window::endProgress() {
    loading_ = -1.f;
    loadingText_.clear();
    if (progress_)
        progress_->staging = nil;
}

void Window::warnSave(const char *message) const {
    @autoreleasepool {
        NSString *safe = toNSString(decodeUtf8(message ? message : ""));
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Stahlhölle", safe.UTF8String, window_);
    }
}

void showError(std::string_view message) {
    @autoreleasepool {
        NSString *safe = toNSString(decodeUtf8(message));
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Stahlhölle", safe.UTF8String, nullptr);
    }
}
bool Window::confirmRestart(Language language) {
    const auto question = translate("RESTART AND OVERWRITE SAVED PROGRESS?", language);
    const auto cancel = translate("CANCEL", language);
    const auto restart = translate("RESTART", language);
    const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, cancel.c_str()},
                                                {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, restart.c_str()}};
    const SDL_MessageBoxData dialog{
        SDL_MESSAGEBOX_WARNING, window_, "Stahlhölle", question.c_str(), 2, buttons, nullptr};
    int id = 0;
    return SDL_ShowMessageBox(&dialog, &id) && id == 1;
}
