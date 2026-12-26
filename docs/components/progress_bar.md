# ProgressBar

`ProgressBar` 用于以水平进度条的形式展示后台任务的完成比例或不确定进行中状态——例如文件上传、资源编译、数据导入或模型加载。它同时支持**确定性模式**（`[0, 1]` 连续进度）与**不定长模式**（水平往返滑块），并原生响应系统的减弱动效（`reduced_motion`）与无障碍百分比播报。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/progress_bar_dark.png">
  <img alt="ProgressBar 组件外观预览" src="images/progress_bar_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/progress_bar.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::ProgressBar>(value = 0.0F)` / `ui.make<widget::ProgressBar>(signal)` |
| 直接工厂 | `widget::ProgressBar::create(value = 0.0F, theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::progress_bar` |
| 主题配方 | `theme::ProgressBarRecipe` / `theme::ProgressBarRecipeRule` / `theme::ResolvedProgressBarStyle` |

---

## 何时使用

当任务有可估算的总量、或需要占据一条清晰的水平区域表达长时间进行中的后台任务时使用 `ProgressBar`。如果等待仅需紧凑的局部指示或需要用户交互调节数值，请改用对应组件：

| 场景 | 建议 |
| --- | --- |
| 已知完成比例的下载、导出、编译、批处理任务 | **本组件**（`ProgressBar`，确定性模式） |
| 初始阶段尚不知总量、随后转为确定比例的长任务 | **本组件**（先 `.indeterminate(true)`，确认总量后切回 `false`） |
| 按钮旁、卡片内或未知时长的紧凑忙碌指示 | 改用 [`Spinner`](spinner.md) |
| 内容尚未就绪前占据最终版式以避免页面跳动 | 改用 [`Skeleton`](skeleton.md) |
| 需要用户拖拽、点击或按键调节数值 | 改用 [`Slider`](slider.md) |
| 需要传达带有文案与语义色的状态横幅 | 改用 [`Alert`](alert.md) |

---

## 快速开始

### 声明式写法（推荐）

传入 `reactive::Signal<float>` 可自动建立单向响应式绑定；进度条会随信号值刷新，并在构建作用域释放时自动解除绑定：

```cpp
#include <nandina/widget/progress_bar.hpp>

auto& progress = ui.signal<float>(0.42F);

auto bar = ui.make<widget::ProgressBar>(progress)
               .width(widget::authoring::fill)
               .configure([](widget::ProgressBar& p) {
                   p.set_label("资源上传进度");
               })
               .build();
```

### 直接构造写法

脱离 `BuildContext`（如自定义复合控件内部或单元测试）时，可使用静态工厂 `ProgressBar::create(...)`：

```cpp
auto bar = widget::ProgressBar::create(0.0F);
bar->set_label("索引构建进度");
bar->set_value(0.65F);
```

---

## 常见用法

### 从不定长平滑切换到确定性进度

许多异步任务在“连接/扫描阶段”无法得知总量，待服务器或扫描器返回总字节数后再切入确定性进度。在不定长模式下调用 `set_value(...)` 仍会更新内部存储值，关闭不定长模式时立即呈现最新进度：

```cpp
auto& progress = ui.signal<float>(0.0F);
auto& scanning = ui.signal<bool>(true);

auto bar = ui.make<widget::ProgressBar>(progress)
               .indeterminate(true)
               .width(widget::authoring::fill)
               .configure([](widget::ProgressBar& p) {
                   p.set_label("同步进度");
               })
               .build();

ui.bind(bar, &widget::ProgressBar::set_indeterminate, scanning);

// 扫描完成后写入首个进度并切回确定性模式
progress.set(0.25F);
scanning.set(false);
```

### 搭配可见百分比标签与禁用态

`ProgressBar::set_label(...)` 仅提供无障碍语义名称而不绘制文字；需要向视觉用户展示标题和百分比时，请配合 [`Label`](label.md) 与布局容器组合：

```cpp
auto& progress = ui.signal<float>(0.64F);
auto& paused = ui.signal<bool>(false);
auto& percent_label = ui.computed<std::string>([&progress] {
    const int pct = static_cast<int>(std::lround(progress.get() * 100.0F));
    return std::to_string(std::clamp(pct, 0, 100)) + "%";
});

auto bar = ui.make<widget::ProgressBar>(progress)
               .width(widget::authoring::fill)
               .configure([](widget::ProgressBar& p) {
                   p.set_label("安装包下载");
               })
               .build();
ui.bind(bar, &widget::ProgressBar::set_disabled, paused);

auto panel = ui.column(
    ui.row(
        ui.make<widget::Label>("安装包下载"),
        ui.expanded(ui.make<widget::Label>("")),
        ui.make<widget::Label>(percent_label)
            .color_token(theme::ColorToken::muted_foreground)
    ).width(widget::authoring::fill),
    bar
).gap(6.0F).width(widget::authoring::fill);
```

### 结合主题语义色定制完成/告警进度条

`ProgressBar` 本身不设 `tone` 枚举，需要用成功色或告警色表达磁盘占用、配额预警等业务语义时，通过 `set_override(...)` 覆盖 `fill_fill` Token 即可，亮暗主题切换时自动重解析：

```cpp
auto quota_bar = ui.make<widget::ProgressBar>(0.92F)
                     .width(widget::authoring::fill)
                     .configure([](widget::ProgressBar& p) {
                         p.set_label("存储空间使用率");
                         p.set_override(theme::ProgressBarRecipeRule {
                             .fill_fill = theme::ThemeColor::token(theme::ColorToken::warning),
                             .metrics_height = theme::ThemeScalar::literal(10.0F),
                         });
                     })
                     .build();
```

---

## 外观、变体与状态

`ProgressBar` 没有独立的语义变体枚举，通过两种工作模式与两种视觉状态表达外观：

### 工作模式

| 模式 | 开关 | 视觉表现与语义值 |
| --- | --- | --- |
| 确定性（默认） | `indeterminate() == false` | 填充条从轨道左端向右延伸 `value() × track_width`；无障碍 `value` 为 `"0%"`–`"100%"` |
| 不定长 | `indeterminate() == true` | 宽度为 `indeterminate_segment_fraction × track_width` 的片段沿轨道水平往返滑动（半周期抵达右端）；无障碍 `value` 为空字符串 |

### 视觉状态（`theme::ProgressBarVisualState`）

| 枚举值 | 默认 | 说明 |
| --- | --- | --- |
| `ProgressBarVisualState::normal` | 是 | 常规状态；不定长模式下在树内且可见时按帧推进 |
| `ProgressBarVisualState::disabled` | 否 | 禁用状态；解析末尾将轨道与填充的 `fill` / `border` alpha 乘以 `ScalarToken::opacity_disabled`（默认 `0.45F`），并暂停不定长滑块推进 |

---

## 结构与内部原语

`ProgressBar` 是**无子槽位的纯展示叶子控件**，直接通过 `primitives::BoxPainter` 分两层绘制：

1. **底层轨道（`style.track`）**：按完整控件矩形绘制填充与边框（默认无边框、胶囊圆角）；
2. **顶层填充条（`style.fill`）**：仅当计算得到的 `fill_width > 0.0F` 时绘制，高度与轨道一致。

测量规则（`on_measure`）：

- **宽度**：有界约束下取 `constraints.max_width`；无界约束下回退至配方 `metrics.preferred_width`（默认 `240.0F` 逻辑像素）；
- **高度**：取 `std::max(style.metrics.height, style.metrics.min_height)`（默认 `8.0F` 逻辑像素），最终经 `constraints.constrain(...)` 钳制。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式静态构造 | `ui.make<widget::ProgressBar>(float value = 0.0F)` | 创建 `NodeBuilder<ProgressBar>`，自动注入 `ui.theme()` |
| 声明式响应式绑定 | `ui.make<widget::ProgressBar>(reactive::Signal<float>& value)` | 读取 `value.get()` 初始化，并建立单向绑定 `ui.bind(..., &ProgressBar::set_value, value)` |
| 静态工厂 | `ProgressBar::create(float value = 0.0F, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<ProgressBar>` |
| 构造函数 | `explicit ProgressBar(float value = 0.0F, theme::NanTheme theme = theme::default_theme())` | 直接构造，初始尺寸为 `preferred_width × height` |

### 构建器链式方法（`NodeBuilder<ProgressBar>`）

> 除下表外，所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)` 等）与 `.configure(...)` 均可用。
> 注意：`set_label(...)`、`set_override(...)` 与 `set_theme(...)` 无独立 `NodeBuilder` 链式简写，请通过 `.configure([](widget::ProgressBar& p) { ... })` 调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.value(value)` | `float` | 调用 `set_value(value)` |
| `.indeterminate(on)` | `bool` | 调用 `set_indeterminate(on)` |
| `.disabled(value)` | `bool` | 调用 `set_disabled(value)` |

### 实例方法参考

#### 进度与模式

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_value(float value)` | `void` | **静默**更新进度分数：有限值夹取到 `[0.0F, 1.0F]`，非有限值（`NaN` / `±Inf`）归 `0.0F`；差值不超过 `foundation::nan_epsilon` 时忽略。不定长模式下仍更新存储值但不触发重绘/语义脏，关闭不定长模式后立即生效 |
| `value() const` | `float` | 查询当前已钳制的进度分数 `[0.0F, 1.0F]` |
| `set_indeterminate(bool on)` | `void` | 切换确定性 / 不定长模式（默认 `false`）。模式真正改变时将往返相位重置为 `0.0`（从左端起步）并标记绘制与语义脏；重复设置相同模式为空操作，保持当前相位 |
| `indeterminate() const` | `bool` | 查询当前是否处于不定长模式 |

#### 标签与禁用态

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_label(std::string label)` | `void` | 设置无障碍语义名称（仅进入语义树，不绘制可见文字），标记语义脏 |
| `label() const` | `std::string_view` | 查询当前无障碍标签 |
| `set_disabled(bool disabled)` | `void` | 启用或禁用进度条（默认 `false`）；禁用时按 `opacity_disabled` 淡化并暂停不定长滑块推进 |
| `disabled() const` | `bool` | 查询禁用状态 |

#### 主题、配方与生命周期

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::ProgressBarRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则；全局主题或亮暗模式切换时保留并重新解析 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 以完整 `NanTheme` 快照覆盖控件主题；调用后不再跟随全局 `ThemeManager` 切换外观 |
| `visual_state() const` | `theme::ProgressBarVisualState` | 查询当前生效视觉态（`normal` 或 `disabled`） |
| `resolved_style() const` | `theme::ResolvedProgressBarStyle` | 解析并返回当前状态叠加实例覆盖后的具体样式 |
| `on_theme_changed(...)` / `on_theme_motion_changed(...)` / `on_theme_context_removed()` | `void` | 同步主题快照与 `reduced_motion` 动效策略；移出主题上下文时复位 `reduced_motion` 并按需触发重绘 |
| `on_process(float dt)` | `void` | 帧更新回调：仅在不定长、启用、非减弱动效、树内且可见（含祖先可见）、`0 < fraction < 1` 且 `period > 0` 时推进相位并请求下一帧 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，不可聚焦，不参与焦点链 |
| 键盘 / 指针 / 滚轮 | 不消费任何输入事件 |
| 禁用态（`disabled == true`） | 轨道与填充降低不透明度，设置无障碍 `state.disabled = true`，并暂停不定长往返动画（不请求每帧唤醒） |
| 隐藏或离树 | 节点自身或任意祖先隐藏、或控件未挂载到场景树时，不定长模式暂停相位推进并停止逐帧唤醒 |
| 减弱动效（`reduced_motion`） | 不定长模式停止逐帧推进，改为在轨道水平居中位置（`position = 0.5F`）绘制静态段；恢复完整动效或移出主题上下文后从暂停相位继续推进 |

---

## 无障碍语义

以 `ProgressBar::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::progress_bar` |
| `label` | 当前 `label()`（需由调用方通过 `set_label(...)` 提供，否则为空） |
| `value` | 确定性模式为 `std::lround(value() * 100.0F)` 夹取到 `[0, 100]` 后的百分比字符串（`"0%"` 至 `"100%"`）；不定长模式为空字符串，向辅助技术表达“进度未知” |
| `hint` | 空 |
| `state` | `disabled = disabled()`（其余焦点/交互位均为 `false`） |
| `actions` | `Action::none` |

> 无障碍建议：由于 `ProgressBar` 本身不渲染文字，若未调用 `set_label(...)`，读屏器只能读出“进度条 42%”而无法告知对应哪项任务。请始终设置简洁明确的语义标签（例如 `"文件上传进度"`）。

---

## 主题、配方与实例级定制

默认配方由 `default_progress_bar_recipe()` 定义，解析路径为 `base` → `DesignSystem.components.progress_bar.rules`（默认为空）→ `disabled` 透明变换 → 实例 `override_`：

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `track.fill` | `ColorToken::muted` | 进度轨道背景色 |
| `track.border` / `track.border_width` | `transparent(muted)` / `0.0F` | 轨道描边色与线宽（逻辑 px，参与绘制） |
| `track.radius` | `ScalarToken::radius_full`（`9999.0F`） | 轨道**圆角半径**（逻辑 px，胶囊形态） |
| `fill.fill` | `ColorToken::primary` | 已完成进度段或不定长滑块填充色 |
| `fill.border` / `fill.border_width` | `transparent(primary)` / `0.0F` | 填充段描边色与线宽（逻辑 px，参与绘制） |
| `fill.radius` | `ScalarToken::radius_full`（`9999.0F`） | 填充段**圆角半径**（逻辑 px） |
| `metrics.height` / `metrics.min_height` | `8.0F` / `8.0F` | 轨道高度与最小高度（逻辑 px）；测量取两者较大值 |
| `metrics.preferred_width` | `240.0F` | 无界宽度约束下的默认宽度（逻辑 px） |
| `indeterminate_segment_fraction` | `0.3F` | 不定长滑块占轨道宽度的比例（绘制时夹取至 `[0, 1]`；`<= 0` 或 `>= 1` 时不逐帧重绘） |
| `indeterminate_period` | `1.6F` | 不定长滑块完整往返一次的周期（秒，半周期抵达右端；非正或非有限值暂停推进） |

### 实例级配方覆盖示例

```cpp
bar->set_override(theme::ProgressBarRecipeRule {
    .fill_fill = theme::ThemeColor::token(theme::ColorToken::success),
    .metrics_height = theme::ThemeScalar::literal(6.0F),
    .indeterminate_segment_fraction = theme::ThemeScalar::literal(0.25F),
    .indeterminate_period = theme::ThemeScalar::literal(2.0F),
});
```

---

## 最佳实践与常见陷阱

- **不要把百分比数值直接传给 `set_value(...)`**：`set_value` 接收的是归一化分数 `[0.0F, 1.0F]`，而不是 `0–100`。传入 `42.0F` 会被夹取到 `1.0F`（显示满条 `100%`）；传入 `NaN` 或 `Inf` 会被归零为 `0.0F`。
- **在宽容器内显式使用 `.width(widget::authoring::fill)`**：在 `Column` 等无界或松散宽度父容器下，`ProgressBar` 默认只测得 `preferred_width`（240 px）或父容器上限；如果父容器未做横向拉伸，显式指定 `.width(widget::authoring::fill)` 可确保撑满可用宽度。
- **切勿依赖 `set_label(...)` 显示视觉标题**：`label` 仅写入无障碍语义树，不会在进度条上方或内部绘制文本；视觉标题与数值请与 [`Label`](label.md) 组合布局。
- **避免给不定长模式设置 `0.0F` 或 `1.0F` 的 `indeterminate_segment_fraction`**：在两端极值下动画没有可见位移，组件会主动跳过每帧重绘请求，导致看起来“卡住”。

---

## 相关组件

- [`Spinner`](spinner.md) —— 紧凑圆环形态的不定量加载等待指示器
- [`Skeleton`](skeleton.md) —— 内容就绪前的版式占位骨架块
- [`Slider`](slider.md) —— 支持拖拽、点击与键盘调节的数值输入滑块
- [`Alert`](alert.md) —— 带语义色调与可选操作的内联状态横幅

---

## 已知边界

- 不定长模式仅支持水平方向的线性往返运动，运动方向与三角波曲线固定，暂不支持自定义缓动曲线或垂直方向进度条。
- `label()` 仅进入无障碍语义，不内置内联或旁置的可见文字/百分比槽位。
- 当前默认主题下 `ProgressBarRecipes::rules` 为空，没有针对 `disabled` 的规则级覆写（禁用淡化由解析器统一乘以 `opacity_disabled` 完成）。
