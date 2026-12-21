//
// Created by cvrain on 2026/7/4.
//
// app/window_config — NanWindow 的创建配置。
//
// 标准窗口零配置即可; 需要自定义标题栏 / 无边框 / 可调整大小时通过字段声明,
// 具体的自定义标题栏 chrome 由 NanWindow 子类覆写 build_chrome() 提供。
//

#ifndef NANDINA_EXPERIMENT_APP_WINDOW_CONFIG_HPP
#define NANDINA_EXPERIMENT_APP_WINDOW_CONFIG_HPP

#include "../foundation/nandina_color.hpp"
#include "viewport_scaling.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace nandina::app
{

    /// 窗口与输入的平台后端。
    ///
    /// `sdl3` 提供窗口、输入、帧驱动与渲染设备。
    enum class WindowBackend {
        /// 使用本构建的默认后端；无内置后端时需注入 IPlatformWindow。
        automatic,
        sdl3 = 2,
    };

    /// 本构建有 SDL3 时返回 `sdl3`，否则返回 `automatic`（无内置后端）。
    /// 环境变量 NANDINA_WINDOW_BACKEND 可指定 sdl3/auto；无效名称抛出异常。
    [[nodiscard]] auto default_window_backend() -> WindowBackend;
    /// 按名字解析后端（不区分大小写）；无法识别时返回 nullopt。
    [[nodiscard]] auto parse_window_backend(std::string_view name) -> std::optional<WindowBackend>;

    /// 窗口帧驱动模式。
    ///
    /// - `on_demand`（默认）：桌面应用事件驱动模式。场景静止（无脏绘制、无活跃动画/物理、
    ///   无待处理异步任务）时跳过重绘并阻塞等待系统事件；一旦出现输入、动效或物理活动自动
    ///   恢复连续帧驱动。
    /// - `continuous`：游戏/实时可视化模式，按 VSync / target_fps 持续每帧渲染。
    enum class FrameMode {
        on_demand,
        continuous,
    };

    /// GPU 适配器功耗偏好。
    enum class GpuPowerPreference {
        /// 优先低功耗核显（桌面 UI 默认，避免唤醒独显或拉满笔记本风扇曲线）。
        low_power,
        /// 优先高性能独立显卡（适合 2D 游戏、重物理或密集着色场景）。
        high_performance,
    };

    /// 窗口创建参数。所有字段有合理默认值, 标准桌面窗口可直接 `WindowConfig{}`。
    using WindowConfig = struct WindowConfig {
        std::string title = "Nandina";
        int width = 1100;
        int height = 700;
        int target_fps = 60;

        /// 是否显示系统标题栏 / 边框。false = 无边框 (用于自定义标题栏)。
        bool decorated = true;
        /// 是否允许用户拖拽调整窗口大小。
        bool resizable = true;
        /// 是否启用 MSAA 4x 抗锯齿。
        bool msaa = true;
        /// 是否垂直同步 (通常配合 target_fps)。
        bool vsync = true;
        /// 是否按 OS 内容缩放启用高 DPI 内容倍率：`width/height` 是逻辑单位，平台按 display
        /// scale 放大原生窗口与 framebuffer，宿主仍以逻辑坐标布局/输入/渲染。false = 固定 1×
        /// （窗口、输入与探测/基线渲染逐像素确定），用于测试、探针与确定性截图。
        bool high_dpi = true;

        /// 每帧清屏背景色。nullopt（默认）= 跟随当前外观的调色板背景
        /// （`palette.background`），随 light/dark 切换实时变化；
        /// 显式设置则固定为该色，不随主题变化。
        std::optional<foundation::NanColor> background;

        /// Optional fixed-design viewport. When unset, layout follows the window size directly.
        std::optional<ViewportScalePolicy> viewport;

        /// 平台后端。默认 = 本构建的默认后端（装了 SDL3 就是 SDL3）。
        WindowBackend backend = WindowBackend::automatic;

        /// 帧驱动模式。默认 `on_demand`（桌面省电）；游戏/实时渲染可显式设为 `continuous`。
        FrameMode frame_mode = FrameMode::on_demand;

        /// GPU 适配器功耗偏好。默认 `low_power`（优先核显/低功耗档位）。
        GpuPowerPreference gpu_power = GpuPowerPreference::low_power;
    };

} // namespace nandina::app

#endif // NANDINA_EXPERIMENT_APP_WINDOW_CONFIG_HPP
