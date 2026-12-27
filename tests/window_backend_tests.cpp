#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/app/platform_window.hpp>
#include <nandina/app/window_config.hpp>
#include <nandina/render/texture_cache.hpp>
#include <nandina/widget/breadcrumb.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/layout.hpp>
#include <nandina/widget/pagination.hpp>
#include <nandina/widget/select.hpp>
#include <nandina/widget/spinner.hpp>
#include <nandina/widget/tabs.hpp>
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
        explicit CountingRenderDevice(
            int& begin_counter,
            bool* destroyed_flag = nullptr,
            int* destroy_after_dead = nullptr
        ):
            begin_frames(begin_counter),
            destroyed_flag_(destroyed_flag),
            destroy_after_dead_(destroy_after_dead) {}

        ~CountingRenderDevice() override {
            invalidate_resources();
            if (destroyed_flag_ != nullptr) {
                *destroyed_flag_ = true;
            }
        }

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
        void destroy_texture(nandina::render::TextureHandle) override {
            if (destroyed_flag_ != nullptr && *destroyed_flag_ && destroy_after_dead_ != nullptr) {
                ++(*destroy_after_dead_);
            }
        }

        int& begin_frames;
        bool* destroyed_flag_ = nullptr;
        int* destroy_after_dead_ = nullptr;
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
        void poll_input(nandina::app::FrameInput& out) override {
            if (!queued_events.empty()) {
                out.events.insert(
                    out.events.end(),
                    std::make_move_iterator(queued_events.begin()),
                    std::make_move_iterator(queued_events.end())
                );
                queued_events.clear();
            }
        }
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
            device_destroyed = false;
            return std::make_unique<CountingRenderDevice>(
                begin_frames,
                &device_destroyed,
                &destroy_after_dead
            );
        }
        [[nodiscard]] auto name() const -> std::string_view override {
            return "mock-idle";
        }

        bool ready = false;
        float width = 640.0F;
        float height = 480.0F;
        float next_dt = 1.0F / 60.0F;
        bool redraw_requested = false;
        bool device_destroyed = false;
        int destroy_after_dead = 0;
        int begin_frames = 0;
        int presents = 0;
        std::vector<int> wait_timeouts;
        std::vector<nandina::app::FrameEvent> queued_events;
        std::atomic<int> wake_calls {0};
    };

    class SpyProcessNode final: public nandina::scene::NanControl {
    public:
        void on_process(const float dt) override {
            process_dts.push_back(dt);
        }

        std::vector<float> process_dts;
    };

    class SpyFrameWindow final: public nandina::app::NanWindow {
    public:
        using NanWindow::NanWindow;

        std::vector<float> on_frame_dts;

    protected:
        void on_frame(const float dt) override {
            on_frame_dts.push_back(dt);
        }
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

TEST_CASE(
    "CachedTexture and surviving widgets safely outlive render device teardown",
    "[app][window][teardown][lifetime]"
) {
    using namespace nandina;

    SECTION("CachedTexture does not call destroy_texture on a destroyed device") {
        int frames = 0;
        bool destroyed = false;
        int destroy_after_dead = 0;
        std::shared_ptr<render::CachedTexture> surviving;
        {
            CountingRenderDevice device(frames, &destroyed, &destroy_after_dead);
            surviving = std::make_shared<render::CachedTexture>(
                device,
                render::TextureHandle {42},
                foundation::NanSize(16.0F, 16.0F)
            );
        }
        REQUIRE(destroyed);
        surviving.reset();
        REQUIRE(destroy_after_dead == 0);
    }

    SECTION("retained widgets survive NanWindow::close() and detach font context cleanly") {
        app::NanApplication application(
            app::NanApplicationConfig {
                .default_font_policy = app::DefaultFontPolicy::legacy_builtin
            }
        );
        app::NanWindow window(
            application,
            app::WindowConfig {
                .width = 480,
                .height = 360,
                .frame_mode = app::FrameMode::on_demand,
            }
        );
        auto mock_owned = std::make_unique<MockIdlePlatform>();
        auto* mock = mock_owned.get();
        window.set_platform_window(std::move(mock_owned));

        auto label = widget::Label::create(application.graph(), "retained", theme::default_theme());
        auto select = widget::Select::create({"One", "Two"});
        auto tabs = widget::Tabs::create({"A", "B"});
        auto breadcrumb = widget::Breadcrumb::create();
        breadcrumb->add_item("Home", [] {});
        breadcrumb->add_item("Current");
        auto pagination = widget::Pagination::create();
        pagination->set_page_count(5);
        pagination->set_current_page(1);

        auto column = widget::Column::create();
        column->add(label).add(select).add(tabs).add(breadcrumb).add(pagination);
        window.set_content(column);

        window.open();
        window.tick();
        REQUIRE(mock->begin_frames == 1);

        window.close();
        REQUIRE(mock->device_destroyed);

        // Mutating detached widgets after window close must not touch dangling FontContext.
        label->set_text("after-close");
        select->set_options({"Three", "Four"});
        tabs->set_labels({"C", "D"});
        breadcrumb->add_item("Tail");
        pagination->set_page_count(3);

        column.reset();
        label.reset();
        select.reset();
        tabs.reset();
        breadcrumb.reset();
        pagination.reset();
        REQUIRE(mock->destroy_after_dead == 0);
    }
}

TEST_CASE(
    "NanWindow timed idle wakeup runs process once and keeps positive bounded dt on input",
    "[app][window][idle]"
) {
    using namespace nandina;

    app::NanApplication application(
        app::NanApplicationConfig {.default_font_policy = app::DefaultFontPolicy::legacy_builtin}
    );
    SpyFrameWindow window(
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

    auto spy = std::make_shared<SpyProcessNode>();
    auto field = widget::TextField::create("blink");
    field->set_caret_style(widget::CaretStyle {.blink = true, .blink_interval = 0.53F});
    auto column = widget::Column::create();
    column->add(spy).add(field);
    window.set_content(column);

    window.open();
    window.scene_tree().set_focus(field.get());
    window.tick();
    REQUIRE(window.is_idle());

    // Wake early from a timer-armed idle sleep due to pointer input:
    // on_process must run once (not twice) and on_frame must get bounded positive dt (not 0).
    spy->process_dts.clear();
    window.on_frame_dts.clear();
    window.wait_if_idle();
    mock->queued_events.emplace_back(
        scene::MouseMoveEvent(foundation::NanPoint(20.0F, 20.0F), foundation::NanPoint(2.0F, 0.0F))
    );
    mock->next_dt = 0.25F;
    window.tick();
    REQUIRE(spy->process_dts.size() == 1);
    REQUIRE(window.on_frame_dts.size() == 1);
    REQUIRE(spy->process_dts.back() > 0.0F);
    REQUIRE(spy->process_dts.back() <= (1.0F / 60.0F) + 1.0e-5F);
    REQUIRE(window.on_frame_dts.back() == spy->process_dts.back());

    // Pure timer wakeup (no input events): on_process still runs once with full elapsed sleep dt.
    REQUIRE(window.is_idle());
    spy->process_dts.clear();
    window.on_frame_dts.clear();
    window.wait_if_idle();
    mock->next_dt = 0.6F;
    window.tick();
    REQUIRE(spy->process_dts.size() == 1);
    REQUIRE(spy->process_dts.back() == 0.6F);
    REQUIRE(window.on_frame_dts.size() == 1);
    REQUIRE(window.on_frame_dts.back() <= (1.0F / 60.0F) + 1.0e-5F);

    window.close();
}

TEST_CASE(
    "UiDispatcher preserves surviving window wake callbacks across multi-window close",
    "[app][window][idle][multi-window]"
) {
    using namespace nandina;

    app::NanApplication application(
        app::NanApplicationConfig {.default_font_policy = app::DefaultFontPolicy::legacy_builtin}
    );
    app::NanWindow window_a(
        application,
        app::WindowConfig {.width = 320, .height = 240, .frame_mode = app::FrameMode::on_demand}
    );
    app::NanWindow window_b(
        application,
        app::WindowConfig {.width = 320, .height = 240, .frame_mode = app::FrameMode::on_demand}
    );
    auto mock_a_owned = std::make_unique<MockIdlePlatform>();
    auto* mock_a = mock_a_owned.get();
    auto mock_b_owned = std::make_unique<MockIdlePlatform>();
    window_a.set_platform_window(std::move(mock_a_owned));
    window_b.set_platform_window(std::move(mock_b_owned));

    window_a.open();
    window_b.open();
    window_b.close();

    const int before = mock_a->wake_calls.load();
    REQUIRE(application.dispatcher().post([] {}));
    REQUIRE(mock_a->wake_calls.load() == before + 1);
    (void)application.dispatcher().drain();

    window_a.close();
}
