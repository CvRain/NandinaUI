# 定制品牌主题、明暗切换与 `styles.toml`

入门指南第 8 章演示了如何切换内置主题族；落地真实产品时，你通常还需要注入自家品牌色、局部微调组件圆角，或允许通过 `styles.toml` 不重新编译就换肤，同时用内置对比度门禁兜底可读性。本篇按由轻到重的顺序给出可直接复用的写法。

## 你会学到

- 在三个常用定制层级间选对最小手段：实例 `set_override` → `styles.toml` → 自定义双槽 `ThemeSchemeFamily`（瞬态视觉动效另见 `visual::*`）。
- 用 `ThemeManager::register_family_pair(...)` 与 `apply_semantic_colors(...)` 几行代码注册亮/暗成对品牌主题。
- 开启 `ThemeContrastPolicy`（`shadow` / `enforce` / `strict`）在注册阶段自动拦住低对比度配色。

## 开始之前

- 建议先阅读：[主题、字体与资源入门](../getting_started/8_theme_and_resources.md)
- 涉及组件：[`Button`](../components/button.md)、[`Card`](../components/card.md)、[`Badge`](../components/badge.md)、[`Label`](../components/label.md)、[`Surface`](../components/surface.md)
- 原理延伸：[主题、设计系统与样式覆盖](../references/theme_and_styling.md)、[资源系统、字体与纹理缓存](../references/resources_and_fonts.md)

---

## 第一步：按影响范围选对样式定制层级

| 需求范围 | 推荐方式 | 优点 |
| --- | --- | --- |
| 单个控件特殊外观（例如胶囊主按钮） | `btn.set_override(theme::ButtonRecipeRule{...})` | 只覆写指定字段，亮暗/主题切换后自动重解析 |
| 外部配置文件换肤 + 声明自定义字体 | `styles.toml` + `app.load_styles("styles.toml")` | 不需重编译，原子提交主题规则与字体族 |
| 代码注册完整亮/暗品牌主题族 | `ThemeManager::register_family_pair(...)` | 自动进入 `catalog().paired_families()`，可随系统切换亮暗 |

单点实例覆写示例（只改圆角，其余配色与状态层全部跟随主题）：

```cpp
auto pill_button = ui.make<widget::Button>("立即体验")
    .tone(theme::ButtonTone::primary)
    .configure([](widget::Button& btn) {
        btn.set_override(theme::ButtonRecipeRule{
            .container_radius = theme::ThemeScalar::token(theme::ScalarToken::radius_full),
        });
    });
```

通过 `styles.toml` 加载外部样式（在启动阶段调用）：

```cpp
if (const auto loaded = application.load_styles("styles.toml"); !loaded) {
    log::warn("加载 styles.toml 失败：{}", loaded.error());
}
```

---

## 第二步：代码注册亮/暗成对品牌主题族

用 `ThemeSchemeContent::from(default_design_system(), appearance)` 作为起点，只通过 `apply_semantic_colors(...)` 覆盖品牌主色与焦点环，再一次原子调用 `register_family_pair(...)` 注册亮/暗双槽：

```cpp
#include <nandina/theme/theme_manager.hpp>
#include <array>

auto register_emerald_brand_family(theme::ThemeManager& themes) -> bool {
    const auto family_id = theme::ThemeFamilyId::parse("app:emerald");
    if (!family_id) {
        return false;
    }

    auto light = theme::ThemeSchemeContent::from(
        theme::default_design_system(),
        theme::ColorAppearance::light
    );
    const std::array<theme::SemanticColorOverride, 3> light_overrides{{
        {theme::ColorToken::primary, foundation::NanColor::from_rgb(0.05F, 0.52F, 0.38F)},
        {theme::ColorToken::primary_foreground, foundation::NanColor::from_rgb(1.0F, 1.0F, 1.0F)},
        {theme::ColorToken::ring, foundation::NanColor::from_rgb(0.08F, 0.62F, 0.45F)},
    }};
    if (!theme::apply_semantic_colors(light.palette, light_overrides)) {
        return false;
    }

    auto dark = theme::ThemeSchemeContent::from(
        theme::default_design_system(),
        theme::ColorAppearance::dark
    );
    const std::array<theme::SemanticColorOverride, 3> dark_overrides{{
        {theme::ColorToken::primary, foundation::NanColor::from_rgb(0.24F, 0.80F, 0.60F)},
        {theme::ColorToken::primary_foreground, foundation::NanColor::from_rgb(0.03F, 0.14F, 0.10F)},
        {theme::ColorToken::ring, foundation::NanColor::from_rgb(0.30F, 0.84F, 0.65F)},
    }};
    if (!theme::apply_semantic_colors(dark.palette, dark_overrides)) {
        return false;
    }

    const auto ok = themes.register_family_pair(
        *family_id,
        "Emerald Brand",
        std::move(light),
        std::move(dark)
    );
    return static_cast<bool>(ok);
}

// 注册完成后即可直接选中（自动跟随系统或用户亮暗偏好）：
if (register_emerald_brand_family(application.theme_manager())) {
    (void)application.theme_manager().select_family("app:emerald");
}
```

日常切换亮暗、切换内置/自定义主题族、响应式读取 `is_dark()` 的代码可直接复制 [00 · 高频操作速查 §1](00_quick_recipes.md#1-外观与主题)。

---

## 第三步：启用 `ThemeContrastPolicy` 把关配色可读性

`ThemeManager` 默认处于 `ThemeContrastMode::shadow`（评估并记录到 `shadow_contrast_diagnostics()` 但不阻断）。开发期或自定义换肤器建议切到 `enforce`，不达 WCAG AA 标准的配色会在暂存态直接被拒绝，绝不污染当前正在显示的主题：

```cpp
#include <nandina/theme/contrast_diagnostics.hpp>

themes.set_contrast_policy(theme::ThemeContrastPolicy{
    .mode = theme::ThemeContrastMode::enforce,
    // 确需豁免某条特定规则时，可显式声明 ContrastExemption：
    // .exemptions = {{.scheme = my_scheme_id, .rule = "rule_name"}},
});

const auto res = themes.register_scheme(my_scheme);
if (!res) {
    // res.error().detail 包含具体未通过的规则名、实测对比度与阈值
    log::warn("主题注册被对比度门禁拒绝：{}", res.error().detail);
}
```

---

## 完整可运行示例

包含 `Emerald Brand` 自定义亮/暗品牌主题族注册、内置+自定义主题下拉切换、实例级胶囊按钮覆写，以及点击触发 `ThemeContrastMode::enforce` 低对比度拦截演示的完整程序：

- 源码：[`guides/08_theming_and_branding/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/08_theming_and_branding)
- 本地编译运行：

```bash
meson compile -C buildDir guide_08_theming_and_branding
./buildDir/guides/08_theming_and_branding/guide_08_theming_and_branding
```

---

## 什么时候不要这样做

- **随处用硬编码 RGB 和固定 `.font_size(px)` 覆盖组件**：会绕开语义色（切暗色模式文字发灰或看不清）并脱离全局无障碍文字缩放。
- **对单个控件调 `set_theme(NanTheme)` 来微调圆角或背景**：`set_theme(...)` 会把控件冻结在静态快照上、脱离全局主题切换；局部差异请一律用 `set_override(...)`。
- **一遇到对比度报错就把 `ThemeContrastMode` 设成 `off`**：应先调整前景/背景亮度层级，确有设计意图再精确添加单条 `ContrastExemption`。
- **在 `on_theme_change` 回调里同步回写 `ThemeManager`**：发布期重入写入会被 `require_idle()` 拒绝抛错。

## 常见问题

- **Q：为什么只调用 `StyleDocument::apply(theme_manager)` 时，`styles.toml` 里的字体族声明没有生效？**
  A：因为模块分层上 `theme` 不依赖 `text`。应用代码请统一调用 `app.load_styles(path)` 或 `app.apply_styles(doc)`，由 `NanApplication` 一次性原子提交主题规则并注册字体族。
- **Q：给某个 `Label` 设了局部颜色或字号后，怎么恢复成跟随主题？**
  A：调用对应的正交重置方法即可：`label->clear_color_token()`、`label->clear_text_size()`、`label->clear_typography_role()` 或 `label->clear_font_family()`。
- **Q：文字缩放的生效优先级是什么？**
  A：`app.set_text_scale_override(scale)` > 操作系统文字缩放设置 > `1.0`；传入 `std::nullopt` 即恢复跟随操作系统。

## 延伸阅读

- 综合案例：[案例 3 · 桌面应用设置中心](case_settings_center.md)
- 相关专题：[07 · 添加过渡动画并尊重减弱动效偏好](07_motion_and_reduced_motion.md)、[09 · 管理图片/字体资源与 `nanres` 发布打包](09_resources_fonts_and_packaging.md)
- 原理参考：[主题、设计系统与样式覆盖](../references/theme_and_styling.md)
