#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <optional>

#include <vk_window_lib/errors.hpp>

#include "platform.hpp"

namespace vk_window_lib
{

void ObjcRelease::operator()(void* object) const noexcept
{
    [(id)object release];
}

void BackdropRelease::operator()(void* view) const noexcept
{
    if (!view) return;

    [(NSView*)view removeFromSuperview];
    [(id)view release];
}

Color GetNativeWindowBackground(void* native_window)
{
    @autoreleasepool
    {
        NSWindow* window = static_cast<NSWindow*>(native_window);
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

void ConfigureWindowStyle(void* native_window, const Window::Options& options)
{
    NSWindow* window = static_cast<NSWindow*>(native_window);
    auto mask = window.styleMask;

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
    auto behavior = window.collectionBehavior;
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
    case Window::Backdrop::Material::Glass:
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

void* CreateWindowBackdrop(void* native_window, const Window::Backdrop& backdrop)
{
    if (backdrop.material == Window::Backdrop::Material::None) return nullptr;

    @autoreleasepool
    {
        NSWindow* window = static_cast<NSWindow*>(native_window);
        NSView* content = window.contentView;
        NSView* host = content.superview;

        if (!host) return nullptr;

        NSView* view = nil;

#if defined(MAC_OS_VERSION_26_0)
        if (backdrop.material == Window::Backdrop::Material::Glass)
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

        // Glass falls back to a window-wide background material on older systems or where the build SDK does not support it.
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

bool IsNativeWindowFullscreen(void* native_window)
{
    return (static_cast<NSWindow*>(native_window).styleMask & NSWindowStyleMaskFullScreen) != 0;
}

bool IsNativeWindowLiveResizing(void* native_window)
{
    return [static_cast<NSWindow*>(native_window) inLiveResize];
}

bool IsPreciseScrollEvent()
{
    NSEvent* event = NSApp.currentEvent;
    return event.type == NSEventTypeScrollWheel && event.hasPreciseScrollingDeltas;
}

bool TryGetPointerEventPosition(void* native_window, double& x, double& y)
{
    NSWindow* window = (__bridge NSWindow*)native_window;
    NSEvent* event = NSApp.currentEvent;
    if (!event || event.window != window ||
        (event.type != NSEventTypeLeftMouseDown && event.type != NSEventTypeLeftMouseUp && event.type != NSEventTypeRightMouseDown &&
         event.type != NSEventTypeRightMouseUp && event.type != NSEventTypeOtherMouseDown && event.type != NSEventTypeOtherMouseUp &&
         event.type != NSEventTypeScrollWheel))
    {
        return false;
    }
    // AppKit measures content positions from the bottom up; convert them to a top-left window origin here.
    NSView* view = window.contentView;
    const NSPoint point = [view convertPoint:event.locationInWindow fromView:nil];
    x = point.x;

    if (view.isFlipped) y = point.y;
    else y = NSHeight(view.bounds) - point.y;

    return true;
}

float GetNativeDisplayScale(void* native_window)
{
    return static_cast<float>([(NSWindow*)native_window backingScaleFactor]);
}

bool BeginNativeWindowDrag(void* native_window)
{
    NSWindow* window = static_cast<NSWindow*>(native_window);
    NSEvent* event = NSApp.currentEvent;

    if (IsNativeWindowFullscreen(native_window) || event.type != NSEventTypeLeftMouseDown || event.window != window) return false;

    [window performWindowDragWithEvent:event];
    return true;
}

bool IsCurrentEventDoubleClick(void* native_window)
{
    NSWindow* window = static_cast<NSWindow*>(native_window);
    NSEvent* event = NSApp.currentEvent;
    return event && event.type == NSEventTypeLeftMouseDown && event.window == window && event.clickCount >= 2;
}

void PerformNativeTitlebarDoubleClick(void* native_window)
{
    NSWindow* window = static_cast<NSWindow*>(native_window);

    if (IsNativeWindowFullscreen(native_window)) return;

    NSString* action = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleActionOnDoubleClick"];

    if ([action isEqualToString:@"None"]) return;

    if ([action isEqualToString:@"Minimize"]) [window miniaturize:nil];

    else [window zoom:nil];
}

MetalLayer CreateWindowMetalLayer(void* native_window)
{
    @autoreleasepool
    {
        NSView* view = [(NSWindow*)native_window contentView];

        if (!view) throw WindowError("The window has no content view");

        MetalLayer owner([[CAMetalLayer alloc] init]);
        auto* layer = (CAMetalLayer*)owner.get();

        if (!layer) throw WindowError("Cannot create the CAMetalLayer");

        layer.contentsScale = GetNativeDisplayScale(native_window);
        // Keep using the original content view so GLFW still receives its input events.
        view.wantsLayer = YES;
        view.layer = layer;
        return owner;
    }
}

void ConfigureMetalLayer(void* native_layer, bool transparent)
{
    CAMetalLayer* layer = (CAMetalLayer*)native_layer;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm_sRGB;
    // Created drawables are the canvas conversion target, so access beyond render attachments must be allowed.
    layer.framebufferOnly = NO;
    layer.opaque = !transparent;
}

void PreserveMetalLayerContentsSize(void* native_layer)
{
    // MoltenVK resets contentsGravity to stretch when creating a swapchain.
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    static_cast<CAMetalLayer*>(native_layer).contentsGravity = kCAGravityTopLeft;
    [CATransaction commit];
}

void SetMetalLayerSize(void* native_layer, int width, int height, void* native_window)
{
    CAMetalLayer* layer = (CAMetalLayer*)native_layer;

    CGSize drawable_size = CGSizeZero;

    if (width > 0 && height > 0) drawable_size = CGSizeMake(width, height);

    layer.contentsScale = GetNativeDisplayScale(native_window);
    layer.drawableSize = drawable_size;
}

}
