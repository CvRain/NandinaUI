//
// Created by cvrain on 2026/7/4.
//

#include "nan_window.hpp"

#include "detail/application_font_access.hpp"
#if defined(NANDINA_HAS_SDL_BACKEND)
    #include "detail/sdl_platform_window.hpp"
#endif
#include "nan_application.hpp"

#if defined(__linux__)
    #include "detail/linux_clipboard.hpp"
#endif

#include "../foundation/nan_logger.hpp"
#include "../foundation/utf8.hpp"
#include "../render/draw_context.hpp"
#include "../scene/clipboard.hpp"
#include "../scene/control.hpp"
#include "../scene/input_event.hpp"
#include "../scene/overlay_host.hpp"
#include "../text/font_context_access.hpp"
#include "../text/font_pipeline.hpp"

#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

namespace nandina::app
{
    namespace
    {
        /// 窗口尺寸是否可当作布局/绘制目标。最小化或把窗口拖成零高（Windows 允许
        /// client 区域零高）时平台会返回零尺寸；`make_window_metrics()` 按契约拒绝
        /// 非正尺寸，因此帧循环必须先判定再采样，不能让它抛进宿主主循环。
        [[nodiscard]] auto is_drawable_window_size(const foundation::NanSize size) -> bool {
            return std::isfinite(size.get_width()) && std::isfinite(size.get_height())
                && size.is_valid();
        }

        /// 把 `IPlatformWindow` 的剪贴板接成 `scene::IClipboard`。
        ///
        /// 行为与搬迁前一致：Linux/Wayland 会话下先走项目自己的 Wayland 细节实现
        /// （`app/detail/linux_clipboard`），失败或非 Wayland 时回退到平台实现。
        /// 平台实现提供原生剪贴板。
        class PlatformClipboard final: public scene::IClipboard {
        public:
            explicit PlatformClipboard(IPlatformWindow& platform): platform_(&platform) {}

            [[nodiscard]] auto read_text() const -> std::optional<std::string> override {
#if defined(__linux__)
                if (detail::is_wayland_session(std::getenv("WAYLAND_DISPLAY"))) {
                    if (auto text = detail::read_wayland_clipboard()) {
                        return text;
                    }
                }
#endif
                auto text = platform_->clipboard_text();
                return text.empty() ? std::nullopt : std::optional<std::string>(std::move(text));
            }

            auto write_text(const std::string_view text) -> bool override {
                if (text.find('\0') != std::string_view::npos) {
                    return false;
                }
#if defined(__linux__)
                if (detail::is_wayland_session(std::getenv("WAYLAND_DISPLAY"))
                    && detail::write_wayland_clipboard(text))
                {
                    return true;
                }
#endif
                platform_->set_clipboard_text(text);
                return true;
            }

        private:
            IPlatformWindow* platform_ = nullptr;
        };

        /// 按后端创建平台实现。`automatic` 用本构建的默认后端；
        /// 本构建没有 SDL 后端而要求 sdl3 时**不静默回退**，直接抛错（配置错误要早暴露）。
        [[nodiscard]] auto make_platform(WindowBackend backend)
            -> std::unique_ptr<IPlatformWindow> {
            const auto resolved =
                backend == WindowBackend::automatic ? default_window_backend() : backend;
            switch (resolved) {
                case WindowBackend::sdl3:
#if defined(NANDINA_HAS_SDL_BACKEND)
                    return std::make_unique<detail::SdlPlatformWindow>();
#else
                    throw std::invalid_argument(
                        "NanWindow: sdl3 backend requested but this build has no SDL3 support"
                    );
#endif
                case WindowBackend::automatic:
                    return nullptr;
            }
            throw std::invalid_argument("NanWindow: unsupported window backend");
        }

        /// 若应用当前绑定的是本窗口平台对象提供的偏好来源，在平台销毁前解除绑定，
        /// 避免 NanApplication 持有悬空指针；应用显式注入的自定义来源不受影响。
        void detach_platform_preferences(NanApplication& app, IPlatformWindow* platform) noexcept {
            if (platform == nullptr) {
                return;
            }
            if (auto* source = platform->system_preferences_source();
                source != nullptr && app.system_preferences_source() == source)
            {
                app.detach_system_preferences();
            }
        }
    } // namespace

    struct NanWindow::FontRuntime {
        std::unique_ptr<text::FontPipelineCache> cache;
        std::unique_ptr<text::FontContext> context;
        std::shared_ptr<text::FontPipeline> default_pipeline;
    };

    NanWindow::NanWindow(NanApplication& app, WindowConfig config):
        app_(app),
        config_(std::move(config)),
        overlay_host_(scene::OverlayHost::create()) {
        tree_.set_theme_manager(app_.theme_manager());
        platform_ = make_platform(config_.backend);
    }

    NanWindow::~NanWindow() {
        // 若 run 未显式 close (异常路径), 兜底关闭窗口；即使平台已提前标记为非就绪，
        // 也要解除其偏好来源与跨线程唤醒回调，防止 platform_ 析构后留下悬空指针。
        if (opened_ && platform_ != nullptr && platform_->is_ready()) {
            close();
        }
        else {
            app_.dispatcher().remove_wake_callback(wake_callback_id_);
            wake_callback_id_ = 0;
            detach_platform_preferences(app_, platform_.get());
        }
    }

    void NanWindow::set_content(std::shared_ptr<scene::NanNode2D> root) {
        if (!root) {
            overlay_host_->clear_content();
            tree_.set_root(nullptr);
            return;
        }
        auto* control = root->as_control();
        if (control == nullptr) {
            throw std::invalid_argument(
                "NanWindow::set_content: root must be a NanControl so it can live in the "
                "window content layer"
            );
        }
        // The window owns one overlay portal per window. Application content sits in
        // its content layer; floating content presented through `overlay_host()` is
        // drawn above it and escapes parent clipping.
        // Avoid re-calling `tree_.set_root(overlay_host_)` when the portal is already
        // the active scene root: doing so tears down `overlay_host_` and fires
        // `on_exit_tree()` across the freshly mounted content (unbinding Label text
        // bindings and other exit-time cleanup hooks inside `set_shell()`).
        auto content = std::shared_ptr<scene::NanControl>(std::move(root), control);
        (void)overlay_host_->set_content(std::move(content));
        if (tree_.root() != overlay_host_.get()) {
            tree_.set_root(overlay_host_);
        }
    }

    auto NanWindow::overlay_host() -> scene::OverlayHost& {
        return *overlay_host_;
    }

    auto NanWindow::create_router() -> NanRouter& {
        router_ = std::make_unique<NanRouter>(
            app_.graph(),
            app_.theme_manager(),
            app_.store_base(),
            app_.store_type_key(),
            &app_.resources(),
            &app_.dispatcher(),
            &app_.background_executor(),
            overlay_host_.get()
        );
        // 直接把服务交给 Router：它内部持有指针，页面构造 BuildContext 时即可取到，
        // 不依赖"内容是否已挂载"这种时序（曾因此让 ui.drag_controller() 恒为 nullptr）。
        router_->set_drag_controller(&drag_controller_);
        // 导航在任务阶段提交，调用方（按钮回调）早已返回，失败无法靠异常回报过去。
        // 转到这里由窗口决定怎么呈现；默认实现写 error 日志，不静默。
        router_->set_page_error_handler(
            [this](std::string_view /*route_address*/, std::exception_ptr error) {
                on_error(std::move(error));
            }
        );
        set_content(router_->host());
        return *router_;
    }

    void NanWindow::on_error(std::exception_ptr error) {
        std::string message = "unknown error";
        try {
            std::rethrow_exception(error);
        }
        catch (const std::exception& caught) {
            message = caught.what();
        }
        catch (...) {
            message = "non-standard exception";
        }
        log::error("NanWindow: page error: {}", message);
    }

    auto NanWindow::use_routes(Routes routes) -> NanRouter& {
        auto& router = create_router();
        if (const auto configured = router.configure(std::move(routes)); !configured) {
            throw std::invalid_argument("NanWindow::use_routes: " + describe(configured.error()));
        }
        return router;
    }

    void NanWindow::set_shell(std::move_only_function<widget::View(ShellContext&)> factory) {
        if (!factory) {
            throw std::invalid_argument("NanWindow::set_shell: factory is empty");
        }
        if (router_ == nullptr || !router_->route_mode()) {
            throw std::logic_error("NanWindow::set_shell: configure Routes first");
        }
        if (shell_installed_) {
            throw std::logic_error("NanWindow::set_shell: shell is already installed");
        }

        // create_router() initially mounts the outlet as the window content. Detach
        // that temporary mount before the shell factory places the same stable
        // outlet inside the shell tree.
        overlay_host_->clear_content();
        shell_scope_ = std::make_unique<reactive::ReactiveScope>(app_.graph());
        ShellContext context {
            app_.graph(),
            *shell_scope_,
            app_.theme_manager(),
            &app_.resources(),
            overlay_host_.get(),
            &drag_controller_,
            router_->navigation(),
            router_->outlet(),
            router_->routes(),
            router_->current_page(),
        };
        auto root = std::invoke(factory, context);
        if (!root) {
            shell_scope_.reset();
            throw std::runtime_error("NanWindow::set_shell: factory returned null root");
        }
        if (root->as_control() == nullptr) {
            shell_scope_.reset();
            throw std::invalid_argument("NanWindow::set_shell: root must be a NanControl");
        }
        if (router_->outlet()->parent() == nullptr) {
            shell_scope_.reset();
            throw std::logic_error("NanWindow::set_shell: shell does not contain RouterOutlet");
        }
        set_content(std::move(root));
        shell_installed_ = true;
    }

    auto NanWindow::graph() -> reactive::Graph& {
        return app_.graph();
    }

    auto NanWindow::theme() const -> const theme::NanTheme& {
        return app_.theme();
    }

    auto NanWindow::default_text_pipeline() const -> const text::TextPipeline* {
        return default_text_pipeline_ ? &*default_text_pipeline_ : nullptr;
    }

    void NanWindow::open() {
        if (opened_) {
            return;
        }

        // 拖拽服务在任何内容 build 之前安装（install 只需 tree_ 与 overlay host 指针）。
        drag_controller_.install(tree_, overlay_host_.get());

        if (platform_ == nullptr) {
            platform_ = make_platform(config_.backend);
        }
        if (platform_ == nullptr) {
            throw std::runtime_error(
                "NanWindow: no window backend; enable SDL3 or inject IPlatformWindow"
            );
        }
        if (!platform_->create(config_)) {
            log::get("app.window")
                .error(
                    "NanWindow: platform \"{}\" failed to initialize native window {}x{} \"{}\"",
                    platform_->name(),
                    config_.width,
                    config_.height,
                    config_.title
                );
            // 平台没给出可用窗口时不要进入清理路径：headless 启动失败可能根本没有 GL 上下文。
            throw std::runtime_error("NanWindow: failed to initialize native window");
        }
        // From this point on the native window owns a live rendering context. Mark
        // it opened before constructing framework resources so an exception during
        // device/font setup can be recovered by the destructor's normal close path.
        opened_ = true;
        clipboard_ = std::make_unique<PlatformClipboard>(*platform_);
        tree_.set_clipboard(*clipboard_);
        // The platform owns the text input service; the scene owns session identity and
        // target routing. Backends without the protocol keep the legacy committed-text path.
        if (auto* text_service = platform_->text_input_service(); text_service != nullptr) {
            tree_.set_text_input_service(text_service);
        }

        // OS 偏好（无障碍文字缩放）：在首帧构建之前接入平台来源并应用一次，保证第一帧
        // 就已按系统设置排版。应用在窗口打开前注入的来源优先，平台来源不会覆盖它。
        app_.attach_system_preferences(platform_->system_preferences_source());
        (void)app_.sync_system_preferences();
        wake_callback_id_ = app_.dispatcher().add_wake_callback([platform = platform_.get()] {
            platform->wake_event_loop();
        });
        force_next_render_ = true;
        woke_from_idle_ = false;
        woke_had_timers_ = false;
        last_rendered_drawable_size_ = foundation::NanSize::zero();
        last_rendered_clear_color_.reset();

        device_ = platform_->make_render_device();
        if (device_ != nullptr && device_wrapper_) {
            // trace / 其它观察者：包装后窗口用返回的设备，内层仍是平台设备。
            device_ = device_wrapper_(std::move(device_));
        }
        if (device_ == nullptr) {
            app_.dispatcher().remove_wake_callback(wake_callback_id_);
            wake_callback_id_ = 0;
            tree_.clear_clipboard();
            clipboard_.reset();
            tree_.set_text_input_service(nullptr);
            detach_platform_preferences(app_, platform_.get());
            platform_->destroy();
            opened_ = false;
            throw std::runtime_error("NanWindow: platform failed to create a render device");
        }
        texture_cache_ = std::make_unique<render::TextureCache>(
            *device_,
            render::TextureCacheLimits {},
            render::TextureCacheAsyncServices {
                .decoder = app_.image_decoder(),
                .submit_background =
                    [this](std::move_only_function<void()> task) {
                        return app_.background_executor().submit(std::move(task));
                    },
                .post_ui = [this](
                               std::move_only_function<void()> task
                           ) { return app_.dispatcher().post(std::move(task)); },
                .max_uploads_per_frame = 4,
            }
        );
        tree_.set_texture_cache(*texture_cache_);
        font_runtime_ = std::make_unique<FontRuntime>();
        font_runtime_->cache = std::make_unique<text::FontPipelineCache>(
            *device_,
            detail::ApplicationFontAccess::font_loader(app_),
            detail::ApplicationFontAccess::font_families(app_)
        );
        font_runtime_->context = text::detail::FontContextAccess::create(*font_runtime_->cache);
        tree_.set_font_context(*font_runtime_->context);
        const auto pipeline = font_runtime_->cache->get({});
        if (!pipeline) {
            const auto reason = pipeline.error().message;
            tree_.set_root(nullptr);
            tree_.clear_default_text_pipeline();
            tree_.clear_font_context();
            font_runtime_.reset();
            tree_.clear_texture_cache();
            texture_cache_.reset();
            if (device_) {
                device_->invalidate_resources();
            }
            device_.reset();
            app_.dispatcher().remove_wake_callback(wake_callback_id_);
            wake_callback_id_ = 0;
            tree_.clear_clipboard();
            clipboard_.reset();
            tree_.set_text_input_service(nullptr);
            detach_platform_preferences(app_, platform_.get());
            platform_->destroy();
            opened_ = false;
            close_pending_ = false;
            log::get("app.window")
                .error("NanWindow: cannot create default text pipeline: {}", reason);
            throw std::runtime_error("NanWindow: cannot create default text pipeline: " + reason);
        }
        font_runtime_->default_pipeline = *pipeline;
        default_text_pipeline_ = font_runtime_->default_pipeline->pipeline();

        log::get("app.window")
            .info("NanWindow: opened {}x{} \"{}\"", config_.width, config_.height, config_.title);
        on_setup();
    }

    void NanWindow::set_render_device_wrapper(
        std::move_only_function<
            std::unique_ptr<render::IRenderDevice>(std::unique_ptr<render::IRenderDevice>)> wrapper
    ) {
        if (opened_) {
            throw std::logic_error("NanWindow::set_render_device_wrapper: window already opened");
        }
        device_wrapper_ = std::move(wrapper);
    }

    void NanWindow::set_platform_window(std::unique_ptr<IPlatformWindow> platform) {
        if (opened_) {
            throw std::logic_error("NanWindow::set_platform_window: window already opened");
        }
        platform_ = platform != nullptr ? std::move(platform) : make_platform(config_.backend);
    }

    auto NanWindow::platform_name() const -> std::string_view {
        return platform_ != nullptr ? platform_->name() : std::string_view {"none"};
    }

    auto NanWindow::platform_backend() const -> WindowBackend {
        const auto resolved = config_.backend == WindowBackend::automatic ? default_window_backend()
                                                                          : config_.backend;
        return resolved;
    }

    auto NanWindow::should_close() const -> bool {
        return close_pending_ || (platform_ != nullptr && platform_->should_close());
    }

    auto NanWindow::close_requested() const noexcept -> bool {
        return close_pending_;
    }

    void NanWindow::request_close() {
        close_pending_ = true;
    }

    void NanWindow::poll_and_dispatch_input() {
        // 宿主只负责「派发」：平台把这一帧的输入翻译成 scene 事件（见 platform_window.hpp）。
        // 事件保留平台捕获顺序，不按类型重新分组 —— 同帧“点击 A → 文本 → 点击 B”中，
        // 文本必须到达点击 A 时的焦点，而不是被排到点击 B 之后。
        frame_input_.events.clear();
        frame_input_.has_pointer = false;
        platform_->poll_input(frame_input_);
        // 平台轮询可能刚刚处理了窗口缩放或 DPI 变化事件：立刻同步视口映射，
        // 保证本帧输入坐标换算与随后的布局/绘制使用同一份最新窗口尺寸。
        update_viewport_mapping(platform_->screen_size());

        if (frame_input_.window_active.has_value()) {
            tree_.set_window_active(*frame_input_.window_active);
        }

        const auto to_logical = [this](const foundation::NanPoint screen_pos) {
            return viewport_mapping_ ? viewport_mapping_->screen_to_logical(screen_pos)
                                     : screen_pos;
        };

        // 合并同帧内相邻的 MouseMoveEvent（保留与其他事件类型的严格相对顺序）：
        // 高回报率鼠标在一帧内可能产生 10+ 条连续移动，合批后只派发最终坐标与累计位移。
        std::size_t coalesced_count = 0;
        for (std::size_t read = 0; read < frame_input_.events.size(); ++read) {
            if (coalesced_count > 0
                && std::holds_alternative<scene::MouseMoveEvent>(
                    frame_input_.events[coalesced_count - 1]
                )
                && std::holds_alternative<scene::MouseMoveEvent>(frame_input_.events[read]))
            {
                const auto& prev =
                    std::get<scene::MouseMoveEvent>(frame_input_.events[coalesced_count - 1]);
                const auto& next = std::get<scene::MouseMoveEvent>(frame_input_.events[read]);
                frame_input_.events[coalesced_count - 1] = scene::MouseMoveEvent {
                    next.screen_pos(),
                    foundation::NanPoint {
                        prev.delta().get_x() + next.delta().get_x(),
                        prev.delta().get_y() + next.delta().get_y(),
                    },
                };
                continue;
            }
            if (coalesced_count != read) {
                frame_input_.events[coalesced_count] = std::move(frame_input_.events[read]);
            }
            ++coalesced_count;
        }
        frame_input_.events.erase(
            frame_input_.events.begin() + static_cast<std::ptrdiff_t>(coalesced_count),
            frame_input_.events.end()
        );

        for (const auto& frame_event: frame_input_.events) {
            std::visit(
                [this, &to_logical](const auto& screen_ev) {
                    using Event = std::decay_t<decltype(screen_ev)>;
                    if constexpr (std::is_same_v<Event, scene::MouseMoveEvent>) {
                        const auto logical = to_logical(screen_ev.screen_pos());
                        const auto previous_screen = foundation::NanPoint {
                            screen_ev.screen_pos().get_x() - screen_ev.delta().get_x(),
                            screen_ev.screen_pos().get_y() - screen_ev.delta().get_y(),
                        };
                        const auto previous = to_logical(previous_screen);
                        tree_.dispatch_mouse_move(
                            scene::MouseMoveEvent {
                                logical,
                                foundation::NanPoint {
                                    logical.get_x() - previous.get_x(),
                                    logical.get_y() - previous.get_y(),
                                },
                            }
                        );
                    }
                    else if constexpr (std::is_same_v<Event, scene::MouseButtonEvent>) {
                        tree_.dispatch_mouse_button(
                            scene::MouseButtonEvent {
                                screen_ev.button(),
                                screen_ev.action(),
                                to_logical(screen_ev.screen_pos()),
                                screen_ev.modifiers(),
                            }
                        );
                    }
                    else if constexpr (std::is_same_v<Event, scene::MouseWheelEvent>) {
                        tree_.dispatch_mouse_wheel(
                            scene::MouseWheelEvent {
                                to_logical(screen_ev.screen_pos()),
                                screen_ev.delta(),
                                screen_ev.modifiers(),
                            }
                        );
                    }
                    else if constexpr (std::is_same_v<Event, scene::KeyEvent>) {
                        tree_.dispatch_key(screen_ev);
                    }
                    else if constexpr (std::is_same_v<Event, scene::TextEditingEvent>) {
                        tree_.apply_text_input_event(
                            scene::TextInputPlatformEvent {
                                .type = screen_ev.text.empty()
                                    ? scene::TextInputEventType::composition_cancelled
                                    : scene::TextInputEventType::composition_updated,
                                .text = screen_ev.text,
                                .selection_start = screen_ev.selection_start,
                                .selection_end = screen_ev.selection_end,
                            }
                        );
                    }
                    else if constexpr (std::is_same_v<Event, scene::TextInputEvent>) {
                        tree_.apply_text_input_event(
                            scene::TextInputPlatformEvent {
                                .type = scene::TextInputEventType::composition_committed,
                                .text = std::string(screen_ev.text()),
                            }
                        );
                    }
                },
                frame_event
            );
        }
    }

    void NanWindow::update_viewport_mapping(const foundation::NanSize screen_size) {
        if (!config_.viewport) {
            viewport_mapping_.reset();
            return;
        }
        // 尺寸无效（最小化 / 零高窗口）时没有可计算的映射：保留上一份，恢复尺寸后
        // 由下一次采样覆盖；不能把非法尺寸交给 make_viewport_mapping()（它会抛错）。
        if (!is_drawable_window_size(screen_size)) {
            return;
        }
        viewport_mapping_ = make_viewport_mapping(screen_size, *config_.viewport);
    }

    auto NanWindow::is_idle() const noexcept -> bool {
        if (!opened_ || close_pending_ || config_.frame_mode == FrameMode::continuous) {
            return false;
        }
        if (force_next_render_ || tree_.needs_paint() || tree_.needs_continuous_frame()) {
            return false;
        }
        if (app_.dispatcher().pending_count() > 0) {
            return false;
        }
        if (texture_cache_ && texture_cache_->has_pending_uploads()) {
            return false;
        }
        return true;
    }

    void NanWindow::wait_if_idle() {
        if (!is_idle()) {
            return;
        }
        std::optional<int> timeout_ms = tree_.next_wakeup_ms();
        const bool has_timers = timeout_ms.has_value();
        if (app_.system_preferences_source() != nullptr) {
            constexpr int kSystemPrefsPollMs = 500;
            timeout_ms =
                timeout_ms ? std::min(*timeout_ms, kSystemPrefsPollMs) : kSystemPrefsPollMs;
        }
        platform_->wait_events(timeout_ms.value_or(-1));
        woke_from_idle_ = true;
        woke_had_timers_ = has_timers;
    }

    void NanWindow::tick() {
        // 关窗之后不再推进任何阶段：close() 会销毁设备与平台窗口，继续 tick 会读到 0×0
        // 尺寸并访问已释放的资源。宿主的主循环通常靠 should_close() 停下，但这一层也要
        // 自己守住（SDL 平台的 should_close() 已按同一语义返回 true，见其实现）。
        if (!opened_) {
            return;
        }
        const float raw_dt = platform_->frame_time();
        const bool woke_from_idle = std::exchange(woke_from_idle_, false);
        const bool woke_had_timers = std::exchange(woke_had_timers_, false);
        tree_.begin_frame_schedule();

        auto deferred_effects = app_.graph().defer_effects();
        if (texture_cache_) {
            texture_cache_->begin_frame();
        }

        // OS 偏好变化在输入/布局之前落地：来源自己节流，未变化时不会产生 theme revision。
        (void)app_.poll_system_preferences();

        {
            auto phase = tree_.enter_phase(scene::FramePhase::input);
            poll_and_dispatch_input();
        }

        // 从按需休眠醒来时：
        //   - 若是纯定时器到期唤醒（无本帧输入事件），让 `process` 拿到完整休眠时长 `raw_dt`，
        //     保证光标闪烁 / Tooltip 延迟 / HoverCard / typeahead 准点触发；
        //   - 否则（用户点击/键入或异步任务唤醒），把时间步钳在单帧 1/60s 内，防止刚启动的
        //     涟漪/过渡动画吞掉数秒休眠时间，同时保持单次 `process` 调用且不传 0.0F。
        const bool pure_timer_wake =
            woke_from_idle && woke_had_timers && frame_input_.events.empty();
        const float frame_dt = woke_from_idle ? std::min(raw_dt, 1.0F / 60.0F) : raw_dt;
        const float process_dt = pure_timer_wake ? raw_dt : frame_dt;

        {
            auto phase = tree_.enter_phase(scene::FramePhase::tasks);
            (void)app_.dispatcher().drain();
        }

        {
            auto phase = tree_.enter_phase(scene::FramePhase::process);
            tree_.process(process_dt);
            on_frame(frame_dt);
        }

        {
            auto phase = tree_.enter_phase(scene::FramePhase::tree_commit);
            tree_.flush_tree_mutations();
            tree_.flush_deferred_deletes();
        }

        {
            auto phase = tree_.enter_phase(scene::FramePhase::physics);
            tree_.physics_step(frame_dt);
        }

        {
            auto phase = tree_.enter_phase(scene::FramePhase::reactive);
            deferred_effects.commit();
        }

        {
            auto phase = tree_.enter_phase(scene::FramePhase::animation);
            tree_.advance_animations(frame_dt);
        }

        // 在输入轮询（SDL_PollEvent）与本帧逻辑之后重新采样窗口/帧缓冲尺寸：
        // 避免缩放帧里用事件前的旧尺寸排版却提交到新尺寸表面，消除 1 帧尺寸错拍。
        const auto screen_size = platform_->screen_size();
        const auto drawable_size = platform_->drawable_size();
        if (!is_drawable_window_size(screen_size) || !is_drawable_window_size(drawable_size)) {
            // 最小化或拖到零尺寸：本帧没有可布局/可绘制的目标。保留上一帧画面，
            // 但仍执行帧末关窗，避免尺寸校验异常终止宿主主循环。
            if (close_pending_) {
                close();
            }
            return;
        }
        const auto metrics = make_window_metrics(screen_size, drawable_size);
        update_viewport_mapping(metrics.screen_size);
        const auto logical_size =
            viewport_mapping_ ? viewport_mapping_->logical_size : metrics.screen_size;
        (void)tree_.layout_root(logical_size);
        (void)tree_.update_text_input_area(
            viewport_mapping_ ? viewport_mapping_->transform() : foundation::NanTransform2D {},
            foundation::NanRect::from_origin_size(foundation::NanPoint::zero(), metrics.screen_size)
        );

        {
            auto phase = tree_.enter_phase(scene::FramePhase::semantics);
            tree_.set_semantics_transform(
                viewport_mapping_ ? viewport_mapping_->transform()
                                  : foundation::NanTransform2D::identity()
            );
            (void)tree_.update_semantics();
        }

        // 清屏背景：显式配置优先，否则跟随当前外观的调色板背景（light/dark 实时切换）。
        const auto clear_color = config_.background.value_or(theme().palette.background);
        const bool platform_redraw = platform_->consume_redraw_request();
        const bool geometry_changed = !(drawable_size == last_rendered_drawable_size_);
        const bool background_changed = !last_rendered_clear_color_.has_value()
            || !(*last_rendered_clear_color_ == clear_color);
        const bool should_render = config_.frame_mode == FrameMode::continuous || force_next_render_
            || platform_redraw || geometry_changed || background_changed || tree_.needs_paint();
        if (should_render) {
            platform_->prepare_frame(clear_color);
            device_->begin_frame();
            device_->clear(clear_color);
            {
                render::DrawContext ctx {
                    *device_,
                    viewport_mapping_ ? viewport_mapping_->transform()
                                      : foundation::NanTransform2D {},
                    {
                        .logical_to_screen = viewport_mapping_ ? viewport_mapping_->scale : 1.0F,
                        .screen_to_physical = metrics.screen_to_physical,
                    }
                };
                tree_.render(ctx);
            }
            device_->end_frame();
            platform_->present();
            force_next_render_ = false;
            last_rendered_drawable_size_ = drawable_size;
            last_rendered_clear_color_ = clear_color;
        }

        {
            auto phase = tree_.enter_phase(scene::FramePhase::dispose);
            tree_.flush_tree_mutations();
            tree_.flush_deferred_deletes();
        }

        // 只有整帧（含绘制与帧末提交）结束后才真正关窗。close() 会立即销毁
        // render device，放在 on_frame() 里调用会让本帧后续的 device_ 使用变成
        // 空指针解引用。
        if (close_pending_) {
            close();
        }
    }

    void NanWindow::close() {
        if (!opened_) {
            return;
        }
        // 释放场景树 (触发 widget 卸载, 回访 graph) 后再释放设备、关窗口。
        // 即使外部仍持有控件或纹理句柄，device_->invalidate_resources() 也会在销毁设备前
        // 令所有 GPU 句柄失效，防止晚析构时解引用已销毁的 device。
        on_teardown();
        drag_controller_.cancel();
        if (router_) {
            router_->clear();
        }
        overlay_host_->clear_content();
        overlay_host_->clear_overlays();
        tree_.set_root(nullptr);
        shell_scope_.reset();
        shell_installed_ = false;
        tree_.clear_default_text_pipeline();
        tree_.clear_font_context();
        tree_.clear_texture_cache();
        default_text_pipeline_.reset();
        font_runtime_.reset();
        texture_cache_.reset();
        router_.reset();
        if (device_) {
            device_->invalidate_resources();
        }
        device_.reset();
        tree_.clear_clipboard();
        clipboard_.reset();
        tree_.set_text_input_service(nullptr);
        app_.dispatcher().remove_wake_callback(wake_callback_id_);
        wake_callback_id_ = 0;
        detach_platform_preferences(app_, platform_.get());
        platform_->destroy();
        opened_ = false;
        close_pending_ = false;
        force_next_render_ = true;
        woke_from_idle_ = false;
        woke_had_timers_ = false;
        last_rendered_drawable_size_ = foundation::NanSize::zero();
        last_rendered_clear_color_.reset();
        log::get("app.window").info("NanWindow: closed");
    }

} // namespace nandina::app
