# 定制品牌主题、明暗切换与 `styles.toml`

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与避坑提要；示例代码与正文由维护者补充后协作完善。

<!-- 导语：入门指南展示了如何启用内置主题族；实际产品往往需要落入自家品牌色、微调组件圆角/描边、支持用户实时切换亮暗与字体缩放，同时确保文字与交互状态满足可读性对比度。 -->

## 你会学到

- 在四个定制层级间合理选型：单组件实例 `set_override(...)` → 组件配方规则 → 外部 `styles.toml`（`StyleDocument`）→ 自定义 `ThemeSchemeFamily` / `ThemeScheme`。
- 使用 `ThemeManager::register_family`、`register_scheme` 与 `AppearanceThemeSelection` 构建跟随系统的双槽亮/暗品牌主题。
- 区分语义 Token（`ColorToken` / `TypographyRole`）与作者显式色/字号，保证明暗切换与无障碍文字缩放（`set_text_scaling`）自动生效。
- 启用 `ThemeContrastPolicy`（`shadow` / `enforce` / `strict`）与 `ContrastExemption`，在注册主题时把关 WCAG 对比度。

## 开始之前

- 建议先阅读：[主题、字体与资源入门](../getting_started/8_theme_and_resources.md)
- 涉及组件：[`Button`](../components/button.md)、[`Card`](../components/card.md)、[`Badge`](../components/badge.md)、[`Label`](../components/label.md)、[`Surface`](../components/surface.md)
- 相关原理：[主题与样式](../references/theme_and_styling.md)、[资源与字体](../references/resources_and_fonts.md)

## 第一步：按影响范围选对样式定制层级

- **单点微调（实例级）**：仅某一个按钮或弹窗需要特殊圆角/间距/配色时，调用组件的 `set_override(RecipeRule{...})`；它只覆写显式指定的字段，并在主题切换后跟随新快照重新解析。
- **配置驱动（文件级）**：需要让设计师或产品在不重新编译的前提下调整色板、主题族与字体声明时，编写 `styles.toml` 并通过 `app.load_styles(path)`（内部解析 `StyleDocument` 并原子提交 `ThemeManager` 与字体族注册）。
- **代码构建完整品牌族（系统级）**：需要复用/派生多套主题或动态生成色板时，基于 `ThemeSchemeContent::from_reference(...)` / `from_semantic_colors(...)` / `derive_content(...)` 构造不可变内容快照并注册到 `ThemeManager`。

<!-- TODO: 补充四层定制选型对照表与示例 -->

```cpp
// TODO: 分别展示 Button::set_override(theme::ButtonRecipeRule{...})
// 与 app.load_styles("styles.toml") 的调用方式与错误处理。
```

## 第二步：注册品牌亮/暗主题族并支持实时切换

- 使用 `ThemeFamilyId::parse("brand/acme")` 与 `ThemeSchemeId::parse("brand/acme-light")` / `"brand/acme-dark"` 声明规范 ID（空 ID 是非法哨兵，绝非隐式默认）。
- 依次调用 `theme_manager.register_family(...)` 与 `register_scheme(...)`，再通过 `theme_manager.select(AppearanceThemeSelection{.light = light_id, .dark = dark_id, .preference = ThemePreference::system})` 启用双槽切换；应用内可随时把 `preference` 改为 `ThemePreference::light` 或 `dark`。
- 内置主题族（`butter` / `fluent` / `material`）可通过 `theme::register_default_theme_families(theme_manager)` 一次性注册，也可作为 `derive_scheme(...)` 的派生起点。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示 register_family + register_scheme（light/dark）+ select(AppearanceThemeSelection)
// 以及设置页切换 ThemePreference 与 app.set_text_scale_override(...)。
```

## 第三步：使用 `ThemeContrastPolicy` 把关配色可读性

- `ThemeManager` 默认处于 `ThemeContrastMode::shadow`：注册、替换、加载 `styles.toml` 或选择匿名 `UnregisteredThemeSource` 时自动按 `default_contrast_profile()` 评估并记录未通过项到 `shadow_contrast_diagnostics()`，不阻断提交。
- 在开发/测试或严格品牌校验流程中，通过 `set_contrast_policy(ThemeContrastPolicy{.mode = ThemeContrastMode::enforce})`（或 `strict` 连同“上下文不足”一并阻断）将对比度检查变为提交门槛；校验在暂存态执行，失败时拒绝提交且不污染当前生效主题。
- 确有设计意图需要豁免单条规则时，通过 `ContrastExemption{.scheme = id, .rule = "..."}` 按稳定规则名与可选规范方案 ID 显式声明，且豁免记录仍可在诊断中追踪。

<!-- TODO: 补充示例程序与分步解释 -->

```cpp
// TODO: 演示配置 ThemeContrastMode::enforce、检查 register_scheme() 返回的
// std::expected<void, ThemeCatalogError> 与 error.detail，以及打印 shadow_contrast_diagnostics()。
```

## 完整示例

<!-- TODO: 补充一个包含自定义品牌亮/暗主题族、styles.toml 片段与实时切换预览的精简示例，或链接至 NandinaExample。 -->

## 什么时候不要这样做

- **随处用硬编码 RGB 颜色与固定像素字号覆盖所有组件**：绕开语义 `ColorToken` 与 `TypographyRole` 会导致切换暗色模式时文字发灰/不可见，且无法响应系统无障碍文字缩放（`set_text_scaling` 对显式 `.font_size(px)` 保持固定）。
- **用 `set_theme(NanTheme)` 强行冻结整棵树里的每个控件**：单控件调用 `set_theme(...)` 会脱离 `ThemeManager` 订阅链，不再跟随全局主题切换；局部差异请改用 `set_override(...)`。
- **把 `ThemeContrastMode::off` 当成解决对比度报错的常规手段**：关闭检查会掩盖深浅模式与 hover/selected 态的可读性回归；应优先调整语义色板亮度层级（如拆分 `muted` / `secondary` / `accent` 层次），确需特例再加精确的 `ContrastExemption`。
- **在 `ThemeObserver` 回调执行期间反向写入 `ThemeManager`**：同步发布期间重入写入会被 `require_idle()` 拒绝并抛错；跨观察者联动应在下一轮事件或安全时机提交。

## 常见问题

- **Q：为什么改了 `styles.toml` 里的字体族声明，只调用 `StyleDocument::apply(theme_manager)` 却没有加载字体？**
  A：<!-- TODO: 说明 1.0 模块分层：`theme` 不依赖 `text`，`StyleDocument::apply(ThemeManager&)` 只提交主题/样式规则；应用层应统一调用 `NanApplication::apply_styles` / `load_styles` 同步完成字体族注册。 -->
- **Q：在设置了局部 `Label` 颜色或字号覆盖后，怎么恢复成跟随当前主题与父级样式上下文？**
  A：<!-- TODO: 说明 1.0 提供的正交重置方法（如 `Label::clear_color_token()` / `clear_text_size()` / `clear_typography_role()` 与 `primitives::Text::clear_style_overrides()`）。 -->
- **Q：如何把系统外观（亮/暗）、系统减弱动效与系统字体缩放一并接入应用？**
  A：<!-- TODO: 说明 `NanApplication` 与 `NanWindow` 默认自动挂载平台偏好源并同步到 `ThemeManager`，以及 `set_text_scale_override` 的覆盖优先级（override > OS > 1.0）。 -->

## 延伸阅读

- 相关专题：[添加过渡动画并尊重减弱动效偏好](07_motion_and_reduced_motion.md)、[组织多页面应用与状态分层](05_app_architecture_and_routing.md)
- 组件参考：[`Button`](../components/button.md)、[`Card`](../components/card.md)、[`Badge`](../components/badge.md)、[`Label`](../components/label.md)、[`Surface`](../components/surface.md)
- 原理参考：[主题与样式](../references/theme_and_styling.md)、[资源与字体](../references/resources_and_fonts.md)
