//
// app/platform_window — 窗口 / 输入 / 帧驱动的平台抽象（P4 的核心 seam）。
//
// 为什么需要它：`NanWindow` 原先同时持有窗口 API、输入轮询、帧驱动与设备创建
// （raylib + GLFW 写死在 .cpp 里）。这带来两个后果，都在探测里撞到过：
//
//   1. **设备不可注入** —— raylib 设备的调用序列无法被包装或插桩，所以跨后端对照只能
//      做像素级，做不了逐图元 trace（探测记录 §2.3.2 的 P4 限制）。
//   2. **平台行为与框架行为混在一起** —— 哪些是「宿主必须做的事」（每帧 drain
//      UiDispatcher、每帧 process(dt) 推进动画、谁画应用背景）只能靠读 575 行实现才知道。
//      探测记录 §2.3.4 就是这么挖出两条必备契约的。
//
// 拆分边界：平台层只负责「窗口 + 输入翻译 + 呈现 + 剪贴板 + 用本窗口上下文创建设备」，
// 框架层（场景树、布局、渲染遍历、主题、路由、浮层）完全不感知平台。输入用 `scene::`
// 的事件类型承载，所以平台层不需要认识场景树，宿主也不需要认识平台的事件模型。

#ifndef NANDINA_EXPERIMENT_APP_PLATFORM_WINDOW_HPP
#define NANDINA_EXPERIMENT_APP_PLATFORM_WINDOW_HPP

#include "../foundation/geometry.hpp"
#include "../render/render_device.hpp"
#include "../scene/input_event.hpp"
#include "../scene/text_input_service.hpp"
#include "system_preferences.hpp"
#include "window_config.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace nandina::app
{

    /// 平台在 SDL/PumpEvents 顺序中捕获的一个输入事件。顺序是契约的一部分：
    /// 宿主按这个顺序派发，不按类型重新分组。
    using FrameEvent = std::variant<
        scene::MouseMoveEvent,
        scene::MouseButtonEvent,
        scene::MouseWheelEvent,
        scene::KeyEvent,
        scene::TextEditingEvent,
        scene::TextInputEvent>;

    /// 平台层翻译好的一帧输入。
    ///
    /// 容器语义：**追加**而不是替换 —— 宿主每帧先清空自己的缓冲，平台实现只负责把这一帧
    /// 发生的事件翻译进去。指针位置与修饰键单独给出，因为它们每帧都要读（而不只是变化时）。
    /// 每事件坐标与修饰键是捕获时快照；独立的帧级状态不得覆盖历史事件字段。
    struct FrameInput {
        /// 跨类型事件按平台队列顺序排列；宿主必须按同一顺序派发。
        std::vector<FrameEvent> events;

        /// 指针是否有效（无指针设备时 false）。
        bool has_pointer = false;
        /// 帧末屏幕坐标（物理像素，未做 viewport 映射；不替代事件坐标）。
        foundation::NanPoint pointer {};
        /// 当前修饰键状态（每帧读，不只在变化时）。
        scene::KeyModifiers modifiers {};
        /// 平台窗口当前的键盘活动状态；宿主据此暂停/恢复焦点提示。
        /// nullopt 表示该平台未提供状态，宿主保持现有值。
        std::optional<bool> window_active {};
    };

    /// 一个平台实现 = 窗口 + 输入 + 呈现 + 剪贴板 + 匹配的绘制设备。
    ///
    /// 内置实现见 `detail/sdl_platform_window.*`。
    class IPlatformWindow {
    public:
        virtual ~IPlatformWindow() = default;

        // ---- 生命周期 ----
        /// 创建窗口。返回 false 表示平台拒绝（例如没有可用显示设备），调用方负责清理。
        [[nodiscard]] virtual auto create(const WindowConfig& config) -> bool = 0;
        virtual void destroy() = 0;
        [[nodiscard]] virtual auto is_ready() const -> bool = 0;
        /// 平台侧的关闭请求（点标题栏关闭、Alt+F4 等）。宿主的 `request_close()` 不经过这里。
        [[nodiscard]] virtual auto should_close() const -> bool = 0;

        // ---- 指标 ----
        /// 逻辑窗口尺寸（作者/布局单位；Windows 175% 下的 1200 不会变成 2100）。
        [[nodiscard]] virtual auto screen_size() const -> foundation::NanSize = 0;
        /// framebuffer / 可绘制尺寸（物理像素；高 DPI 下与 screen_size 不同）。
        [[nodiscard]] virtual auto drawable_size() const -> foundation::NanSize = 0;
        [[nodiscard]] virtual auto frame_time() const -> float = 0;
        /// 物理像素 / 逻辑单位（Windows 175% = 1.75；Retina = 2；1× 模式 = 1）。
        /// 无法查询时返回 1.0。渲染后端用它把逻辑绘制放大到 framebuffer，文本管线用它栅格化。
        [[nodiscard]] virtual auto display_scale() const -> float = 0;

        // ---- 输入 ----
        /// 把这一帧的平台输入翻译进 `out`（追加语义，见 FrameInput）。
        /// 坐标统一为逻辑窗口坐标（与 `screen_size` 同一空间），物理/原生坐标由平台层折算。
        virtual void poll_input(FrameInput& out) = 0;

        /// 阻塞等待平台事件或跨线程唤醒（`timeout_ms < 0` 无限等待，`0` 立即返回）。
        /// 不消费事件队列，后续 `poll_input()` 仍按原序读取全部事件。默认空操作。
        virtual void wait_events(int /*timeout_ms*/) {}

        /// 从任意线程唤醒阻塞在 `wait_events()` 的主循环（线程安全）。默认空操作。
        virtual void wake_event_loop() {}

        /// 消费平台侧显式重绘请求（如窗口 Expose / 恢复 / 尺寸或缩放变化）。默认 false。
        [[nodiscard]] virtual auto consume_redraw_request() -> bool {
            return false;
        }

        // ---- 呈现 ----
        /// 在设备 `begin_frame()` 之前准备本帧目标表面（例如将离屏目标纹理对齐到最新
        /// `drawable_size` 并记录清屏色），避免缩放帧把新布局画进旧尺寸缓冲。
        virtual void prepare_frame(const foundation::NanColor& /*clear_color*/) {}
        /// 呈现这一帧；设备不持有 swap。
        virtual void present() = 0;

        // ---- 文本输入 ----

        /// 本平台提供的文本输入会话服务；空表示该后端未接入会话协议（提交文本仍走
        /// FrameInput::events 的 TextInputEvent 兼容路径）。
        [[nodiscard]] virtual auto text_input_service() -> scene::ITextInputService* {
            return nullptr;
        }

        // ---- 系统偏好 ----

        /// 本平台的 OS 偏好来源（无障碍文字缩放等）；空表示该后端没有来源。
        /// 只读、UI 线程使用；生命周期由平台窗口持有并覆盖应用运行期。
        [[nodiscard]] virtual auto system_preferences_source() -> ISystemPreferencesSource* {
            return nullptr;
        }

        // ---- 剪贴板 ----
        virtual void set_clipboard_text(std::string_view text) = 0;
        [[nodiscard]] virtual auto clipboard_text() const -> std::string = 0;

        // ---- 设备与服务 ----
        /// 用本平台的窗口上下文创建绘制设备。
        [[nodiscard]] virtual auto make_render_device()
            -> std::unique_ptr<render::IRenderDevice> = 0;
        /// 平台名（诊断与能力报告用），例如 "sdl3"。
        [[nodiscard]] virtual auto name() const -> std::string_view = 0;
    };

} // namespace nandina::app

#endif // NANDINA_EXPERIMENT_APP_PLATFORM_WINDOW_HPP
