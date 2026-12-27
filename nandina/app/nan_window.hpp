//
// Created by cvrain on 2026/7/4.
//
// app/nan_window — 窗口与主循环封装。
//
// NanWindow 吸收掉此前 example 里手写的全部底层样板:
//   - 原生窗口生命周期；
//   - 渲染设备构造 + 每帧 begin/clear/draw/end;
//   - 输入轮询 → 翻译成 scene::InputEvent → 派发给 SceneTree;
//   - per-frame process(dt)。
//
// 开发者只需:
//   1. 构造 NanWindow (或继承它);
//   2. set_content(root_control) 挂载页面根组件;
//   3. app.run(window)。
//
// 可继承覆写:
//   - on_setup():  窗口就绪后调用一次, 用于注册页面 / 搭建全局框架 (未来接 Router)。
//   - on_frame(dt): 每帧 process 之后、绘制之前调用, 用于动画驱动等。
//

#ifndef NANDINA_EXPERIMENT_APP_NAN_WINDOW_HPP
#define NANDINA_EXPERIMENT_APP_NAN_WINDOW_HPP

#include "../render/render_device.hpp"
#include "../render/texture_cache.hpp"
#include "../scene/clipboard.hpp"
#include "../scene/scene_tree.hpp"
#include "../text/text_layout_backend.hpp"
#include "../widget/drag_controller.hpp"
#include "nan_router.hpp"
#include "platform_window.hpp"
#include "shell_context.hpp"
#include "ui_dispatcher.hpp"
#include "viewport_scaling.hpp"
#include "window_config.hpp"
#include "window_metrics.hpp"

#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>

namespace nandina::reactive
{
    class Graph;
}

namespace nandina::scene
{
    class OverlayHost;
} // namespace nandina::scene

namespace nandina::app
{

    class NanApplication;

    class NanWindow {
    public:
        NanWindow(NanApplication& app, WindowConfig config);

        /// 平台后端注入点（P4）：默认是 SDL3 实现，可以在 open() 之前替换成
        /// 别的平台（例如 SDL3）。传 nullptr 会退回默认实现。
        void set_platform_window(std::unique_ptr<IPlatformWindow> platform);

        /// 当前平台名（诊断/能力报告用），未创建时返回 "none"。
        [[nodiscard]] auto platform_name() const -> std::string_view;

        /// 解析后的平台后端（`automatic` 已按本构建展开）。
        [[nodiscard]] auto platform_backend() const -> WindowBackend;

        /// 设备包装钩子（P4 的「设备可注入」）：平台创建出设备后交给它，返回的设备
        /// 成为窗口实际使用的设备。用于逐图元 trace（`render/recording_device.hpp`）
        /// 或任何需要观察绘制调用的场景。必须在 open() 之前设置。
        void set_render_device_wrapper(
            std::move_only_function<
                std::unique_ptr<render::IRenderDevice>(std::unique_ptr<render::IRenderDevice>)>
                wrapper
        );
        virtual ~NanWindow();

        NanWindow(const NanWindow&) = delete;
        auto operator=(const NanWindow&) -> NanWindow& = delete;
        NanWindow(NanWindow&&) = delete;
        auto operator=(NanWindow&&) -> NanWindow& = delete;

        /// 挂载页面根组件 (成为 SceneTree 的 root)。
        void set_content(std::shared_ptr<scene::NanNode2D> root);

        /// 安装并校验窗口路由表，返回对应 `NanRouter` 引用。
        [[nodiscard]] auto use_routes(Routes routes) -> NanRouter&;

        /// Mount a persistent shell around the configured router outlet.
        /// The shell is built once and remains mounted while pages navigate.
        void set_shell(std::move_only_function<widget::View(ShellContext&)> factory);

        [[nodiscard]] auto router() -> NanRouter* {
            return router_.get();
        }

        /// 访问响应式图 (来自 App)。
        [[nodiscard]] auto graph() -> reactive::Graph&;

        [[nodiscard]] auto theme() const -> const theme::NanTheme&;

        /// 访问场景树 (高级用途; 一般通过 set_content 即可)。
        [[nodiscard]] auto scene_tree() -> scene::NanSceneTree& {
            return tree_;
        }

        /// 本窗口默认安装的浮层托管。应用内容位于其 content layer，页面/组件通过
        /// `BuildContext::overlay_host()` 取得同一实例来呈现浮层。
        [[nodiscard]] auto overlay_host() -> scene::OverlayHost&;

        /// 窗口级拖拽服务：拖动一个已挂载节点到另一个容器（见 widget/drag_controller.hpp）。
        [[nodiscard]] auto drag_controller() -> widget::DragController& {
            return drag_controller_;
        }

        [[nodiscard]] auto config() const -> const WindowConfig& {
            return config_;
        }

        /// Access the active render device for advanced window-owned resources.
        /// Returns null before open() and after close().
        [[nodiscard]] auto render_device() -> render::IRenderDevice* {
            return device_.get();
        }
        [[nodiscard]] auto default_text_pipeline() const -> const text::TextPipeline*;

        // ── 由 NanApplication::run 驱动 ─────────────────────────────────────────────

        /// 打开原生窗口 + 创建渲染设备。run 开始时调用一次。
        void open();

        /// 是否收到关闭请求 (点 X / Alt-F4 / request_close)。
        [[nodiscard]] auto should_close() const -> bool;

        /// `FrameMode::on_demand` 下，若本窗口当前处于静止状态（无脏绘制、无活跃动画/物理、
        /// 无待处理 UI 任务/纹理上传），阻塞等待系统事件、最近稀疏定时器到期或跨线程唤醒。
        /// `FrameMode::continuous` 下直接返回。由 `NanApplication::run()` 在每次 `tick()` 前调用。
        void wait_if_idle();

        /// 当前窗口在 `FrameMode::on_demand` 下是否可进入事件休眠（供主循环与测试观测）。
        [[nodiscard]] auto is_idle() const noexcept -> bool;

        /// 执行一帧: 轮询输入 → 派发 → process(dt) → on_frame → 按需或持续绘制。
        void tick();

        /// 关闭原生窗口。run 结束时调用。
        void close();

        /**
         * 请求在本帧的安全点关闭窗口 —— 在 on_frame() 里应当用这个而不是 close()。
         *
         * 直接调用 close() 会立刻销毁 render device 与原生窗口，但 tick() 在
         * on_frame() 返回之后仍要执行 device_->begin_frame() / clear() / 绘制，
         * 于是必然解引用空指针。request_close() 只置标志，tick() 在**绘制与帧末
         * 提交全部完成之后**才真正 close()。
         *
         * 调用后 should_close() 立即为 true，主循环在本帧结束后退出。幂等。
         */
        void request_close();

        /// True when a close has been requested (directly or via request_close).
        [[nodiscard]] auto close_requested() const noexcept -> bool;

    protected:
        /// 窗口就绪 (open 之后) 调用一次。子类覆写以注册页面 / 搭建全局框架。
        virtual void on_setup() {}

        /// 每帧 process(dt) 之后、绘制之前调用。子类覆写以驱动动画等。
        virtual void on_frame(float /*dt*/) {}

        /// Called during close() before the render device and native window are released.
        virtual void on_teardown() {}

        /**
         * 页面构建 / 切换失败等无法就地返回给调用者的错误。
         *
         * 导航在 UI 任务阶段提交，调用方（按钮回调）早就返回了，所以失败不能靠
         * 异常传播出去——那会穿出 `tick()` 并终止进程。Router 会把错误转到这里。
         * 默认实现记录一条 error 日志，保证不静默；覆写它可以接入自己的错误界面
         * 或上报。当前页面与当前路由在失败后保持不变。
         */
        virtual void on_error(std::exception_ptr error);

    private:
        struct FontRuntime;

        [[nodiscard]] auto create_router() -> NanRouter&;
        void poll_and_dispatch_input();
        void update_viewport_mapping(foundation::NanSize screen_size);

        NanApplication& app_;
        WindowConfig config_;
        scene::NanSceneTree tree_;
        /// Window-level overlay portal; always the scene tree root. Owns the content
        /// layer (application/router content) and the overlay layer (presented 浮层).
        std::shared_ptr<scene::OverlayHost> overlay_host_;
        widget::DragController drag_controller_;
        std::unique_ptr<NanRouter> router_;
        std::unique_ptr<reactive::ReactiveScope> shell_scope_;
        bool shell_installed_ = false;
        /// 平台后端：窗口 + 输入 + 呈现 + 设备工厂。无内置后端时等待应用注入。
        std::unique_ptr<IPlatformWindow> platform_;
        /// 平台设备到手后的包装钩子（见 set_render_device_wrapper）。
        std::move_only_function<
            std::unique_ptr<render::IRenderDevice>(std::unique_ptr<render::IRenderDevice>)>
            device_wrapper_;
        /// 剪贴板适配器：把平台实现接成 `scene::IClipboard`（open() 里创建）。
        std::unique_ptr<scene::IClipboard> clipboard_;
        std::unique_ptr<render::IRenderDevice> device_;
        std::unique_ptr<render::TextureCache> texture_cache_;
        std::unique_ptr<FontRuntime> font_runtime_;
        std::optional<text::TextPipeline> default_text_pipeline_;
        bool opened_ = false;
        /// Set by request_close(); consumed by tick() after drawing completes.
        bool close_pending_ = false;
        /// Forces the next tick to render at least once (initial frame after open()).
        bool force_next_render_ = true;
        bool woke_from_idle_ = false;
        bool woke_had_timers_ = false;
        UiDispatcher::WakeCallbackId wake_callback_id_ = 0;
        foundation::NanSize last_rendered_drawable_size_ {};
        std::optional<foundation::NanColor> last_rendered_clear_color_;
        std::optional<ViewportMapping> viewport_mapping_;
        /// 平台层翻译好的一帧输入（复用缓冲，避免每帧分配）。
        FrameInput frame_input_ {};
    };

} // namespace nandina::app

#endif // NANDINA_EXPERIMENT_APP_NAN_WINDOW_HPP
