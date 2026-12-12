#include <array>
#include <cstddef>
#include <utility>

#include "input.hpp"
#include "platform/input.hpp"

namespace vk_window_lib
{
// Maps the public physical key identifiers to GLFW's US-layout key tokens.
constexpr std::array kKeyBindings{std::pair{Input::Key::Escape, GLFW_KEY_ESCAPE},
                                  std::pair{Input::Key::Space, GLFW_KEY_SPACE},
                                  std::pair{Input::Key::Enter, GLFW_KEY_ENTER},
                                  std::pair{Input::Key::Left, GLFW_KEY_LEFT},
                                  std::pair{Input::Key::Right, GLFW_KEY_RIGHT},
                                  std::pair{Input::Key::Up, GLFW_KEY_UP},
                                  std::pair{Input::Key::Down, GLFW_KEY_DOWN},
                                  std::pair{Input::Key::A, GLFW_KEY_A},
                                  std::pair{Input::Key::D, GLFW_KEY_D},
                                  std::pair{Input::Key::S, GLFW_KEY_S},
                                  std::pair{Input::Key::W, GLFW_KEY_W},
                                  std::pair{Input::Key::B, GLFW_KEY_B},
                                  std::pair{Input::Key::C, GLFW_KEY_C},
                                  std::pair{Input::Key::E, GLFW_KEY_E},
                                  std::pair{Input::Key::F, GLFW_KEY_F},
                                  std::pair{Input::Key::G, GLFW_KEY_G},
                                  std::pair{Input::Key::H, GLFW_KEY_H},
                                  std::pair{Input::Key::I, GLFW_KEY_I},
                                  std::pair{Input::Key::J, GLFW_KEY_J},
                                  std::pair{Input::Key::K, GLFW_KEY_K},
                                  std::pair{Input::Key::L, GLFW_KEY_L},
                                  std::pair{Input::Key::M, GLFW_KEY_M},
                                  std::pair{Input::Key::N, GLFW_KEY_N},
                                  std::pair{Input::Key::O, GLFW_KEY_O},
                                  std::pair{Input::Key::P, GLFW_KEY_P},
                                  std::pair{Input::Key::Q, GLFW_KEY_Q},
                                  std::pair{Input::Key::R, GLFW_KEY_R},
                                  std::pair{Input::Key::T, GLFW_KEY_T},
                                  std::pair{Input::Key::U, GLFW_KEY_U},
                                  std::pair{Input::Key::V, GLFW_KEY_V},
                                  std::pair{Input::Key::X, GLFW_KEY_X},
                                  std::pair{Input::Key::Y, GLFW_KEY_Y},
                                  std::pair{Input::Key::Z, GLFW_KEY_Z},
                                  std::pair{Input::Key::Zero, GLFW_KEY_0},
                                  std::pair{Input::Key::One, GLFW_KEY_1},
                                  std::pair{Input::Key::Two, GLFW_KEY_2},
                                  std::pair{Input::Key::Three, GLFW_KEY_3},
                                  std::pair{Input::Key::Four, GLFW_KEY_4},
                                  std::pair{Input::Key::Five, GLFW_KEY_5},
                                  std::pair{Input::Key::Six, GLFW_KEY_6},
                                  std::pair{Input::Key::Seven, GLFW_KEY_7},
                                  std::pair{Input::Key::Eight, GLFW_KEY_8},
                                  std::pair{Input::Key::Nine, GLFW_KEY_9},
                                  std::pair{Input::Key::Tab, GLFW_KEY_TAB},
                                  std::pair{Input::Key::Backspace, GLFW_KEY_BACKSPACE},
                                  std::pair{Input::Key::Insert, GLFW_KEY_INSERT},
                                  std::pair{Input::Key::Delete, GLFW_KEY_DELETE},
                                  std::pair{Input::Key::Home, GLFW_KEY_HOME},
                                  std::pair{Input::Key::End, GLFW_KEY_END},
                                  std::pair{Input::Key::PageUp, GLFW_KEY_PAGE_UP},
                                  std::pair{Input::Key::PageDown, GLFW_KEY_PAGE_DOWN},
                                  std::pair{Input::Key::LeftShift, GLFW_KEY_LEFT_SHIFT},
                                  std::pair{Input::Key::RightShift, GLFW_KEY_RIGHT_SHIFT},
                                  std::pair{Input::Key::LeftControl, GLFW_KEY_LEFT_CONTROL},
                                  std::pair{Input::Key::RightControl, GLFW_KEY_RIGHT_CONTROL},
                                  std::pair{Input::Key::LeftAlt, GLFW_KEY_LEFT_ALT},
                                  std::pair{Input::Key::RightAlt, GLFW_KEY_RIGHT_ALT},
                                  std::pair{Input::Key::LeftSuper, GLFW_KEY_LEFT_SUPER},
                                  std::pair{Input::Key::RightSuper, GLFW_KEY_RIGHT_SUPER},
                                  std::pair{Input::Key::F1, GLFW_KEY_F1},
                                  std::pair{Input::Key::F2, GLFW_KEY_F2},
                                  std::pair{Input::Key::F3, GLFW_KEY_F3},
                                  std::pair{Input::Key::F4, GLFW_KEY_F4},
                                  std::pair{Input::Key::F5, GLFW_KEY_F5},
                                  std::pair{Input::Key::F6, GLFW_KEY_F6},
                                  std::pair{Input::Key::F7, GLFW_KEY_F7},
                                  std::pair{Input::Key::F8, GLFW_KEY_F8},
                                  std::pair{Input::Key::F9, GLFW_KEY_F9},
                                  std::pair{Input::Key::F10, GLFW_KEY_F10},
                                  std::pair{Input::Key::F11, GLFW_KEY_F11},
                                  std::pair{Input::Key::F12, GLFW_KEY_F12},
                                  std::pair{Input::Key::Apostrophe, GLFW_KEY_APOSTROPHE},
                                  std::pair{Input::Key::Comma, GLFW_KEY_COMMA},
                                  std::pair{Input::Key::Minus, GLFW_KEY_MINUS},
                                  std::pair{Input::Key::Period, GLFW_KEY_PERIOD},
                                  std::pair{Input::Key::Slash, GLFW_KEY_SLASH},
                                  std::pair{Input::Key::Semicolon, GLFW_KEY_SEMICOLON},
                                  std::pair{Input::Key::Equal, GLFW_KEY_EQUAL},
                                  std::pair{Input::Key::LeftBracket, GLFW_KEY_LEFT_BRACKET},
                                  std::pair{Input::Key::Backslash, GLFW_KEY_BACKSLASH},
                                  std::pair{Input::Key::RightBracket, GLFW_KEY_RIGHT_BRACKET},
                                  std::pair{Input::Key::Grave, GLFW_KEY_GRAVE_ACCENT},
                                  std::pair{Input::Key::CapsLock, GLFW_KEY_CAPS_LOCK},
                                  std::pair{Input::Key::ScrollLock, GLFW_KEY_SCROLL_LOCK},
                                  std::pair{Input::Key::NumLock, GLFW_KEY_NUM_LOCK},
                                  std::pair{Input::Key::PrintScreen, GLFW_KEY_PRINT_SCREEN},
                                  std::pair{Input::Key::Pause, GLFW_KEY_PAUSE},
                                  std::pair{Input::Key::Menu, GLFW_KEY_MENU},
                                  std::pair{Input::Key::Keypad0, GLFW_KEY_KP_0},
                                  std::pair{Input::Key::Keypad1, GLFW_KEY_KP_1},
                                  std::pair{Input::Key::Keypad2, GLFW_KEY_KP_2},
                                  std::pair{Input::Key::Keypad3, GLFW_KEY_KP_3},
                                  std::pair{Input::Key::Keypad4, GLFW_KEY_KP_4},
                                  std::pair{Input::Key::Keypad5, GLFW_KEY_KP_5},
                                  std::pair{Input::Key::Keypad6, GLFW_KEY_KP_6},
                                  std::pair{Input::Key::Keypad7, GLFW_KEY_KP_7},
                                  std::pair{Input::Key::Keypad8, GLFW_KEY_KP_8},
                                  std::pair{Input::Key::Keypad9, GLFW_KEY_KP_9},
                                  std::pair{Input::Key::KeypadDecimal, GLFW_KEY_KP_DECIMAL},
                                  std::pair{Input::Key::KeypadDivide, GLFW_KEY_KP_DIVIDE},
                                  std::pair{Input::Key::KeypadMultiply, GLFW_KEY_KP_MULTIPLY},
                                  std::pair{Input::Key::KeypadSubtract, GLFW_KEY_KP_SUBTRACT},
                                  std::pair{Input::Key::KeypadAdd, GLFW_KEY_KP_ADD},
                                  std::pair{Input::Key::KeypadEnter, GLFW_KEY_KP_ENTER},
                                  std::pair{Input::Key::KeypadEqual, GLFW_KEY_KP_EQUAL}};
constexpr std::array kButtonBindings{
    std::pair{Input::MouseButton::Left, GLFW_MOUSE_BUTTON_LEFT},     std::pair{Input::MouseButton::Right, GLFW_MOUSE_BUTTON_RIGHT},
    std::pair{Input::MouseButton::Middle, GLFW_MOUSE_BUTTON_MIDDLE}, std::pair{Input::MouseButton::Button4, GLFW_MOUSE_BUTTON_4},
    std::pair{Input::MouseButton::Button5, GLFW_MOUSE_BUTTON_5},     std::pair{Input::MouseButton::Button6, GLFW_MOUSE_BUTTON_6},
    std::pair{Input::MouseButton::Button7, GLFW_MOUSE_BUTTON_7},     std::pair{Input::MouseButton::Button8, GLFW_MOUSE_BUTTON_8}};

// Checks at compile time that the mapping covers every public enum value and that logical entries and native codes are each unique.
template <class Enum, size_t N> constexpr bool HasCompleteInputBindings(const std::array<std::pair<Enum, int>, N>& bindings)
{
    if constexpr (N != static_cast<size_t>(Enum::Count)) return false;

    std::array<bool, static_cast<size_t>(Enum::Count)> seen{};
    for (size_t i = 0; i < N; ++i)
    {
        const std::size_t index = static_cast<size_t>(bindings[i].first);

        if (index >= seen.size() || seen[index]) return false;

        seen[index] = true;
        for (size_t j = 0; j < i; ++j)
        {
            if (bindings[j].second == bindings[i].second) return false;
        }
    }
    return true;
}
static_assert(HasCompleteInputBindings(kKeyBindings));
static_assert(HasCompleteInputBindings(kButtonBindings));

static void SetEventModifiers(Input::Event& event, int mods)
{
    event.shift = (mods & GLFW_MOD_SHIFT) != 0;
    event.control = (mods & GLFW_MOD_CONTROL) != 0;
    event.alt = (mods & GLFW_MOD_ALT) != 0;
    event.super = (mods & GLFW_MOD_SUPER) != 0;
}

void WindowEvents::OnKey(int key, int, int action, int mods)
{
    for (const std::pair<Input::Key, int>& binding : kKeyBindings)
    {
        const Input::Key identifier = binding.first;
        const int native_code = binding.second;

        if (native_code != key) continue;

        input.RecordKey(identifier, action == GLFW_PRESS, action == GLFW_RELEASE);

        Input::Event::Type type = Input::Event::Type::KeyPress;

        if (action == GLFW_RELEASE) type = Input::Event::Type::KeyRelease;

        Input::Event event{.type = type, .position = GetCursorPosition(), .key = identifier, .repeat = action == GLFW_REPEAT};
        SetEventModifiers(event, mods);
        EnqueueEvent(event);
        return;
    }
}

void WindowEvents::OnMouseButton(int button, int action, int mods)
{
    for (const std::pair<Input::MouseButton, int>& binding : kButtonBindings)
    {
        const Input::MouseButton identifier = binding.first;
        const int native_code = binding.second;

        if (native_code != button) continue;

        input.RecordMouseButton(identifier, action == GLFW_PRESS, action == GLFW_RELEASE);

        Input::Event::Type type = Input::Event::Type::MouseRelease;

        if (action == GLFW_PRESS) type = Input::Event::Type::MousePress;

        const Point position = GetEventPosition();
        Input::Event event{.type = type, .position = position, .button = identifier};
        SetEventModifiers(event, mods);
        EnqueueEvent(event);

        if (action == GLFW_PRESS && identifier == Input::MouseButton::Left && !event_error_)
        {
            HandleLeftButtonPress(position);
        }

        return;
    }
}

void WindowEvents::OnCharacter(unsigned int codepoint)
{
    if (codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff)) codepoint = 0xfffd;

    const char32_t character = static_cast<char32_t>(codepoint);
    input.RecordText(character);
    EnqueueEvent({.type = Input::Event::Type::TextInput, .codepoint = character});
}

void WindowEvents::OnScroll(double x, double y)
{
    bool precise = false;
    const Point scroll = GetNativeScrollDelta(x, y, precise);
    input.RecordScroll(scroll, precise);
    EnqueueEvent({.type = Input::Event::Type::Scroll, .position = GetEventPosition(), .scroll = scroll, .precise = precise});
}
}
