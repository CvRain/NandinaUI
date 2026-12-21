#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/app/platform_window.hpp>
#include <nandina/app/window_config.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/spinner.hpp>
#include <nandina/widget/text_field.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <atomic>
#include <cstdlib>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
    class BackendEnvironment {
    public:
        BackendEnvironment() {
            if (const auto* value = std::getenv("NANDINA_WINDOW_BACKEND")) {
                previous_ = value;
            }
            set("auto");
        }

        ~BackendEnvironment() {
            if (previous_) {
                set(previous_->c_str());
            }
            else {
#ifdef _WIN32
                _putenv_s("NANDINA_WINDOW_BACKEND", "");
#else
                unsetenv("NANDINA_WINDOW_BACKEND");
#endif
            }
        }

        static void set(const char* value) {
#ifdef _WIN32
            _putenv_s("NANDINA_WINDOW_BACKEND", value);
#else
            setenv("NANDINA_WINDOW_BACKEND", value, 1);
#endif
        }

    private:
        std::optional<std::string> previous_;
    };
} // namespace

TEST_CASE("retired and unknown backend names are rejected", "[app][window]") {
    using namespace nandina::app;
    BackendEnvironment environment;
    REQUIRE_FALSE(parse_window_backend("raylib"));
    REQUIRE_FALSE(parse_window_backend("unknown"));
    REQUIRE(parse_window_backend("SDL3") == WindowBackend::sdl3);
    REQUIRE(parse_window_backend("sdl") == WindowBackend::sdl3);
    REQUIRE(parse_window_backend("auto") == WindowBackend::automatic);
    BackendEnvironment::set("raylib");
    REQUIRE_THROWS_AS(default_window_backend(), std::invalid_argument);
    BackendEnvironment::set("unknown");
    REQUIRE_THROWS_AS(default_window_backend(), std::invalid_argument);
}

TEST_CASE("automatic backend and null platform reset follow this build", "[app][window]") {
    using namespace nandina::app;
    BackendEnvironment environment;
    NanApplication application(
        NanApplicationConfig {.default_font_policy = DefaultFontPolicy::legacy_builtin}
    );
    NanWindow window(application, {});
    window.set_platform_window(nullptr);
#ifdef NANDINA_TEST_HAS_SDL
    REQUIRE(default_window_backend() == WindowBackend::sdl3);
    REQUIRE(window.platform_name() == "sdl3");
    REQUIRE(window.platform_backend() == WindowBackend::sdl3);
#else
    REQUIRE(default_window_backend() == WindowBackend::automatic);
    REQUIRE(window.platform_name() == "none");
    REQUIRE_THROWS_WITH(
        window.open(),
        "NanWindow: no window backend; enable SDL3 or inject IPlatformWindow"
    );
    REQUIRE_THROWS_AS(
        NanWindow(application, WindowConfig {.backend = WindowBackend::sdl3}),
        std::invalid_argument
    );
#endif
    REQUIRE_THROWS_AS(
        NanWindow(application, WindowConfig {.backend = static_cast<WindowBackend>(1)}),
        std::invalid_argument
    );
}

namespace
{
    class CountingRenderDevice final: public nandina::render::IRenderDevice {
    public:
        explicit CountingRenderDevice(int& begin_counter): begin_frames(begin_counter) {}

        void begin_frame() override {
            ++begin_frames;
        }
        void end_frame() override {}
        void set_clip(const nandina::foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(
            const nandina::foundation::NanRect&,
            const nandina::foundation::NanColor&
        ) override {}
        void draw_rect_outline(
            const nandina::foundation::NanRect&,
            float,
            const nandina::foundation::NanColor&
        ) override {}
        void draw_rounded_rect_outline(
            const nandina::foundation::NanRect&,
            float,
            float,
            const nandina::foundation::NanColor&
        ) override {}
        void draw_rounded_rect(
            const nandina::foundation::NanRect&,
            float,
            const nandina::foundation::NanColor&
        ) override {}
        void draw_line(
            const nandina::foundation::NanPoint&,
            const nandina::foundation::NanPoint&,
            float,
            const nandina::foundation::NanColor&
        ) override {}
        void draw_circle(
            const nandina::foundation::NanPoint&,
            float,
            const nandina::foundation::NanColor&
        ) override {}
        void draw_text(
            std::string_view,
            const nandina::foundation::NanPoint&,
            float,
            const nandina::foundation::NanColor&
        ) override {}
        [[nodiscard]] auto supports_alpha_textures() const -> bool override {
            return true;
        }
        [[nodiscard]] auto create_alpha_texture(int, int, std::span<const std::uint8_t>)
            -> nandina::render::TextureHandle override {
            return nandina::render::TextureHandle {next_texture_++};
        }

        int& begin_frames;
        std::uint64_t next_texture_ = 1;
    };

    class MockIdlePlatform final: public nandina::app::IPlatformWindow {
    public:
        auto create(const nandina::app::WindowConfig& config) -> bool override {
            ready = true;
            width = static_cast<float>(config.width);
            height = static_cast<float>(config.height);
            return true;
        }
        void destroy() override {
            ready = false;
        }
        [[nodiscard]] auto is_ready() const -> bool override {
            return ready;
        }
        [[nodiscard]] auto should_close() const -> bool override {
            return !ready;
        }
        [[nodiscard]] auto screen_size() const -> nandina::foundation::NanSize override {
            return nandina::foundation::NanSize(width, height);
        }
        [[nodiscard]] auto drawable_size() const -> nandina::foundation::NanSize override {
            return nandina::foundation::NanSize(width, height);
        }
        [[nodiscard]] auto frame_time() const -> float override {
            return next_dt;
        }
        [[nodiscard]] auto display_scale() const -> float override {
            return 1.0F;
        }
        void poll_input(nandina::app::FrameInput&) override {}
        void wait_events(const int timeout_ms) override {
            wait_timeouts.push_back(timeout_ms);
        }
        void wake_event_loop() override {
            wake_calls.fetch_add(1, std::memory_order_relaxed);
        }
        [[nodiscard]] auto consume_redraw_request() -> bool override {
            const bool requested = redraw_requested;
            redraw_requested = false;
            return requested;
        }
        void present() override {
            ++presents;
        }
        void set_clipboard_text(std::string_view) override {}
        [[nodiscard]] auto clipboard_text() const -> std::string override {
            return {};
        }
        [[nodiscard]] auto make_render_device()
            -> std::unique_ptr<nandina::render::IRenderDevice> override {
            return std::make_unique<CountingRenderDevice>(begin_frames);
        }
        [[nodiscard]] auto name() const -> std::string_view override {
            return "mock-idle";
        }

        bool ready = false;
        float width = 640.0F;
        float height = 480.0F;
        float next_dt = 1.0F / 60.0F;
        bool redraw_requested = false;
        int begin_frames = 0;
        int presents = 0;
        std::vector<int> wait_timeouts;
        std::atomic<int> wake_calls {0};
    };
} // namespace

TEST_CASE(
    "WindowConfig defaults to on_demand frame mode and low_power GPU",
    "[app][window][idle]"
) {
    const nandina::app::WindowConfig cfg {};
    REQUIRE(cfg.frame_mode == nandina::app::FrameMode::on_demand);
    REQUIRE(cfg.gpu_power == nandina::app::GpuPowerPreference::low_power);
}

TEST_CASE(
    "NanWindow on_demand mode skips idle renders, sleeps on timers, and wakes on mutations/async",
    "[app][window][idle]"
) {
    using namespace nandina;

    app::NanApplication application(
        app::NanApplicationConfig {.default_font_policy = app::DefaultFontPolicy::legacy_builtin}
    );
    app::NanWindow window(
        application,
        app::WindowConfig {
            .width = 400,
            .height = 300,
            .frame_mode = app::FrameMode::on_demand,
        }
    );
    auto mock_owned = std::make_unique<MockIdlePlatform>();
    auto* mock = mock_owned.get();
    window.set_platform_window(std::move(mock_owned));

    auto column = widget::Column::create();
    auto label = widget::Label::create(application.graph(), "static", theme::default_theme());
    auto spinner = widget::Spinner::create();
    spinner->set_visible(false);
    auto field = widget::TextField::create("type");
    column->add(label).add(spinner).add(field);
    window.set_content(column);

    window.open();

    // Frame 1: initial paint renders once, then window settles into idle.
    window.tick();
    REQUIRE(mock->begin_frames == 1);
    REQUIRE(mock->presents == 1);
    REQUIRE(window.is_idle());

    // Subsequent idle wait + tick with no changes skips rendering & presenting completely.
    window.wait_if_idle();
    REQUIRE(mock->wait_timeouts.size() == 1);
    REQUIRE(mock->wait_timeouts.back() == -1);
    window.tick();
    REQUIRE(mock->begin_frames == 1);
    REQUIRE(mock->presents == 1);

    // Widget state mutation marks paint dirty and triggers exactly one redraw.
    label->set_text("updated");
    REQUIRE_FALSE(window.is_idle());
    window.tick();
    REQUIRE(mock->begin_frames == 2);
    REQUIRE(mock->presents == 2);
    REQUIRE(window.is_idle());

    // Platform expose / redraw request triggers one redraw.
    mock->redraw_requested = true;
    window.tick();
    REQUIRE(mock->begin_frames == 3);
    REQUIRE(mock->presents == 3);

    // Visible active Spinner keeps the window out of idle (continuous animation).
    spinner->set_visible(true);
    window.tick();
    REQUIRE(mock->begin_frames == 4);
    REQUIRE_FALSE(window.is_idle());
    window.tick();
    REQUIRE(mock->begin_frames == 5);
    REQUIRE_FALSE(window.is_idle());

    // Hiding the Spinner lets the window render the hide once and settle back to idle.
    spinner->set_visible(false);
    window.tick();
    REQUIRE(mock->begin_frames == 6);
    REQUIRE(window.is_idle());

    // Focused TextField with blinking enabled requests a bounded caret-blink timer wakeup.
    field->set_caret_style(widget::CaretStyle {.blink = true, .blink_interval = 0.53F});
    window.scene_tree().set_focus(field.get());
    window.tick();
    REQUIRE(mock->begin_frames == 7);
    REQUIRE(window.is_idle());
    window.wait_if_idle();
    REQUIRE(mock->wait_timeouts.size() == 2);
    REQUIRE(mock->wait_timeouts.back() > 0);
    REQUIRE(mock->wait_timeouts.back() <= 600);

    // Advancing past the blink interval after timed sleep toggles caret and paints 1 frame.
    mock->next_dt = 0.6F;
    window.tick();
    REQUIRE(mock->begin_frames == 8);

    // Posting an async UI task from a worker thread immediately invokes platform wake_event_loop().
    const int before_wake = mock->wake_calls.load();
    std::thread worker([&] {
        (void)application.dispatcher().post([&] { label->set_text("from-worker"); });
    });
    worker.join();
    REQUIRE(mock->wake_calls.load() == before_wake + 1);
    REQUIRE_FALSE(window.is_idle());
    window.tick();
    REQUIRE(mock->begin_frames == 9);
    REQUIRE(label->text() == "from-worker");

    window.close();
}

TEST_CASE("NanWindow continuous mode renders every tick", "[app][window][idle]") {
    using namespace nandina;

    app::NanApplication application(
        app::NanApplicationConfig {.default_font_policy = app::DefaultFontPolicy::legacy_builtin}
    );
    app::NanWindow window(
        application,
        app::WindowConfig {
            .width = 320,
            .height = 240,
            .frame_mode = app::FrameMode::continuous,
        }
    );
    auto mock_owned = std::make_unique<MockIdlePlatform>();
    auto* mock = mock_owned.get();
    window.set_platform_window(std::move(mock_owned));
    window.set_content(widget::Label::create(application.graph(), "loop", theme::default_theme()));

    window.open();
    for (int i = 1; i <= 4; ++i) {
        REQUIRE_FALSE(window.is_idle());
        window.wait_if_idle();
        window.tick();
        REQUIRE(mock->begin_frames == i);
        REQUIRE(mock->presents == i);
    }
    REQUIRE(mock->wait_timeouts.empty());
    window.close();
}
