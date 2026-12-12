#import <AppKit/AppKit.h>

#include "input.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"

namespace vk_window_lib
{
bool IsNativeMouseButtonSupported(Input::MouseButton) noexcept
{
    return true;
}

void TouchObserverRelease::operator()(void* observer) const noexcept
{
    [NSEvent removeMonitor:(id)observer];
    [(id)observer release];
}

std::unique_ptr<void, TouchObserverRelease> ObserveNativeTouchInput(GLFWwindow* glfw_window)
{
    @autoreleasepool
    {
        NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));
        NSView* view = window.contentView;
        view.allowedTouchTypes |= NSTouchTypeMaskIndirect;
        view.wantsRestingTouches = YES;
        NSMutableDictionary* identities = [NSMutableDictionary dictionary];
        __block std::uint64_t next_id = 0;
        const NSEventMask mask = NSEventMaskGesture | NSEventMaskMagnify | NSEventMaskRotate;
        id monitor = [NSEvent
            addLocalMonitorForEventsMatchingMask:mask
                                         handler:^NSEvent*(NSEvent* event) {
                                           if (event.window != window) return event;

                                           WindowEvents* events = static_cast<WindowEvents*>(glfwGetWindowUserPointer(glfw_window));

                                           if (!events) return event;

                                           if (event.type == NSEventTypeMagnify)
                                               events->OnGesture(Input::Event::Type::Magnify, static_cast<float>(event.magnification));

                                           else if (event.type == NSEventTypeRotate)
                                               events->OnGesture(Input::Event::Type::Rotate, static_cast<float>(event.rotation));

                                           else
                                           {
                                               for (NSTouch* touch in [event touchesMatchingPhase:NSTouchPhaseAny inView:nil])
                                               {
                                                   if (touch.type != NSTouchTypeIndirect || touch.phase == NSTouchPhaseStationary) continue;

                                                   NSNumber* identifier = [identities objectForKey:touch.identity];
                                                   Input::Event::Type type;
                                                   switch (touch.phase)
                                                   {
                                                   case NSTouchPhaseBegan:

                                                       identifier = [NSNumber numberWithUnsignedLongLong:++next_id];
                                                       [identities setObject:identifier forKey:touch.identity];
                                                       type = Input::Event::Type::TouchBegan;
                                                       break;

                                                   case NSTouchPhaseMoved: type = Input::Event::Type::TouchMoved; break;
                                                   case NSTouchPhaseEnded: type = Input::Event::Type::TouchEnded; break;
                                                   case NSTouchPhaseCancelled: type = Input::Event::Type::TouchCancelled; break;
                                                   default: continue;
                                                   }

                                                   if (!identifier) continue;

                                                   const NSPoint location = touch.normalizedPosition;
                                                   events->OnTouch(type, {identifier.unsignedLongLongValue,
                                                                          Input::TouchSurface::Trackpad,
                                                                          {static_cast<float>(location.x), static_cast<float>(1.0 - location.y)}});

                                                   if (touch.phase == NSTouchPhaseEnded || touch.phase == NSTouchPhaseCancelled)
                                                       [identities removeObjectForKey:touch.identity];
                                               }
                                           }
                                           return event;
                                         }];

        if (!monitor) throw WindowError("Cannot observe native touch events");

        return std::unique_ptr<void, TouchObserverRelease>([monitor retain]);
    }
}

Point GetNativeScrollDelta(double x, double y, bool& precise)
{
    NSEvent* event = NSApp.currentEvent;
    precise = event.type == NSEventTypeScrollWheel && event.hasPreciseScrollingDeltas;
    // GLFW scales precise Cocoa scroll events by 0.1.
    if (precise) return {static_cast<float>(x * 10), static_cast<float>(y * 10)};

    return {static_cast<float>(x), static_cast<float>(y)};
}

bool TryGetPointerEventPosition(GLFWwindow* glfw_window, double& x, double& y)
{
    NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));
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

static bool BeginNativeWindowDrag(GLFWwindow* glfw_window)
{
    NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));
    NSEvent* event = NSApp.currentEvent;

    if (IsNativeWindowFullscreen(glfw_window) || event.type != NSEventTypeLeftMouseDown || event.window != window) return false;

    [window performWindowDragWithEvent:event];
    return true;
}

static bool IsCurrentEventDoubleClick(GLFWwindow* glfw_window)
{
    NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));
    NSEvent* event = NSApp.currentEvent;
    return event && event.type == NSEventTypeLeftMouseDown && event.window == window && event.clickCount >= 2;
}

static void PerformNativeTitlebarDoubleClick(GLFWwindow* glfw_window)
{
    NSWindow* window = static_cast<NSWindow*>(GetNativeWindowHandle(glfw_window));

    if (IsNativeWindowFullscreen(glfw_window)) return;

    NSString* action = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleActionOnDoubleClick"];

    if ([action isEqualToString:@"None"]) return;

    if ([action isEqualToString:@"Minimize"]) [window miniaturize:nil];

    else [window zoom:nil];
}

bool HandleNativeTitlebarPress(GLFWwindow* window)
{
    if (!IsCurrentEventDoubleClick(window)) return BeginNativeWindowDrag(window);

    PerformNativeTitlebarDoubleClick(window);
    return false;
}
}
