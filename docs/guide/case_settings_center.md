# 案例：桌面应用设置中心

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与结构提要；示例程序与正文由维护者补充后协作完善。

<!-- TODO: 一句话介绍成品效果：典型的双栏桌面设置中心，支持分组切换、实时预览主题族/亮暗外观/文字缩放与减弱动效、草稿脏状态检测，以及未保存离开时弹出 AlertDialog 二次确认。建议读完 01 表单、03 浮层与 08 主题专题后动手。 -->

<!-- TODO: 可选成品截图（支持 <picture> 亮/暗切换）。 -->

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Row` / [`Resizable`](../components/resizable.md)（左栏分组 + 右栏内容）、`ScrollView`、[`Card`](../components/card.md)、[`Divider`](../components/divider.md)、`Column` |
| 设置控件 | [`Switch`](../components/switch.md)、[`Slider`](../components/slider.md)、[`Select`](../components/select.md)、[`RadioButton` / `RadioGroup`](../components/radio_button.md)、[`Button`](../components/button.md)、[`Badge`](../components/badge.md) |
| 主题与系统偏好 | `ThemeManager::select()`、`register_default_theme_families()`、`AppearanceThemeSelection`、`ThemePreference`、`NanApplication::set_text_scale_override()`、`ThemeManager::set_motion_preference()`、`ui.theme_state()` |
| 状态与确认浮层 | `Signal`、`Computed`（脏检测）、`app::NanStore`（持久化配置草稿）、[`AlertDialog`](../components/alert_dialog.md)（未保存离开确认） |

## 界面结构与状态设计

```text
Column (设置中心整页)
├── Row (顶部标题栏：当前分组标题 + "未保存" Badge + 重置/保存 Button)
├── Divider
├── Expanded
│   └── Row (双栏主体)
│       ├── Column (左侧固定宽分组导航：外观 / 通用 / 辅助功能 / 高级)
│       ├── Divider (vertical)
│       └── Expanded → ScrollView
│           └── Column (max_width = 720，当前分组设置卡片组)
│               ├── Card (外观：主题族 Select + 亮/暗/跟随系统 RadioGroup)
│               ├── Card (排版与动效：文字缩放 Slider + 减弱动效 Switch)
│               └── Card (其他分组开关与下拉选项)
└── AlertDialog (未保存改动确认：放弃并离开 / 继续编辑)
```

- **核心状态流**：
  - `committed`（已保存配置快照）与 `draft`（当前编辑态各 `Signal`），`is_dirty = Computed(draft != committed)`
  - 外观类选项（主题族、明暗偏好、字体缩放、减弱动效）支持实时预览；若用户点击“放弃更改”或取消确认，则从 `committed` 回滚到 `ThemeManager` 与 `NanApplication`

## 核心实现拆解

### 1. 配置快照模型与 `Computed` 脏状态检测

- 定义值类型 `AppSettings { theme_family, appearance_pref, text_scale, motion_pref, auto_save, ... }`（支持 `operator==`）
- 将 `committed` 存放在 `SettingsStore : public app::NanStore` 中，页面内以独立 `Signal` 或 `draft` 信号承载控件双向绑定，用 `Computed<bool>` 派生 `is_dirty` 控制“保存/重置”按钮可用态与顶部 `Badge` 提示

<!-- TODO: 补充 AppSettings 结构体、SettingsStore 与 is_dirty 派生信号代码切片。 -->

### 2. 实时联动 `ThemeManager`（主题族、明暗、字号缩放与动效）

- 启动时调用 `theme::register_default_theme_families(app.theme_manager())` 注册内置主题族（`default`、`butter`、`fluent`、`material`）
- 切换主题族或亮/暗/跟随系统（`theme::ThemePreference::{system, light, dark}`）时构造 `theme::AppearanceThemeSelection` 调用 `theme_manager.select(...)` 并检查 `std::expected` 返回值
- 拖动文字缩放 [`Slider`](../components/slider.md) 调用 `theme_manager.set_text_scaling(scale)`（或应用层 `NanApplication::set_text_scale_override(scale)`）；切换减弱动效 [`Switch`](../components/switch.md) 调用 `theme_manager.set_motion_preference(...)`
- 用 `ui.theme_state()` / `ui.theme_selection()` 只读投影在预览卡片中展示当前生效主题与外观

<!-- TODO: 补充主题族 Select、外观 RadioGroup 与文字缩放 Slider 联动 ThemeManager 的代码切片。 -->

### 3. 离开拦截与 [`AlertDialog`](../components/alert_dialog.md) 回滚闭环

- 点击左侧分组切换或返回其他页面按钮时，先检查 `is_dirty.peek()`：
  - 干净时直接切换分组或调用 `navigation.navigate<TargetPage>()`
  - 脏态时暂存 `pending_action` 并打开 `AlertDialog`（设置 `set_dismissible(false)` 防止误点遮罩跳过确认）
- 在 `AlertDialog` 确认“放弃更改”后：恢复 `draft = committed`、回滚 `ThemeManager` 预览状态，再执行 `pending_action`；点击“保存并继续”则先提交 `committed = draft`（并持久化到 `PlatformResourceLocator::config_root()`）再继续

<!-- TODO: 补充拦截函数与 AlertDialog 确认/取消回调代码切片。 -->

## 实战踩坑与优化要点

- **注意 `ThemeManager::select()` 返回 `std::expected` 且禁止重入修改**：不要在 `on_theme_change` 观察回调里再次同步写回 `ThemeManager`，否则会触发重入保护错误；控件回调应先判断目标值与当前选择是否不同再提交。
- **实时预览后取消时别忘回滚应用全局主题**：若用户预览了暗色主题与 `1.25×` 缩放后点击“放弃更改”，只恢复表单 `Signal` 而不重新应用 `committed` 到 `ThemeManager`，会导致界面与保存值不一致。
- **使用 `Slider` 调节 `text_scale` 时控制步长并避开实时高频重排卡顿**：建议设置离散步长（如 `0.85`–`1.50`、步进 `0.05`）或仅在值跨过步进阈值时调用 `set_text_scaling()`，避免像素级拖动频繁触发全树字体缩放。
- **`AlertDialog` 回调中注意 owner-release 安全**：若“放弃并离开”直接触发 `navigation.navigate<...>()` 销毁当前页面，避免在导航调用之后继续访问页面局部状态。

## 完整可运行工程

- 计划同步至 `NandinaExample/settings_center`（含 JSON 配置文件读写、完整主题族预览与未保存拦截）。
- 关联指南：[03 · 组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)、[08 · 定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)
- 关联组件：[`Switch`](../components/switch.md)、[`Slider`](../components/slider.md)、[`Select`](../components/select.md)、[`RadioButton`](../components/radio_button.md)、[`AlertDialog`](../components/alert_dialog.md)
- 原理参考：[主题与样式](../references/theme_and_styling.md)、[资源与字体](../references/resources_and_fonts.md)
