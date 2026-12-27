#include <nandina/app/detail/sdl_platform_window.hpp>
#include <nandina/app/detail/sdl_text_input_service.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/widget/text_field.hpp>

#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <limits>
#include <string_view>
#include <variant>
#include <vector>

namespace
{
    using namespace nandina;

    // Meson supplies the dummy video/software renderer environment: this is the real platform
    // poller, not a replacement IPlatformWindow. Pushed events intentionally disagree with SDL's
    // global modifier state, which SDL_PushEvent does not update.
    class PlatformInputFixture {
    public:
        explicit PlatformInputFixture(const SDL_Keymod initial_modifiers = SDL_KMOD_NONE) {
            REQUIRE(SDL_Init(SDL_INIT_VIDEO));
            SDL_SetModState(initial_modifiers);
            app::WindowConfig config;
            config.width = 160;
            config.height = 120;
            config.vsync = false;
            config.target_fps = 0;
            REQUIRE(window.create(config));
            SDL_PumpEvents();
            SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
            int count = 0;
            SDL_Window** windows = SDL_GetWindows(&count);
            REQUIRE(windows != nullptr);
            REQUIRE(count == 1);
            window_id = SDL_GetWindowID(windows[0]);
            SDL_free(windows);
        }

        void
        key(const SDL_EventType type,
            const SDL_Keycode code,
            const SDL_Keymod mods,
            const bool repeat = false,
            const SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN) const {
            SDL_Event event {};
            event.type = type;
            event.key.windowID = window_id;
            event.key.key = code;
            event.key.scancode = scancode;
            event.key.mod = mods;
            event.key.repeat = repeat;
            event.key.down = type == SDL_EVENT_KEY_DOWN;
            REQUIRE(SDL_PushEvent(&event));
        }

        void button(const float x, const float y, const bool down = true) const {
            SDL_Event event {};
            event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            event.button.windowID = window_id;
            event.button.button = SDL_BUTTON_LEFT;
            event.button.down = down;
            event.button.x = x;
            event.button.y = y;
            REQUIRE(SDL_PushEvent(&event));
        }

        void wheel(const float x, const float y) const {
            SDL_Event event {};
            event.type = SDL_EVENT_MOUSE_WHEEL;
            event.wheel.windowID = window_id;
            event.wheel.mouse_x = x;
            event.wheel.mouse_y = y;
            event.wheel.y = 1.0F;
            REQUIRE(SDL_PushEvent(&event));
        }

        void focus(const SDL_EventType type, const SDL_WindowID id) const {
            SDL_Event event {};
            event.type = type;
            event.window.windowID = id;
            REQUIRE(SDL_PushEvent(&event));
        }

        void editing(const std::string& text, const int start, const int length) {
            editing_text = text; // SDL keeps the pointer until the event is pumped.
            SDL_Event event {};
            event.type = SDL_EVENT_TEXT_EDITING;
            event.edit.windowID = window_id;
            event.edit.text = editing_text.c_str();
            event.edit.start = start;
            event.edit.length = length;
            REQUIRE(SDL_PushEvent(&event));
        }

        [[nodiscard]] auto poll() -> app::FrameInput {
            app::FrameInput input;
            window.poll_input(input);
            return input;
        }

        app::detail::SdlPlatformWindow window;
        SDL_WindowID window_id = 0;
        std::string editing_text;
    };

    template<typename T>
    auto events_of(const app::FrameInput& input) -> std::vector<T> {
        std::vector<T> result;
        for (const auto& frame_event: input.events) {
            if (const auto* typed = std::get_if<T>(&frame_event)) {
                result.push_back(*typed);
            }
        }
        return result;
    }

    auto keys_of(const app::FrameInput& input) -> std::vector<scene::KeyEvent> {
        return events_of<scene::KeyEvent>(input);
    }
    auto buttons_of(const app::FrameInput& input) -> std::vector<scene::MouseButtonEvent> {
        return events_of<scene::MouseButtonEvent>(input);
    }
    auto wheels_of(const app::FrameInput& input) -> std::vector<scene::MouseWheelEvent> {
        return events_of<scene::MouseWheelEvent>(input);
    }

    void require_modifiers(
        const scene::KeyModifiers actual,
        const bool shift = false,
        const bool ctrl = false,
        const bool alt = false,
        const bool super = false
    ) {
        CHECK(actual.shift == shift);
        CHECK(actual.ctrl == ctrl);
        CHECK(actual.alt == alt);
        CHECK(actual.super == super);
    }

    void require_position(const scene::MouseEvent& event, const float x, const float y) {
        CHECK(event.screen_pos().get_x() == x);
        CHECK(event.screen_pos().get_y() == y);
    }
} // namespace

TEST_CASE("SDL input preserves same-frame event positions and modifier snapshots", "[sdl][input]") {
    PlatformInputFixture fixture;
    SDL_SetModState(SDL_KMOD_ALT);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_A, SDL_KMOD_SHIFT);
    fixture.button(12.0F, 23.0F);
    fixture.wheel(34.0F, 45.0F);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_B, SDL_KMOD_CTRL);
    fixture.button(56.0F, 67.0F, false);
    fixture.wheel(78.0F, 89.0F);
    fixture.key(SDL_EVENT_KEY_UP, SDLK_B, SDL_KMOD_NONE);

    const auto input = fixture.poll();
    REQUIRE(keys_of(input).size() == 3);
    REQUIRE(buttons_of(input).size() == 2);
    REQUIRE(wheels_of(input).size() == 2);
    // 跨类型事件保留 SDL 队列顺序，不按类型重新分组。
    REQUIRE(input.events.size() == 7);
    CHECK(std::holds_alternative<scene::KeyEvent>(input.events[0]));
    CHECK(std::holds_alternative<scene::MouseButtonEvent>(input.events[1]));
    CHECK(std::holds_alternative<scene::MouseWheelEvent>(input.events[2]));
    CHECK(std::holds_alternative<scene::KeyEvent>(input.events[3]));
    CHECK(std::holds_alternative<scene::MouseButtonEvent>(input.events[4]));
    CHECK(std::holds_alternative<scene::MouseWheelEvent>(input.events[5]));
    CHECK(std::holds_alternative<scene::KeyEvent>(input.events[6]));
    CHECK(keys_of(input)[0].logical_key() == foundation::LogicalKey::a);
    CHECK(keys_of(input)[1].logical_key() == foundation::LogicalKey::b);
    CHECK(keys_of(input)[2].logical_key() == foundation::LogicalKey::b);
    CHECK_FALSE(keys_of(input)[2].is_pressed());
    CHECK_FALSE(keys_of(input)[2].is_press_or_repeat());
    require_modifiers(keys_of(input)[2].modifiers());
    require_modifiers(keys_of(input)[0].modifiers(), true);
    require_modifiers(keys_of(input)[1].modifiers(), false, true);
    require_modifiers(buttons_of(input)[0].modifiers(), true);
    require_modifiers(buttons_of(input)[1].modifiers(), false, true);
    require_modifiers(wheels_of(input)[0].modifiers(), true);
    require_modifiers(wheels_of(input)[1].modifiers(), false, true);
    require_position(buttons_of(input)[0], 12.0F, 23.0F);
    require_position(buttons_of(input)[1], 56.0F, 67.0F);
    require_position(wheels_of(input)[0], 34.0F, 45.0F);
    require_position(wheels_of(input)[1], 78.0F, 89.0F);
    CHECK_FALSE(buttons_of(input)[1].is_pressed());
    CHECK(input.pointer.get_x() == 78.0F);
    CHECK(input.pointer.get_y() == 89.0F);
    // The frame summary remains current SDL state, not the last queued key snapshot.
    require_modifiers(input.modifiers, false, false, true);
}

TEST_CASE(
    "SDL modifier snapshots persist across frames and advance for every key lifecycle event",
    "[sdl][input]"
) {
    PlatformInputFixture fixture;
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_A, SDL_KMOD_SHIFT);
    const auto first = fixture.poll();
    REQUIRE(keys_of(first).size() == 1);
    SDL_SetModState(SDL_KMOD_NONE);
    fixture.button(1.0F, 2.0F);
    fixture.wheel(3.0F, 4.0F);
    const auto second = fixture.poll();
    REQUIRE(buttons_of(second).size() == 1);
    REQUIRE(wheels_of(second).size() == 1);
    require_modifiers(buttons_of(second)[0].modifiers(), true);
    require_modifiers(wheels_of(second)[0].modifiers(), true);
    require_modifiers(second.modifiers);

    const auto unknown_before = fixture.window.unknown_key_count();
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_UNKNOWN, SDL_KMOD_CTRL);
    fixture.button(5.0F, 6.0F);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_A, SDL_KMOD_GUI, true);
    fixture.wheel(7.0F, 8.0F);
    fixture.key(SDL_EVENT_KEY_UP, SDLK_UNKNOWN, SDL_KMOD_NONE);
    fixture.button(9.0F, 10.0F, false);
    const auto third = fixture.poll();
    REQUIRE(keys_of(third).size() == 3);
    CHECK(keys_of(third)[0].logical_key() == foundation::LogicalKey::unknown);
    CHECK(keys_of(third)[0].physical_key() == foundation::PhysicalKey::unknown);
    CHECK(keys_of(third)[0].is_pressed());
    CHECK(keys_of(third)[1].logical_key() == foundation::LogicalKey::a);
    CHECK_FALSE(keys_of(third)[1].is_pressed());
    CHECK(keys_of(third)[1].is_press_or_repeat());
    CHECK_FALSE(keys_of(third)[2].is_press_or_repeat());
    CHECK(fixture.window.unknown_key_count() == unknown_before + 2);
    REQUIRE(buttons_of(third).size() == 2);
    REQUIRE(wheels_of(third).size() == 1);
    require_modifiers(buttons_of(third)[0].modifiers(), false, true);
    require_modifiers(wheels_of(third)[0].modifiers(), false, false, false, true);
    require_modifiers(buttons_of(third)[1].modifiers());

    fixture.wheel(11.0F, 12.0F);
    const auto fourth = fixture.poll();
    REQUIRE(wheels_of(fourth).size() == 1);
    require_modifiers(wheels_of(fourth)[0].modifiers());
}

TEST_CASE("SDL modifier snapshots synchronize at creation and focus boundaries", "[sdl][input]") {
    PlatformInputFixture fixture(SDL_KMOD_CTRL);
    SDL_SetModState(SDL_KMOD_NONE);
    fixture.button(1.0F, 2.0F);
    auto input = fixture.poll();
    REQUIRE(buttons_of(input).size() == 1);
    require_modifiers(buttons_of(input)[0].modifiers(), false, true);

    fixture.focus(SDL_EVENT_WINDOW_FOCUS_LOST, fixture.window_id);
    fixture.button(3.0F, 4.0F);
    input = fixture.poll();
    REQUIRE(buttons_of(input).size() == 1);
    require_modifiers(buttons_of(input)[0].modifiers());

    SDL_SetModState(SDL_KMOD_ALT);
    fixture.focus(SDL_EVENT_WINDOW_FOCUS_GAINED, fixture.window_id);
    fixture.wheel(5.0F, 6.0F);
    input = fixture.poll();
    REQUIRE(wheels_of(input).size() == 1);
    require_modifiers(wheels_of(input)[0].modifiers(), false, false, true);

    fixture.focus(SDL_EVENT_WINDOW_FOCUS_LOST, fixture.window_id + 1);
    fixture.button(7.0F, 8.0F);
    input = fixture.poll();
    REQUIRE(buttons_of(input).size() == 1);
    require_modifiers(buttons_of(input)[0].modifiers(), false, false, true);
}

TEST_CASE(
    "SDL logical identities follow layouts independently of physical positions",
    "[sdl][input][keys]"
) {
    PlatformInputFixture fixture;
    // Synthetic SDL layout results exercise the real poller, not a real keyboard layout device.
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_Q, SDL_KMOD_NONE, false, SDL_SCANCODE_Q);
    fixture.key(SDL_EVENT_KEY_UP, SDLK_Q, SDL_KMOD_NONE, false, SDL_SCANCODE_Q);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_A, SDL_KMOD_NONE, false, SDL_SCANCODE_Q); // French AZERTY
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_Z, SDL_KMOD_NONE, false, SDL_SCANCODE_Y); // German QWERTZ
    fixture.key(SDL_EVENT_KEY_DOWN, 0x00E9, SDL_KMOD_NONE, false, SDL_SCANCODE_2);
    fixture.key(SDL_EVENT_KEY_DOWN, 0x1F642, SDL_KMOD_NONE);
    const auto input = fixture.poll();
    REQUIRE(keys_of(input).size() == 6);
    CHECK(keys_of(input)[0].logical_key() == foundation::LogicalKey::q);
    CHECK(keys_of(input)[2].logical_key() == foundation::LogicalKey::a);
    CHECK(keys_of(input)[0].physical_key() == foundation::PhysicalKey::q);
    CHECK(keys_of(input)[2].physical_key() == foundation::PhysicalKey::q);
    CHECK(keys_of(input)[3].logical_key() == foundation::LogicalKey::z);
    CHECK(keys_of(input)[3].physical_key() == foundation::PhysicalKey::y);
    CHECK(keys_of(input)[4].logical_key() == static_cast<foundation::LogicalKey>(0x00E9));
    CHECK(keys_of(input)[4].physical_key() == foundation::PhysicalKey::num_2);
    CHECK(keys_of(input)[5].logical_key() == static_cast<foundation::LogicalKey>(0x1F642));
    CHECK(keys_of(input)[5].physical_key() == foundation::PhysicalKey::unknown);
    CHECK(fixture.window.unknown_key_count() == 0);
}

TEST_CASE(
    "SDL preserves independently unknown identities and counts only both unknown",
    "[sdl][input][keys]"
) {
    PlatformInputFixture fixture;
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_UNKNOWN, SDL_KMOD_NONE, false, SDL_SCANCODE_A);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_B, SDL_KMOD_NONE);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_UNKNOWN, SDL_KMOD_NONE);
    fixture.key(SDL_EVENT_KEY_UP, SDLK_UNKNOWN, SDL_KMOD_NONE);
    const auto input = fixture.poll();
    REQUIRE(keys_of(input).size() == 4);
    CHECK(keys_of(input)[0].logical_key() == foundation::LogicalKey::unknown);
    CHECK(keys_of(input)[0].physical_key() == foundation::PhysicalKey::a);
    CHECK(keys_of(input)[1].logical_key() == foundation::LogicalKey::b);
    CHECK(keys_of(input)[1].physical_key() == foundation::PhysicalKey::unknown);
    for (const auto index: {2, 3}) {
        CHECK(keys_of(input)[index].logical_key() == foundation::LogicalKey::unknown);
        CHECK(keys_of(input)[index].physical_key() == foundation::PhysicalKey::unknown);
    }
    CHECK(fixture.window.unknown_key_count() == 2);
}

TEST_CASE(
    "SDL preserves left right modifier identities and aggregates snapshots",
    "[sdl][input][keys]"
) {
    PlatformInputFixture fixture;
    struct ModifierCase {
        SDL_Keycode code;
        SDL_Scancode scan;
        SDL_Keymod mod;
        foundation::LogicalKey logical;
        foundation::PhysicalKey physical;
    };
    const ModifierCase cases[] {
        {SDLK_LSHIFT,
         SDL_SCANCODE_LSHIFT,
         SDL_KMOD_LSHIFT,
         foundation::LogicalKey::left_shift,
         foundation::PhysicalKey::left_shift},
        {SDLK_RSHIFT,
         SDL_SCANCODE_RSHIFT,
         SDL_KMOD_RSHIFT,
         foundation::LogicalKey::right_shift,
         foundation::PhysicalKey::right_shift},
        {SDLK_LCTRL,
         SDL_SCANCODE_LCTRL,
         SDL_KMOD_LCTRL,
         foundation::LogicalKey::left_ctrl,
         foundation::PhysicalKey::left_ctrl},
        {SDLK_RCTRL,
         SDL_SCANCODE_RCTRL,
         SDL_KMOD_RCTRL,
         foundation::LogicalKey::right_ctrl,
         foundation::PhysicalKey::right_ctrl},
        {SDLK_LALT,
         SDL_SCANCODE_LALT,
         SDL_KMOD_LALT,
         foundation::LogicalKey::left_alt,
         foundation::PhysicalKey::left_alt},
        {SDLK_RALT,
         SDL_SCANCODE_RALT,
         SDL_KMOD_RALT,
         foundation::LogicalKey::right_alt,
         foundation::PhysicalKey::right_alt},
        {SDLK_LGUI,
         SDL_SCANCODE_LGUI,
         SDL_KMOD_LGUI,
         foundation::LogicalKey::left_super,
         foundation::PhysicalKey::left_super},
        {SDLK_RGUI,
         SDL_SCANCODE_RGUI,
         SDL_KMOD_RGUI,
         foundation::LogicalKey::right_super,
         foundation::PhysicalKey::right_super},
    };
    for (const auto& item: cases) {
        fixture.key(SDL_EVENT_KEY_DOWN, item.code, item.mod, false, item.scan);
    }
    fixture.key(
        SDL_EVENT_KEY_DOWN,
        SDLK_A,
        SDL_Keymod(SDL_KMOD_CTRL | SDL_KMOD_MODE),
        false,
        SDL_SCANCODE_A
    );
    const auto input = fixture.poll();
    REQUIRE(keys_of(input).size() == 9);
    for (unsigned i = 0; i < 8; ++i) {
        CHECK(keys_of(input)[i].logical_key() == cases[i].logical);
        CHECK(keys_of(input)[i].physical_key() == cases[i].physical);
        require_modifiers(
            keys_of(input)[i].modifiers(),
            i < 2,
            i >= 2 && i < 4,
            i >= 4 && i < 6,
            i >= 6
        );
    }
    require_modifiers(keys_of(input)[8].modifiers(), false, true, true);
}

TEST_CASE(
    "SDL keypad has independent physical positions and layout supplied logical meanings",
    "[sdl][input][keys]"
) {
    PlatformInputFixture fixture;
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_RETURN, SDL_KMOD_NONE, false, SDL_SCANCODE_RETURN);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_KP_ENTER, SDL_KMOD_NONE, false, SDL_SCANCODE_KP_ENTER);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_KP_1, SDL_KMOD_NUM, false, SDL_SCANCODE_KP_1);
    fixture.key(SDL_EVENT_KEY_UP, SDLK_KP_1, SDL_KMOD_NUM, false, SDL_SCANCODE_KP_1);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_END, SDL_KMOD_NONE, false, SDL_SCANCODE_KP_1);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_KP_PLUS, SDL_KMOD_NONE, false, SDL_SCANCODE_KP_PLUS);
    const auto input = fixture.poll();
    REQUIRE(keys_of(input).size() == 6);
    CHECK(keys_of(input)[0].logical_key() == foundation::LogicalKey::enter);
    CHECK(keys_of(input)[1].logical_key() == foundation::LogicalKey::enter);
    CHECK(keys_of(input)[0].physical_key() == foundation::PhysicalKey::enter);
    CHECK(keys_of(input)[1].physical_key() == foundation::PhysicalKey::keypad_enter);
    CHECK(keys_of(input)[2].logical_key() == foundation::LogicalKey::num_1);
    CHECK(keys_of(input)[4].logical_key() == foundation::LogicalKey::end);
    CHECK(keys_of(input)[2].physical_key() == foundation::PhysicalKey::keypad_1);
    CHECK(keys_of(input)[4].physical_key() == foundation::PhysicalKey::keypad_1);
    CHECK(keys_of(input)[5].logical_key() == static_cast<foundation::LogicalKey>('+'));
    CHECK(keys_of(input)[5].physical_key() == foundation::PhysicalKey::keypad_add);
}

TEST_CASE(
    "SDL key lifecycle retains initial logical identity until release or focus loss",
    "[sdl][input][keys]"
) {
    PlatformInputFixture fixture;
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_A, SDL_KMOD_NONE, false, SDL_SCANCODE_Q);
    auto input = fixture.poll();
    REQUIRE(keys_of(input).size() == 1);
    CHECK(keys_of(input)[0].is_pressed());
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_Q, SDL_KMOD_SHIFT, true, SDL_SCANCODE_Q);
    fixture.key(SDL_EVENT_KEY_UP, SDLK_Q, SDL_KMOD_CTRL, false, SDL_SCANCODE_Q);
    input = fixture.poll();
    REQUIRE(keys_of(input).size() == 2);
    for (const auto& event: keys_of(input)) {
        CHECK(event.logical_key() == foundation::LogicalKey::a);
        CHECK(event.physical_key() == foundation::PhysicalKey::q);
        CHECK_FALSE(event.is_pressed());
    }
    CHECK(keys_of(input)[0].is_press_or_repeat());
    CHECK_FALSE(keys_of(input)[1].is_press_or_repeat());
    require_modifiers(keys_of(input)[0].modifiers(), true);
    require_modifiers(keys_of(input)[1].modifiers(), false, true);
    fixture.key(SDL_EVENT_KEY_UP, SDLK_Z, SDL_KMOD_NONE, false, SDL_SCANCODE_Q);
    input = fixture.poll();
    REQUIRE(keys_of(input).size() == 1);
    CHECK(keys_of(input)[0].logical_key() == foundation::LogicalKey::z);

    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_A, SDL_KMOD_NONE, false, SDL_SCANCODE_Q);
    (void)fixture.poll();
    fixture.focus(SDL_EVENT_WINDOW_FOCUS_LOST, fixture.window_id + 1);
    fixture.key(SDL_EVENT_KEY_DOWN, SDLK_Q, SDL_KMOD_NONE, true, SDL_SCANCODE_Q);
    input = fixture.poll();
    REQUIRE(keys_of(input).size() == 1);
    CHECK(keys_of(input)[0].logical_key() == foundation::LogicalKey::a);
    fixture.focus(SDL_EVENT_WINDOW_FOCUS_LOST, fixture.window_id);
    input = fixture.poll();
    CHECK(keys_of(input).empty()); // Focus loss clears state without synthesizing releases.
    fixture.key(SDL_EVENT_KEY_UP, SDLK_Q, SDL_KMOD_NONE, false, SDL_SCANCODE_Q);
    input = fixture.poll();
    REQUIRE(keys_of(input).size() == 1);
    CHECK(keys_of(input)[0].logical_key() == foundation::LogicalKey::q);
    CHECK_FALSE(keys_of(input)[0].is_press_or_repeat());
}

TEST_CASE("SDL platform window starts text input for the keyboard", "[sdl][input][text]") {
    PlatformInputFixture fixture;
    SDL_Window* window = SDL_GetWindowFromID(fixture.window_id);
    REQUIRE(window != nullptr);
    // SDL3 默认不投递 SDL_EVENT_TEXT_INPUT；没有 SDL_StartTextInput 时键入只产生键事件，
    // TextField/TextArea 永远收不到字符。
    CHECK(SDL_TextInputActive(window));
}

TEST_CASE("SDL text editing events preserve composition order and ranges", "[sdl][input][text]") {
    PlatformInputFixture fixture;
    fixture.editing("にほ", 1, 2);
    SDL_Event text {};
    text.type = SDL_EVENT_TEXT_INPUT;
    text.text.windowID = fixture.window_id;
    text.text.text = "日本";
    REQUIRE(SDL_PushEvent(&text));

    const auto input = fixture.poll();
    REQUIRE(input.events.size() == 2);
    const auto* editing = std::get_if<scene::TextEditingEvent>(&input.events[0]);
    REQUIRE(editing != nullptr);
    CHECK(editing->text == "にほ");
    CHECK(editing->selection_start == 1);
    CHECK(editing->selection_end == 3);
    const auto* committed_event = std::get_if<scene::TextInputEvent>(&input.events[1]);
    REQUIRE(committed_event != nullptr);
    CHECK(committed_event->text() == "日本");
}

TEST_CASE("SDL preedit without a cursor starts at zero", "[sdl][input][text]") {
    PlatformInputFixture fixture;
    fixture.editing("中", -1, 0);
    const auto input = fixture.poll();
    REQUIRE(input.events.size() == 1);
    const auto& editing = std::get<scene::TextEditingEvent>(input.events.front());
    CHECK(editing.selection_start == 0);
    CHECK(editing.selection_end == 0);
}

namespace
{
    class RecordingTextInputSink final: public scene::ITextInputSessionSink {
    public:
        void on_composition_updated(
            const scene::TextInputSession session,
            const std::string_view text,
            const std::size_t start,
            const std::size_t end
        ) override {
            last_session = session;
            composition = std::string(text);
            selection_start = start;
            selection_end = end;
            ++updates;
        }
        void on_text_committed(
            const scene::TextInputSession session,
            const std::string_view text
        ) override {
            last_session = session;
            commit = std::string(text);
            ++commits;
        }
        void on_composition_cancelled(const scene::TextInputSession session) override {
            last_session = session;
            ++cancels;
        }
        void on_keyboard_visibility_changed(
            const scene::TextInputSession session,
            const scene::TextInputKeyboardVisibility visibility
        ) override {
            last_session = session;
            last_visibility = visibility;
        }

        scene::TextInputSession last_session {};
        std::string composition;
        std::string commit;
        std::size_t selection_start = 0;
        std::size_t selection_end = 0;
        scene::TextInputKeyboardVisibility last_visibility =
            scene::TextInputKeyboardVisibility::unknown;
        int updates = 0;
        int commits = 0;
        int cancels = 0;
    };
} // namespace

TEST_CASE(
    "SDL text input service tags session events and drops them after ending",
    "[sdl][input][text]"
) {
    PlatformInputFixture fixture;
    auto* service = fixture.window.text_input_service();
    REQUIRE(service != nullptr);
    CHECK(
        scene::has_capability(service->capabilities(), scene::TextInputCapabilities::composition)
    );
    CHECK(scene::has_capability(service->capabilities(), scene::TextInputCapabilities::input_area));

    RecordingTextInputSink sink;
    service->set_sink(&sink);
    const scene::TextInputSession session {.id = 7};
    REQUIRE(
        service->begin_session(
            scene::TextInputBeginRequest {
                .session = session,
                .purpose = scene::TextInputPurpose::text
            }
        )
        == scene::TextInputRequestResult::accepted
    );
    service->dispatch(
        scene::TextInputPlatformEvent {
            .type = scene::TextInputEventType::composition_updated,
            .text = "にほ",
            .selection_start = 1,
            .selection_end = 2,
        }
    );
    REQUIRE(sink.updates == 1);
    CHECK(sink.last_session == session);
    CHECK(sink.composition == "にほ");
    service->dispatch(
        scene::TextInputPlatformEvent {
            .type = scene::TextInputEventType::composition_committed,
            .text = "日本",
        }
    );
    REQUIRE(sink.commits == 1);
    CHECK(sink.commit == "日本");

    service->end_session(session, scene::TextInputEndReason::focus_lost);
    service->dispatch(
        scene::TextInputPlatformEvent {
            .type = scene::TextInputEventType::composition_committed,
            .text = "late",
        }
    );
    REQUIRE(sink.commits == 1); // no active session: late events dropped
}

TEST_CASE(
    "SDL input area follows a scrolled Chinese preedit across scale changes",
    "[sdl][input][text][area]"
) {
    PlatformInputFixture fixture;
    auto* window = SDL_GetWindowFromID(fixture.window_id);
    app::detail::SdlTextInputService service(window);
    scene::NanSceneTree tree;
    auto field = widget::TextField::create("");
    field->set_override({.metrics_padding_x = theme::ThemeScalar::literal(7.0F)});
    field->set_caret_blink(true);
    field->set_caret_blink_interval(0.5F);
    tree.set_root(field);
    tree.set_window_active(true);
    tree.set_text_input_service(&service);
    tree.set_focus(field.get());
    (void)tree.layout_root(foundation::NanSize(90, 40));
    tree.apply_text_input_event({
        .type = scene::TextInputEventType::composition_updated,
        .text = "天地玄黄宇宙洪荒日月盈昃",
        .selection_start = 12,
        .selection_end = 12,
    });
    const auto check_area = [&](float scale, int left, int width) {
        service.set_window_scale(scale);
        REQUIRE(tree.update_text_input_area() == scene::TextInputRequestResult::accepted);
        SDL_Rect rect {};
        REQUIRE(SDL_GetTextInputArea(window, &rect, nullptr));
        CHECK(rect.x == left);
        CHECK(rect.w == width);
    };
    // The caret sits at [82, 83] after scrolling (90 wide, 7 padding).
    check_area(1.0F, 82, 1);
    tree.process(0.6F);
    REQUIRE_FALSE(field->editable_text().caret_blink_visible());
    check_area(1.25F, 102, 2);
    check_area(1.5F, 123, 2);
    tree.apply_text_input_event({.type = scene::TextInputEventType::composition_cancelled});
    check_area(1.0F, 7, 1);
    CHECK(field->value().empty());
}

TEST_CASE(
    "SDL caret area rounds outward and rejects invalid or stale updates",
    "[sdl][input][text][area]"
) {
    PlatformInputFixture fixture;
    auto* service = fixture.window.text_input_service();
    const scene::TextInputSession session {.id = 11};
    const scene::TextInputArea area {
        .caret = foundation::NanRect::from_xywh(-2.25F, 7.75F, 1.0F, 18.5F),
        .window = foundation::NanRect::from_xywh(0, 0, 160, 120)
    };
    CHECK(service->update_caret_area(session, area) == scene::TextInputRequestResult::unavailable);
    REQUIRE(
        service->begin_session({.session = session}) == scene::TextInputRequestResult::accepted
    );
    REQUIRE(service->update_caret_area(session, area) == scene::TextInputRequestResult::accepted);
    auto* window = SDL_GetWindowFromID(fixture.window_id);
    SDL_Rect rect {};
    int cursor = -1;
    REQUIRE(SDL_GetTextInputArea(window, &rect, &cursor));
    CHECK(rect.x == -3);
    CHECK(rect.y == 7);
    CHECK(rect.w == 2);
    CHECK(rect.h == 20);
    CHECK(cursor == 0);
    CHECK(
        service->update_caret_area({.id = 12}, area) == scene::TextInputRequestResult::unavailable
    );
    for (const auto invalid:
         {
             foundation::NanRect::empty(),
             foundation::NanRect::from_xywh(0, 0, 0, 10),
             foundation::NanRect::from_xywh(std::numeric_limits<float>::infinity(), 0, 1, 10),
             foundation::NanRect::from_xywh(std::numeric_limits<float>::quiet_NaN(), 0, 1, 10),
             foundation::NanRect::from_xywh(1e20F, 0, 1, 10),
             foundation::NanRect::from_xywh(-2e9F, 0, 4e9F, 10),
         })
    {
        CHECK(
            service->update_caret_area(session, {.caret = invalid})
            == scene::TextInputRequestResult::rejected
        );
    }
    REQUIRE(SDL_GetTextInputArea(window, &rect, &cursor));
    CHECK(rect.x == -3);
    CHECK(rect.y == 7);
    CHECK(rect.w == 2);
    CHECK(rect.h == 20);
    CHECK(
        service->request_keyboard_visibility(session, true)
        == scene::TextInputRequestResult::unsupported
    );
    CHECK_FALSE(
        scene::has_capability(service->capabilities(), scene::TextInputCapabilities::soft_keyboard)
    );
    CHECK_FALSE(
        scene::has_capability(
            service->capabilities(),
            scene::TextInputCapabilities::visibility_feedback
        )
    );
    CHECK_FALSE(
        scene::has_capability(service->capabilities(), scene::TextInputCapabilities::occlusion)
    );
    service->end_session(session, scene::TextInputEndReason::focus_lost);
    CHECK(service->update_caret_area(session, area) == scene::TextInputRequestResult::unavailable);
    SDL_zero(rect);
    cursor = -1;
    REQUIRE(SDL_GetTextInputArea(window, &rect, &cursor));
    CHECK(rect.x == 0);
    CHECK(rect.y == 0);
    CHECK(rect.w == 0);
    CHECK(rect.h == 0);
    CHECK(cursor == 0);
}

namespace
{
    struct TextInputStartProbe {
        static constexpr const char* property = "nandina.test.text-input-start-probe";
        int calls = 0;
        SDL_PropertiesID last_properties = 0;
        Sint64 type = -1;
        bool multiline = false;
        bool explicit_multiline = false;
        bool active_before_start = false;
        bool fail = false;

        static auto SDLCALL start(SDL_Window* window, const SDL_PropertiesID properties) -> bool {
            auto* probe = static_cast<TextInputStartProbe*>(
                SDL_GetPointerProperty(SDL_GetWindowProperties(window), property, nullptr)
            );
            if (probe == nullptr) {
                return false;
            }
            ++probe->calls;
            probe->active_before_start = SDL_TextInputActive(window);
            probe->last_properties = properties;
            probe->type = SDL_GetNumberProperty(properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER, -1);
            probe->explicit_multiline =
                SDL_HasProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN);
            probe->multiline =
                SDL_GetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, false);
            return !probe->fail && SDL_StartTextInputWithProperties(window, properties);
        }
    };
} // namespace

TEST_CASE(
    "SDL text sessions forward purpose and explicit multiline properties",
    "[sdl][input][text][properties]"
) {
    PlatformInputFixture fixture;
    const auto purpose = GENERATE(
        scene::TextInputPurpose::text,
        scene::TextInputPurpose::password,
        scene::TextInputPurpose::email,
        scene::TextInputPurpose::number
    );
    const bool multiline = GENERATE(false, true);
    const bool conflicting_hint = GENERATE(false, true);
    // The session request must win over either global SDL default.
    SDL_SetHint(SDL_HINT_RETURN_KEY_HIDES_IME, conflicting_hint ? "1" : "0");
    auto* window = SDL_GetWindowFromID(fixture.window_id);
    TextInputStartProbe probe;
    REQUIRE(SDL_SetPointerProperty(
        SDL_GetWindowProperties(window),
        TextInputStartProbe::property,
        &probe
    ));
    app::detail::SdlTextInputService service(window, TextInputStartProbe::start);
    const scene::TextInputSession session {.id = 19};
    REQUIRE(
        service.begin_session({.session = session, .purpose = purpose, .multiline = multiline})
        == scene::TextInputRequestResult::accepted
    );
    REQUIRE(probe.calls == 1);
    REQUIRE(probe.last_properties != 0);
    CHECK_FALSE(probe.active_before_start);
    const auto expected = purpose == scene::TextInputPurpose::text ? SDL_TEXTINPUT_TYPE_TEXT
        : purpose == scene::TextInputPurpose::password ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN
        : purpose == scene::TextInputPurpose::email    ? SDL_TEXTINPUT_TYPE_TEXT_EMAIL
                                                       : SDL_TEXTINPUT_TYPE_NUMBER;
    CHECK(probe.type == expected);
    CHECK(probe.explicit_multiline);
    CHECK(probe.multiline == multiline);
    CHECK(SDL_TextInputActive(window));
    // The temporary group was released after SDL consumed it.
    CHECK(
        SDL_GetPropertyType(probe.last_properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER)
        == SDL_PROPERTY_TYPE_INVALID
    );
    service.end_session(session, scene::TextInputEndReason::focus_lost);
    CHECK_FALSE(SDL_TextInputActive(window));
    // A subsequent plain single-line editor must not inherit password/email/multiline settings.
    REQUIRE(
        service.begin_session({.session = {.id = 20}}) == scene::TextInputRequestResult::accepted
    );
    CHECK(probe.calls == 2);
    CHECK(probe.type == SDL_TEXTINPUT_TYPE_TEXT);
    CHECK(probe.explicit_multiline);
    CHECK_FALSE(probe.multiline);
    service.end_session({.id = 20}, scene::TextInputEndReason::focus_lost);
    SDL_ResetHint(SDL_HINT_RETURN_KEY_HIDES_IME);
    SDL_ClearProperty(SDL_GetWindowProperties(window), TextInputStartProbe::property);
}

TEST_CASE(
    "SDL applies live editor changes without moving focus",
    "[sdl][input][text][properties]"
) {
    PlatformInputFixture fixture;
    auto* window = SDL_GetWindowFromID(fixture.window_id);
    TextInputStartProbe probe;
    REQUIRE(SDL_SetPointerProperty(
        SDL_GetWindowProperties(window),
        TextInputStartProbe::property,
        &probe
    ));
    app::detail::SdlTextInputService service(window, TextInputStartProbe::start);
    scene::NanSceneTree tree;
    auto field = widget::TextField::create();
    tree.set_root(field);
    tree.set_text_input_service(&service);
    tree.set_focus(field.get());
    REQUIRE(probe.calls == 1);

    field->set_input_purpose(scene::TextInputPurpose::password);
    CHECK(probe.calls == 2);
    CHECK_FALSE(probe.active_before_start);
    CHECK(probe.type == SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN);
    field->set_read_only(true);
    CHECK_FALSE(SDL_TextInputActive(window));
    field->set_input_purpose(scene::TextInputPurpose::email);
    CHECK(probe.calls == 2);
    field->set_read_only(false);
    CHECK(probe.calls == 3);
    CHECK(probe.type == SDL_TEXTINPUT_TYPE_TEXT_EMAIL);
    CHECK(SDL_TextInputActive(window));
    CHECK(tree.focused_node() == field.get());
    tree.set_text_input_service(nullptr);
    SDL_ClearProperty(SDL_GetWindowProperties(window), TextInputStartProbe::property);
}

TEST_CASE(
    "SDL session start failures do not publish a new session",
    "[sdl][input][text][properties]"
) {
    PlatformInputFixture fixture;
    auto* window = SDL_GetWindowFromID(fixture.window_id);
    TextInputStartProbe probe;
    REQUIRE(SDL_SetPointerProperty(
        SDL_GetWindowProperties(window),
        TextInputStartProbe::property,
        &probe
    ));
    app::detail::SdlTextInputService service(window, TextInputStartProbe::start);
    RecordingTextInputSink sink;
    service.set_sink(&sink);
    const scene::TextInputSession session {.id = 21};
    CHECK(service.begin_session({}) == scene::TextInputRequestResult::rejected);
    CHECK(
        service.begin_session(
            {.session = session, .purpose = static_cast<scene::TextInputPurpose>(255)}
        )
        == scene::TextInputRequestResult::rejected
    );
    CHECK(probe.calls == 0);
    probe.fail = true;
    CHECK(
        service.begin_session({.session = session}) == scene::TextInputRequestResult::unavailable
    );
    CHECK(probe.calls == 1);
    CHECK(
        SDL_GetPropertyType(probe.last_properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER)
        == SDL_PROPERTY_TYPE_INVALID
    );
    // A failed typed start must leave the legacy committed-text bootstrap running.
    CHECK(SDL_TextInputActive(window));
    service.dispatch({.type = scene::TextInputEventType::composition_committed, .text = "ignored"});
    CHECK(sink.commits == 0);
    probe.fail = false;
    REQUIRE(service.begin_session({.session = session}) == scene::TextInputRequestResult::accepted);
    service.dispatch(
        {.type = scene::TextInputEventType::composition_committed, .text = "accepted"}
    );
    CHECK(sink.commits == 1);
    CHECK(sink.last_session == session);
    probe.fail = true;
    CHECK(
        service.begin_session({.session = {.id = 22}}) == scene::TextInputRequestResult::unavailable
    );
    service.dispatch(
        {.type = scene::TextInputEventType::composition_committed, .text = "existing session"}
    );
    CHECK(sink.commits == 2);
    CHECK(sink.last_session == session);
    service.end_session(session, scene::TextInputEndReason::focus_lost);
    app::detail::SdlTextInputService missing_window(nullptr);
    CHECK(
        missing_window.begin_session({.session = session})
        == scene::TextInputRequestResult::unavailable
    );
    SDL_ClearProperty(SDL_GetWindowProperties(window), TextInputStartProbe::property);
}

TEST_CASE(
    "SDL system theme adapter merges appearance and reacts to theme events",
    "[sdl][system-preferences]"
) {
    REQUIRE(
        app::detail::appearance_from_sdl_theme(SDL_SYSTEM_THEME_LIGHT)
        == theme::ColorAppearance::light
    );
    REQUIRE(
        app::detail::appearance_from_sdl_theme(SDL_SYSTEM_THEME_DARK)
        == theme::ColorAppearance::dark
    );
    REQUIRE_FALSE(app::detail::appearance_from_sdl_theme(SDL_SYSTEM_THEME_UNKNOWN).has_value());

    class FakePlatformPrefs final: public app::ISystemPreferencesSource {
    public:
        [[nodiscard]] auto snapshot() const -> app::SystemPreferencesSnapshot override {
            return current;
        }
        [[nodiscard]] auto poll_changes()
            -> std::optional<app::SystemPreferencesSnapshot> override {
            if (!pending) {
                return std::nullopt;
            }
            pending = false;
            return current;
        }

        app::SystemPreferencesSnapshot current;
        bool pending = false;
    };

    SDL_SystemTheme current_sdl = SDL_SYSTEM_THEME_UNKNOWN;
    auto backend = std::make_unique<FakePlatformPrefs>();
    auto* raw_backend = backend.get();
    raw_backend->current = {
        .text_scale = 1.25F,
        .appearance = theme::ColorAppearance::dark,
        .reduced_motion = true,
    };

    app::detail::SdlSystemPreferencesSource source(std::move(backend), [&] { return current_sdl; });

    // When SDL reports UNKNOWN, platform fallback appearance is preserved.
    const auto initial = source.snapshot();
    REQUIRE(initial.text_scale == 1.25F);
    REQUIRE(initial.appearance == theme::ColorAppearance::dark);
    REQUIRE(initial.reduced_motion == true);
    REQUIRE_FALSE(source.poll_changes().has_value());

    // SDL theme change event overrides platform appearance immediately on next poll.
    current_sdl = SDL_SYSTEM_THEME_LIGHT;
    source.notify_theme_changed();
    const auto after_sdl = source.poll_changes();
    REQUIRE(after_sdl.has_value());
    REQUIRE(after_sdl->appearance == theme::ColorAppearance::light);
    REQUIRE(after_sdl->text_scale == 1.25F);
    REQUIRE(after_sdl->reduced_motion == true);

    // Repeated notification with unchanged SDL theme emits nothing.
    source.notify_theme_changed();
    REQUIRE_FALSE(source.poll_changes().has_value());

    // Platform update for text_scale keeps SDL's active light appearance.
    raw_backend->current.text_scale = 1.5F;
    raw_backend->current.appearance = theme::ColorAppearance::dark;
    raw_backend->pending = true;
    const auto after_platform = source.poll_changes();
    REQUIRE(after_platform.has_value());
    REQUIRE(after_platform->appearance == theme::ColorAppearance::light);
    REQUIRE(after_platform->text_scale == 1.5F);

    // Transitioning SDL theme from LIGHT/DARK back to UNKNOWN falls back to platform appearance.
    current_sdl = SDL_SYSTEM_THEME_DARK;
    source.notify_theme_changed();
    const auto to_dark = source.poll_changes();
    REQUIRE(to_dark.has_value());
    REQUIRE(to_dark->appearance == theme::ColorAppearance::dark);

    raw_backend->current.appearance = theme::ColorAppearance::light;
    raw_backend->pending = true;
    REQUIRE_FALSE(source.poll_changes().has_value());

    current_sdl = SDL_SYSTEM_THEME_UNKNOWN;
    source.notify_theme_changed();
    const auto back_to_platform = source.poll_changes();
    REQUIRE(back_to_platform.has_value());
    REQUIRE(back_to_platform->appearance == theme::ColorAppearance::light);

    // Calling poll_changes() before snapshot() must still capture the initial platform baseline.
    auto fresh_backend = std::make_unique<FakePlatformPrefs>();
    fresh_backend->current = {
        .text_scale = 1.5F,
        .appearance = theme::ColorAppearance::dark,
        .reduced_motion = true,
    };
    app::detail::SdlSystemPreferencesSource unbaselined(std::move(fresh_backend), [] {
        return SDL_SYSTEM_THEME_UNKNOWN;
    });
    const auto first_poll = unbaselined.poll_changes();
    REQUIRE(first_poll.has_value());
    REQUIRE(first_poll->text_scale == 1.5F);
    REQUIRE(first_poll->appearance == theme::ColorAppearance::dark);
    REQUIRE(first_poll->reduced_motion == true);
}

TEST_CASE(
    "SdlPlatformWindow exposes a system preferences source and processes theme events",
    "[sdl][system-preferences]"
) {
    app::WindowConfig config;
    config.width = 160;
    config.height = 120;
    config.vsync = false;
    config.target_fps = 0;

    app::detail::SdlPlatformWindow window;
    REQUIRE(window.create(config));
    REQUIRE(window.system_preferences_source() != nullptr);

    SDL_Event event {};
    event.type = SDL_EVENT_SYSTEM_THEME_CHANGED;
    REQUIRE(SDL_PushEvent(&event));
    app::FrameInput input {};
    window.poll_input(input);

    // Under dummy video driver SDL_GetSystemTheme stays UNKNOWN, so poll must remain safe.
    (void)window.system_preferences_source()->poll_changes();
    window.destroy();
    REQUIRE(window.system_preferences_source() == nullptr);
}

TEST_CASE(
    "SDL host declares composition rendering before video setup",
    "[sdl][input][text][ime-ui]"
) {
    SDL_ResetHint(SDL_HINT_IME_IMPLEMENTED_UI);
    app::WindowConfig config;
    config.width = 160;
    config.height = 120;
    config.vsync = false;
    config.target_fps = 0;
    {
        app::detail::SdlPlatformWindow window;
        REQUIRE(window.create(config));
        const auto* hint = SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI);
        REQUIRE(hint != nullptr);
        CHECK(std::string_view(hint) == "composition");
    }
    // Explicit host/operator settings still take precedence over the framework default.
    REQUIRE(SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "none"));
    {
        app::detail::SdlPlatformWindow window;
        REQUIRE(window.create(config));
        CHECK(std::string_view(SDL_GetHint(SDL_HINT_IME_IMPLEMENTED_UI)) == "none");
    }
    SDL_ResetHint(SDL_HINT_IME_IMPLEMENTED_UI);
}

TEST_CASE(
    "make_present_transfer_plan preserves 1:1 unscaled copy dimensions across resize mismatches",
    "[app][present][transfer]"
) {
    using app::detail::make_present_transfer_plan;

    const auto matched = make_present_transfer_plan(800U, 600U, 800U, 600U);
    CHECK(matched.copy_width == 800U);
    CHECK(matched.copy_height == 600U);
    CHECK_FALSE(matched.clear_uncovered_margin);

    // Swapchain larger than rendered target (async expand): copy stays 1:1 at target size and
    // uncovers right/bottom margin for background clear instead of stretching fixed widgets.
    const auto expanded = make_present_transfer_plan(800U, 600U, 920U, 640U);
    CHECK(expanded.copy_width == 800U);
    CHECK(expanded.copy_height == 600U);
    CHECK(expanded.clear_uncovered_margin);

    // Swapchain smaller than rendered target (async shrink): copy clips 1:1 to swapchain bounds.
    const auto shrunk = make_present_transfer_plan(920U, 640U, 800U, 600U);
    CHECK(shrunk.copy_width == 800U);
    CHECK(shrunk.copy_height == 600U);
    CHECK_FALSE(shrunk.clear_uncovered_margin);

    // Opposite-axis mismatches: any swapchain axis exceeding copy dimension requires margin clear.
    const auto wider_target_taller_swap = make_present_transfer_plan(920U, 600U, 800U, 640U);
    CHECK(wider_target_taller_swap.copy_width == 800U);
    CHECK(wider_target_taller_swap.copy_height == 600U);
    CHECK(wider_target_taller_swap.clear_uncovered_margin);

    const auto taller_target_wider_swap = make_present_transfer_plan(800U, 640U, 920U, 600U);
    CHECK(taller_target_wider_swap.copy_width == 800U);
    CHECK(taller_target_wider_swap.copy_height == 600U);
    CHECK(taller_target_wider_swap.clear_uncovered_margin);

    // Zero dimensions: zero target clears non-zero swapchain without blitting; zero swapchain is a
    // pure no-op.
    const auto zero_target = make_present_transfer_plan(0U, 600U, 800U, 600U);
    CHECK(zero_target.copy_width == 0U);
    CHECK(zero_target.copy_height == 0U);
    CHECK(zero_target.clear_uncovered_margin);

    const auto zero_swapchain = make_present_transfer_plan(800U, 600U, 0U, 0U);
    CHECK(zero_swapchain.copy_width == 0U);
    CHECK(zero_swapchain.copy_height == 0U);
    CHECK_FALSE(zero_swapchain.clear_uncovered_margin);
}

TEST_CASE(
    "SDL text input service deduplicates identical caret rectangles and refreshes on scale or session change",
    "[sdl][input][text][caret][dedup]"
) {
    PlatformInputFixture fixture;
    auto* window = SDL_GetWindowFromID(fixture.window_id);
    app::detail::SdlTextInputService service(window);
    const scene::TextInputSession first {.id = 31};
    REQUIRE(service.begin_session({.session = first}) == scene::TextInputRequestResult::accepted);

    const scene::TextInputArea area {
        .caret = foundation::NanRect::from_xywh(20.0F, 30.0F, 2.0F, 18.0F),
        .window = foundation::NanRect::from_xywh(0.0F, 0.0F, 400.0F, 300.0F),
    };
    REQUIRE(service.update_caret_area(first, area) == scene::TextInputRequestResult::accepted);
    SDL_Rect rect {};
    REQUIRE(SDL_GetTextInputArea(window, &rect, nullptr));
    CHECK(rect.x == 20);
    CHECK(rect.y == 30);
    CHECK(rect.w == 2);
    CHECK(rect.h == 18);

    // Overwrite SDL's rect directly to prove an unchanged update is deduplicated rather than
    // hammering Win32 IMM/TSF every frame.
    const SDL_Rect sentinel {.x = 99, .y = 99, .w = 9, .h = 9};
    REQUIRE(SDL_SetTextInputArea(window, &sentinel, 0));
    REQUIRE(service.update_caret_area(first, area) == scene::TextInputRequestResult::accepted);
    REQUIRE(SDL_GetTextInputArea(window, &rect, nullptr));
    CHECK(rect.x == 99);
    CHECK(rect.y == 99);

    // Changing content scale produces a different native rectangle and must immediately re-send.
    service.set_window_scale(2.0F);
    REQUIRE(service.update_caret_area(first, area) == scene::TextInputRequestResult::accepted);
    REQUIRE(SDL_GetTextInputArea(window, &rect, nullptr));
    CHECK(rect.x == 40);
    CHECK(rect.y == 60);
    CHECK(rect.w == 4);
    CHECK(rect.h == 36);

    // A new session must reset deduplication even when the caret rectangle matches the previous
    // session's last rectangle.
    service.end_session(first, scene::TextInputEndReason::focus_lost);
    const scene::TextInputSession second {.id = 32};
    REQUIRE(service.begin_session({.session = second}) == scene::TextInputRequestResult::accepted);
    REQUIRE(SDL_SetTextInputArea(window, &sentinel, 0));
    REQUIRE(service.update_caret_area(second, area) == scene::TextInputRequestResult::accepted);
    REQUIRE(SDL_GetTextInputArea(window, &rect, nullptr));
    CHECK(rect.x == 40);
    CHECK(rect.y == 60);
    service.end_session(second, scene::TextInputEndReason::focus_lost);
}
