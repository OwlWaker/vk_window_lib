#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <cmath>
#include <optional>

#define GLFW_EXPOSE_NATIVE_COCOA
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <vk_window_lib/errors.hpp>

#include "input.hpp"
#include "platform/window.hpp"

namespace vk_window_lib
{

void* GetNativeWindowHandle(GLFWwindow* window)
{
    return CallWindowApi("glfwGetCocoaWindow", &glfwGetCocoaWindow, window);
}

float GetClientCoordinateScale(GLFWwindow*)
{
    return 1.0f;
}
float GetScreenCoordinateScale()
{
    return 1.0f;
}

void SetNativeClientSize(GLFWwindow* window, int width, int height)
{
    CallWindowApi("glfwSetWindowSize", &glfwSetWindowSize, window, width, height);
}

void SetNativeClientPosition(GLFWwindow* window, int x, int y)
{
    CallWindowApi("glfwSetWindowPos", &glfwSetWindowPos, window, x, y);
}

void SetNativeSizeLimits(GLFWwindow* window, const Window::SizeLimits& limits)
{
    const Window::SizeLimits::Extent minimum = limits.minimum.value_or(Window::SizeLimits::Extent{1, 1});
    const Window::SizeLimits::Extent maximum = limits.maximum.value_or(Window::SizeLimits::Extent{GLFW_DONT_CARE, GLFW_DONT_CARE});
    CallWindowApi("glfwSetWindowSizeLimits", &glfwSetWindowSizeLimits, window, minimum.width, minimum.height, maximum.width, maximum.height);
}

void BackdropRelease::operator()(void* view) const noexcept
{
    if (!view) return;

    [(NSView*)view removeFromSuperview];
    [(id)view release];
}

Color GetNativeWindowBackground(GLFWwindow* glfw_window)
{
    @autoreleasepool
    {
        NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));
        __block std::optional<Color> background;
        [window.effectiveAppearance performAsCurrentDrawingAppearance:^{
          NSColor* rgb = [window.backgroundColor colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
          if (rgb)
          {
              background = MakeColor(static_cast<float>(rgb.redComponent), static_cast<float>(rgb.greenComponent),
                                     static_cast<float>(rgb.blueComponent), static_cast<float>(rgb.alphaComponent));
          }
        }];

        if (!background) throw WindowError("Cannot convert the native window background to sRGB");

        return *background;
    }
}

void ConfigureWindowStyle(GLFWwindow* glfw_window, const Window::Options& options)
{
    NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));
    NSWindowStyleMask mask = window.styleMask;

    if (options.full_size_content) mask |= NSWindowStyleMaskFullSizeContentView;

    else mask &= ~NSWindowStyleMaskFullSizeContentView;

    window.styleMask = mask;

    if (!options.transparent) window.backgroundColor = NSColor.windowBackgroundColor;

    // Show the window background before the first drawable is presented.
    [window.effectiveAppearance performAsCurrentDrawingAppearance:^{
      window.contentView.layer.backgroundColor = window.backgroundColor.CGColor;
    }];

    NSWindowTitleVisibility title_visibility = NSWindowTitleHidden;

    if (options.title_visible) title_visibility = NSWindowTitleVisible;

    window.titleVisibility = title_visibility;
    window.titlebarAppearsTransparent = options.titlebar_transparent;
    window.hasShadow = options.shadow;

    // Changing styleMask may recreate the standard buttons, so hidden state must be applied afterwards.
    const BOOL hide_controls = !options.window_controls_visible;

    [[window standardWindowButton:NSWindowCloseButton] setHidden:hide_controls];
    [[window standardWindowButton:NSWindowMiniaturizeButton] setHidden:hide_controls];
    [[window standardWindowButton:NSWindowZoomButton] setHidden:hide_controls];
    NSWindowCollectionBehavior behavior = window.collectionBehavior;
    behavior &=
        ~(NSWindowCollectionBehaviorFullScreenPrimary | NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorFullScreenNone);

    if (options.allow_fullscreen) behavior |= NSWindowCollectionBehaviorFullScreenPrimary;

    else behavior |= NSWindowCollectionBehaviorFullScreenNone;

    window.collectionBehavior = behavior;
}

static NSVisualEffectMaterial ToNativeMaterial(Window::Backdrop::Material material)
{
    switch (material)
    {
    case Window::Backdrop::Material::Titlebar: return NSVisualEffectMaterialTitlebar;
    case Window::Backdrop::Material::Selection: return NSVisualEffectMaterialSelection;
    case Window::Backdrop::Material::Menu: return NSVisualEffectMaterialMenu;
    case Window::Backdrop::Material::Popover: return NSVisualEffectMaterialPopover;
    case Window::Backdrop::Material::Sidebar: return NSVisualEffectMaterialSidebar;
    case Window::Backdrop::Material::HeaderView: return NSVisualEffectMaterialHeaderView;
    case Window::Backdrop::Material::Sheet: return NSVisualEffectMaterialSheet;
    case Window::Backdrop::Material::WindowBackground: return NSVisualEffectMaterialWindowBackground;
    case Window::Backdrop::Material::HudWindow: return NSVisualEffectMaterialHUDWindow;
    case Window::Backdrop::Material::FullScreenUI: return NSVisualEffectMaterialFullScreenUI;
    case Window::Backdrop::Material::ToolTip: return NSVisualEffectMaterialToolTip;
    case Window::Backdrop::Material::ContentBackground: return NSVisualEffectMaterialContentBackground;
    case Window::Backdrop::Material::UnderPageBackground: return NSVisualEffectMaterialUnderPageBackground;
    case Window::Backdrop::Material::LiquidGlass:
    case Window::Backdrop::Material::UnderWindowBackground: return NSVisualEffectMaterialUnderWindowBackground;
    case Window::Backdrop::Material::None:
    case Window::Backdrop::Material::Count: break;
    }
    throw ArgumentError("Expected a drawable backdrop material");
}

static NSVisualEffectState ToNativeState(Window::Backdrop::State state)
{
    switch (state)
    {
    case Window::Backdrop::State::Active: return NSVisualEffectStateActive;
    case Window::Backdrop::State::Inactive: return NSVisualEffectStateInactive;
    case Window::Backdrop::State::FollowsWindowActiveState: return NSVisualEffectStateFollowsWindowActiveState;
    case Window::Backdrop::State::Count: break;
    }
    throw ArgumentError("Invalid backdrop state");
}

static CGFloat ClampBackdropRadius(float radius)
{
    return static_cast<CGFloat>(std::clamp(radius, 0.0f, 1024.0f));
}

// Creates a resizable rounded alpha mask and returns an owning reference.
static NSImage* CreateRoundedBackdropMask(CGFloat radius)
{
    const CGFloat diameter = radius * 2.0 + 1.0;
    NSImage* image = [[NSImage alloc] initWithSize:NSMakeSize(diameter, diameter)];
    [image lockFocus];
    [[NSColor blackColor] setFill];
    [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(0, 0, diameter, diameter) xRadius:radius yRadius:radius] fill];
    [image unlockFocus];
    image.capInsets = NSEdgeInsetsMake(radius, radius, radius, radius);
    image.resizingMode = NSImageResizingModeStretch;
    return image;
}

Window::BackdropSupport GetNativeBackdropSupport(Window::Backdrop::Material material)
{
    using Effect = Window::BackdropSupport::Effect;
    if (material == Window::Backdrop::Material::None) return {};
#if defined(MAC_OS_VERSION_26_0)
    if (material == Window::Backdrop::Material::LiquidGlass)
    {
        if (@available(macOS 26.0, *))
        {
            Window::BackdropSupport support{.effect = Effect::LiquidGlass, .corner_radius = true, .clear_glass = true, .tint = true};
#if defined(MAC_OS_VERSION_27_0)
            if (@available(macOS 27.0, *)) support.interactive = true;
#endif
            return support;
        }
    }
#endif
    return {.effect = Effect::VisualEffect, .within_window = true, .state = true, .emphasized = true, .corner_radius = true};
}

static void* CreateWindowBackdrop(GLFWwindow* glfw_window, const Window::Backdrop& backdrop)
{
    if (backdrop.material == Window::Backdrop::Material::None) return nullptr;

    @autoreleasepool
    {
        NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));
        NSView* content = window.contentView;
        NSView* host = content.superview;

        if (!host) return nullptr;

        NSView* view = nil;

#if defined(MAC_OS_VERSION_26_0)
        if (backdrop.material == Window::Backdrop::Material::LiquidGlass)
        {
            if (@available(macOS 26.0, *))
            {
                NSGlassEffectView* glass = [[NSGlassEffectView alloc] initWithFrame:content.frame];
                NSGlassEffectViewStyle style = NSGlassEffectViewStyleRegular;

                if (backdrop.clear_glass) style = NSGlassEffectViewStyleClear;

                glass.style = style;
                glass.cornerRadius = ClampBackdropRadius(backdrop.corner_radius);

                if (backdrop.tint)
                {
                    const Color& tint = *backdrop.tint;
                    glass.tintColor = [NSColor colorWithSRGBRed:tint.r green:tint.g blue:tint.b alpha:tint.a];
                }

#if defined(MAC_OS_VERSION_27_0)
                if (@available(macOS 27.0, *)) glass.effectIsInteractive = backdrop.interactive;
#endif
                glass.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
                view = glass;
            }
        }
#endif

        // Liquid Glass falls back to a window-wide background material on older systems or where the build SDK does not support it.
        if (!view)
        {
            NSVisualEffectView* effect = [[NSVisualEffectView alloc] initWithFrame:content.frame];
            effect.material = ToNativeMaterial(backdrop.material);

            effect.blendingMode = NSVisualEffectBlendingModeBehindWindow;

            if (backdrop.within_window) effect.blendingMode = NSVisualEffectBlendingModeWithinWindow;
            effect.state = ToNativeState(backdrop.state);
            effect.emphasized = backdrop.emphasized;
            effect.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

            const CGFloat radius = ClampBackdropRadius(backdrop.corner_radius);

            if (radius > 0)
            {
                NSImage* mask = CreateRoundedBackdropMask(radius);
                effect.maskImage = mask;
                [mask release];
            }
            view = effect;
        }

        if (!view) return nullptr;

        [host addSubview:view positioned:NSWindowBelow relativeTo:content];
        return view;
    }
}

void ApplyNativeBackdrop(GLFWwindow* window, const Window::Backdrop& backdrop, std::unique_ptr<void, BackdropRelease>& current)
{
    std::unique_ptr<void, BackdropRelease> next(CreateWindowBackdrop(window, backdrop));

    if (!next && backdrop.material != Window::Backdrop::Material::None) throw WindowError("Cannot create the window backdrop");

    current = std::move(next);
}

bool IsNativeWindowFullscreen(GLFWwindow* glfw_window)
{
    return (static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window)).styleMask & NSWindowStyleMaskFullScreen) != 0;
}

static Rect ScreenRect(CGFloat desktop_top, NSRect rect)
{
    return Rect{static_cast<float>(NSMinX(rect)), static_cast<float>(desktop_top - NSMaxY(rect)), static_cast<float>(NSWidth(rect)),
                static_cast<float>(NSHeight(rect))};
}

std::vector<Application::Display> QueryNativeDisplays()
{
    @autoreleasepool
    {
        NSArray<NSScreen*>* screens = NSScreen.screens;
        std::vector<Application::Display> displays;
        displays.reserve(screens.count);
        const CGFloat desktop_top = NSMaxY(screens.firstObject.frame);
        for (NSScreen* screen in screens)
        {
            Application::Display display{};
            const char* name = screen.localizedName.UTF8String;

            if (name) display.name = name;

            display.bounds = ScreenRect(desktop_top, screen.frame);
            display.work_area = ScreenRect(desktop_top, screen.visibleFrame);
            const float scale = static_cast<float>(screen.backingScaleFactor);
            display.scale = {scale, scale};
            NSNumber* number = [screen.deviceDescription objectForKey:@"NSScreenNumber"];
            CGDisplayModeRef mode = CGDisplayCopyDisplayMode(number.unsignedIntValue);
            if (mode)
            {
                const int rate = static_cast<int>(std::round(CGDisplayModeGetRefreshRate(mode)));

                if (rate > 0) display.refresh_rate = rate;

                CGDisplayModeRelease(mode);
            }
            displays.push_back(std::move(display));
        }
        return displays;
    }
}

void SetNativeWindowFullscreen(GLFWwindow* glfw_window, std::size_t, bool enabled)
{
    NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));

    if (IsNativeWindowFullscreen(glfw_window) != enabled) [window toggleFullScreen:nil];
}

bool IsNativeWindowLiveResizing(GLFWwindow* glfw_window)
{
    return [static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window)) inLiveResize];
}

float GetNativeDisplayScale(GLFWwindow* glfw_window)
{
    return static_cast<float>([(NSWindow*)GetNativeWindowHandle(glfw_window) backingScaleFactor]);
}
}
