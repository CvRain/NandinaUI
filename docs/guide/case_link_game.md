# 案例：连连看小游戏

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与结构提要；示例程序与正文由维护者补充后协作完善。

<!-- TODO: 一句话介绍成品效果：一款纯桌面端 2D 连连看小游戏，串联固定比例棋盘网格、最多两拐点寻路算法、自定义连线绘制层、逐帧倒计时进度条、消除缩放淡出动效与结算弹窗。建议读完 02 版式、07 动效与 10 自定义组件后动手。 -->

<!-- TODO: 可选成品截图（支持 <picture> 亮/暗切换）。 -->

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Grid`（棋盘行列）、[`AspectRatio`](../components/aspect_ratio.md)（1:1 棋子/棋盘比例）、`Stack`（棋盘与折线层叠加）、`Column`、`Row`、`Center` |
| 状态与数据 | `Signal` / `Computed`（分数、连击、剩余对数、倒计时、选中格）、纯 C++ 棋盘状态与两拐点 BFS 寻路器 |
| 交互与计时 | [`PointerArea`](../components/pointer_and_gesture_areas.md)（棋子点击）、自定义 `scene::NanControl::on_process(float dt)` + `request_next_frame()` |
| 动效与自绘 | `scene::visual::scale` / `scene::visual::opacity`、自定义 `NanControl` 覆盖层（`IRenderDevice::draw_line()` 绘制消除折线） |
| 反馈与浮层 | [`ProgressBar`](../components/progress_bar.md)（剩余时间）、[`Badge`](../components/badge.md)（连击提示）、[`Dialog`](../components/dialog.md)（胜利/超时结算） |

## 界面结构与状态设计

```text
Column (游戏主容器)
├── Row (顶栏 HUD：得分 Label / 连击 Badge / 洗牌与重开 Button)
├── ProgressBar (倒计时进度条，绑定 remaining_seconds / total_seconds)
├── Expanded (棋盘舞台)
│   └── Center
│       └── AspectRatio (棋盘宽高比)
│           └── Stack
│               ├── Grid (cols × rows 棋盘，每格：PointerArea → Tile Card)
│               └── LinkPathOverlay (自定义 NanControl：透明穿透，on_draw 画折线)
└── Dialog (结算弹窗：胜利/超时统计 + “再来一局” Button)
```

- **核心状态流**：
  - 棋盘数组（含外圈一圈虚拟空边界，方便边界外连线）与游戏状态机 `playing / paused / won / lost`
  - 点击第一个棋子 → 记录 `selected_cell` 高亮；点击第二个棋子 → 若图案相同且存在 ≤2 拐点通路 → 写入折线路径到 `LinkPathOverlay`、触发两格消除动效、加分并刷新连击；否则切换选中格
  - 每帧 `on_process(float dt)` 扣减剩余时间并推进折线淡出；归零或全部消除时打开 [`Dialog`](../components/dialog.md)

## 核心实现拆解

### 1. 棋盘数据模型与“最多两拐点”连通算法

- 使用 `(rows + 2) × (cols + 2)` 带外圈哨兵的网格存储棋子类型（`0` 表示空），统一处理边缘棋子绕外圈相连
- 封装纯函数 `find_link_path(board, a, b) -> std::optional<std::vector<GridCoord>>`：返回 2~4 个拐点坐标，便于单元测试且完全独立于 UI
- 开局与死局检测：成对生成后随机洗牌，无可用连通对时触发洗牌提示或自动重排

<!-- TODO: 补充棋盘数据结构与两拐点寻路函数签名/核心逻辑切片。 -->

### 2. `Grid` + `AspectRatio` 棋盘组装与消除动效

- 用 `Grid` 固定列数铺设棋子，外层套 `AspectRatio` 保证窗口缩放时棋盘整体等比自适应而不被压扁
- 每个棋子以 `PointerArea` 响应点击，使用 `Signal` 驱动选中高亮态；消除时对节点写入 `scene::visual::scale`（缩至 `0.7`）与 `scene::visual::opacity`（淡至 `0.0`），并尊重 `ThemeManager::reduced_motion()`（开启减弱动效时直接隐去）
- 已消除格子保留占位尺寸（隐藏可见性或置空内容），避免移除子节点导致整个 `Grid` 重排错位

<!-- TODO: 补充 Grid 棋子构建、PointerArea 点击处理与 visual::scale/opacity 消除动效代码切片。 -->

### 3. `Stack` 折线覆盖层与 `on_process(float dt)` 倒计时驱动

- 编写轻量自定义控件 `LinkPathOverlay : public scene::NanControl` 置于 `Stack` 顶层：
  - 覆写 `contains_point()` 恒返回 `false`，确保鼠标点击完全透传至下方 `Grid` 棋子
  - 覆写 `on_draw(render::DrawContext& ctx)`：将折线网格坐标映射到当前 `local_rect()` 并经 `ctx.world_transform()` 变换后，逐段调用 `ctx.device().draw_line(p0, p1, thickness, color)` 绘制连线
  - 覆写 `on_process(float dt)` 推进倒计时与折线残留时长（如 `0.25s`），在游戏进行中调用 `request_next_frame()`，游戏暂停/结算时停止请求以恢复 `FrameMode::on_demand` 低功耗休眠

<!-- TODO: 补充 LinkPathOverlay 的 on_draw / on_process / contains_point 代码切片。 -->

## 实战踩坑与优化要点

- **`Stack` 中自定义 `NanControl` 折线层必须透传命中测试**：`LinkPathOverlay` 铺满整个棋盘上方，若不覆写 `contains_point()` 返回 `false`，会拦截所有点击导致棋盘无法操作。
- **使用 `draw_line()` 在覆盖层绘制折线时记得做坐标变换与外圈留白**：`IRenderDevice::draw_line()` 接收世界坐标，需用 `ctx.world_transform().transform_point(...)` 转换局部点；若允许棋盘外圈连线，需给 `Grid` 留出内边距或让覆盖层略大于棋盘，防止外圈连线被裁切。
- **用 `FrameMode::on_demand` + 活跃期 `request_next_frame()` 兼顾流畅与省电**：游戏结算弹窗打开或暂停后不再调用 `request_next_frame()`，CPU/GPU 占用立即归零；无需强行把整个应用锁死在 `FrameMode::continuous`。
- **消除棋子绝不要从 `Grid` 中 `remove_and_delete()`**：删除子节点会让后续棋子向前补位打乱棋盘坐标；应保持网格槽位稳定，仅更新槽位状态与视觉属性。

## 完整可运行工程

- 计划同步至 `NandinaExample/link_game`（完整包含棋盘引擎、主题适配折线层、音效/计时开关与结算统计）。
- 关联指南：[02 · 搭建常见桌面端页面版式](02_desktop_layouts.md)、[07 · 添加过渡动画并尊重减弱动效偏好](07_motion_and_reduced_motion.md)、[10 · 编写可复用的自定义组件](10_custom_widgets.md)
- 关联组件：[`布局容器`](../components/layout_containers.md)、[`AspectRatio`](../components/aspect_ratio.md)、[`PointerArea` 与 `GestureArea`](../components/pointer_and_gesture_areas.md)、[`ProgressBar`](../components/progress_bar.md)、[`Dialog`](../components/dialog.md)
- 原理参考：[布局与尺寸模型](../references/layout_and_constraints.md)、[窗口与应用生命周期](../references/application_and_window.md)
