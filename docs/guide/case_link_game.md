# 案例：连连看小游戏

一款桌面端 2D 连连看小游戏，串联了等比缩放棋盘、最多两拐点 BFS 寻路、透明穿透的自定义折线绘制层、逐帧倒计时进度条、消除缩放淡出动效与结算弹窗。建议读完 [02 · 版式](02_desktop_layouts.md)、[07 · 动效](07_motion_and_reduced_motion.md) 与 [10 · 自定义组件](10_custom_widgets.md) 后动手。

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Grid`（6×8 棋盘）、[`AspectRatio`](../components/aspect_ratio.md)（等比舞台）、`Stack`（棋盘与折线层叠加） |
| 状态与数据 | `Signal` / `Computed`（分数、连击、剩余对数、倒计时）+ 纯 C++ `LinkBoard` 两拐点 BFS 寻路器 |
| 交互与计时 | [`PointerArea`](../components/pointer_and_gesture_areas.md)（棋子点击）、自定义 `NanControl::on_process(dt)` + 活跃期 `request_next_frame()` |
| 动效与自绘 | `visual::scale` / `visual::opacity` 消除动效、自定义 `LinkPathOverlay`（`IRenderDevice::draw_line`） |
| 反馈与浮层 | [`ProgressBar`](../components/progress_bar.md)、[`Badge`](../components/badge.md)、[`Dialog`](../components/dialog.md)（结算与重开） |

## 界面结构与状态设计

```text
Column (游戏主容器)
├── Row (顶栏 HUD：得分 Badge / 连击 Badge / 剩余对数 / 洗牌与重开 Button)
├── ProgressBar (倒计时进度条，响应式绑定 time_left / total)
├── Expanded (棋盘舞台)
│   └── Center
│       └── AspectRatio (8:6 棋盘比例)
│           └── Stack
│               ├── Padding(16) → Grid (6×8 固定槽位：PointerArea → Surface → Label)
│               └── LinkPathOverlay (自定义 NanControl：contains_point()=false 穿透，on_draw 画折线)
└── Dialog (胜利 / 超时结算弹窗)
```

## 核心实现拆解

### 1. 带外圈空边界的纯 C++ 棋盘与两拐点寻路

把 `6×8` 棋盘放在 `8×10` 数组中央（四周留一圈值为 `0` 的虚拟空通路），边缘棋子绕棋盘外框连线无需特判，直接跑一套最多 2 次转弯的 BFS 即可返回 2~4 个拐点 `GridCoord`（完整实现见 `LinkBoard::find_link_path`）。

### 2. 固定槽位 `Grid` 与 `visual::scale`/`opacity` 消除动效

每个棋子槽位都提前挂好 `.behavior(visual::opacity, ...)` 与 `.behavior(visual::scale, ...)`。消除时**不从 `Grid` 移除子节点**（否则后续棋子前移导致整盘错位），只需把该格内容清空并写入缩小淡出目标值：

```cpp
auto tile_surface =
    ui.surface(ui.center(label).width(scene::fill).height(scene::fill))
        .width(scene::fill)
        .height(scene::fill)
        .behavior(widget::visual::opacity, motion::tween(0.18F).easing(motion::ease_out))
        .behavior(widget::visual::scale, motion::tween(0.18F).easing(motion::ease_out))
        .build();

// 消除时平滑缩小淡出（减弱动效开启时自动即时收敛）：
widget::property::write(*slot.surface, widget::visual::opacity, 0.0F);
widget::property::write(*slot.surface, widget::visual::scale, foundation::NanPoint{0.72F, 0.72F});
```

### 3. 指针穿透的折线绘制层与按需倒计时驱动

`LinkPathOverlay` 叠在 `Stack` 顶层，负责两件事：画出短暂淡出的折线，以及只在对局进行中推进倒计时：

```cpp
class LinkPathOverlay final : public scene::NanControl {
public:
    // 关键：铺满棋盘上方但不拦截点击
    [[nodiscard]] auto contains_point(foundation::NanPoint) const -> bool override {
        return false;
    }

    void on_process(float dt) override {
        bool keep_running = false;
        if (active_ && on_tick_) {
            on_tick_(dt);
            keep_running = active_;
        }
        if (path_ttl_ > 0.0F) {
            path_ttl_ = std::max(0.0F, path_ttl_ - dt);
            if (path_ttl_ <= 0.0F) {
                path_.clear();
            }
            mark_paint_dirty();
            keep_running = keep_running || (path_ttl_ > 0.0F);
        }
        // 结算或暂停后不再请求下一帧，窗口自动恢复 FrameMode::on_demand 低功耗休眠
        if (keep_running) {
            request_next_frame();
        }
    }

    void on_draw(render::DrawContext& ctx) override {
        if (path_.size() < 2) {
            return;
        }
        // 将网格坐标映射到 local_rect() 并转成世界坐标后逐段 draw_line(...)
        for (std::size_t i = 0; i + 1 < path_.size(); ++i) {
            ctx.device().draw_line(map_point(path_[i]), map_point(path_[i + 1]), 4.0F, color);
        }
    }
};
```

## 实战踩坑与优化要点

- **`Stack` 顶层自绘覆盖层必须覆写 `contains_point()` 返回 `false`**：否则会吃掉所有鼠标事件，棋子完全点不动。
- **给棋盘 `Grid` 四周留 `Padding(16)`**：否则贴边两颗棋子绕外圈连线时会贴着画布边缘被裁切。
- **消除棋子绝不要调用 `remove_and_delete()`**：保留固定网格槽位并把视觉透明度设为 `0.0F`，棋盘坐标才不会乱。
- **不要为了倒计时把整个窗口改成 `FrameMode::continuous`**：仅在游戏活跃期于 `on_process` 末尾调用 `request_next_frame()`，弹窗结算后待机占用立即归零。

## 完整可运行工程

- 源码：[`guides/case_link_game/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/case_link_game)
- 本地编译运行：

```bash
meson compile -C buildDir case_link_game
./buildDir/guides/case_link_game/case_link_game
```

- 关联指南：[02 · 搭建常见桌面端页面版式](02_desktop_layouts.md)、[07 · 添加过渡动画并尊重减弱动效偏好](07_motion_and_reduced_motion.md)、[10 · 编写可复用的自定义组件](10_custom_widgets.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[窗口与应用生命周期](../references/application_and_window.md)
