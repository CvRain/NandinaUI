# 案例：桌面应用设置中心

典型的双栏桌面设置中心：支持分组切换、实时预览 4 套内置主题族、亮/暗/跟随系统、全局文字缩放与减弱动效，并具备 `Computed` 脏状态检测，以及未保存切换分组时的 `AlertDialog` 拦截与预览回滚闭环。建议读完 [03 · 浮层](03_overlays_and_menus.md) 与 [08 · 主题](08_theming_and_branding.md) 后动手。

## 目标与能力清单

| 维度 | 使用的 NandinaUI 能力 |
| --- | --- |
| 布局与容器 | `Row`、`Column`、`ScrollView`、[`Card`](../components/card.md)、[`Divider`](../components/divider.md)（垂直分割线 `.orientation(LayoutAxis::vertical)`） |
| 设置控件 | [`Select`](../components/select.md)、[`RadioButton` / `RadioGroup`](../components/radio_button.md)、[`Slider`](../components/slider.md)、[`Switch`](../components/switch.md)、[`Badge`](../components/badge.md) |
| 主题与偏好 | `ThemeManager::select_family`、`set_appearance_preference`、`set_text_scaling`、`set_motion_preference` |
| 状态与确认浮层 | `Signal`、`Computed`（`is_dirty`）、[`AlertDialog`](../components/alert_dialog.md)（未保存拦截与回滚） |

## 界面结构与状态设计

```text
Column (设置中心整页)
├── Row (顶栏：标题 + [脏态] "未保存" Badge + 重置 / 保存 Button)
├── Divider
├── Expanded
│   └── Row (双栏主体)
│       ├── Column (左侧 190px 分组导航：外观与主题 / 排版与无障碍 / 通用行为)
│       ├── Divider (LayoutAxis::vertical)
│       └── Expanded → ScrollView
│           └── Column (max_width = 680，当前分组设置 Card)
└── AlertDialog (未保存改动拦截：放弃并切换 / 继续编辑)
```

## 核心实现拆解

### 1. 快照对比与 `is_dirty` 派生

用值类型结构体 `AppSettings` 承载已提交快照 `committed`，当前表单草稿通过 `Computed<AppSettings>` 聚合，自动派生 `is_dirty` 控制「未保存」徽章与保存/重置按钮可用态：

```cpp
auto& committed = ui.signal<AppSettings>(AppSettings{});
auto& draft = ui.computed([&family_idx,
                           &appearance_mode,
                           &text_scale,
                           &reduced_motion,
                           &auto_save,
                           &launch_minimized] {
    return AppSettings{
        .family_index = family_idx.get(),
        .appearance_mode = appearance_mode.get(),
        .text_scale = text_scale.get(),
        .reduced_motion = reduced_motion.get(),
        .auto_save = auto_save.get(),
        .launch_minimized = launch_minimized.get(),
    };
});
auto& is_dirty = ui.computed([&draft, &committed] { return !(draft.get() == committed.get()); });
```

### 2. 实时联动 `ThemeManager`（含离散步长文字缩放）

控件改动时立即预览到 `ThemeManager`，文字缩放 `Slider` 吸附到 `0.05` 步长避免像素级高频重排：

```cpp
auto scale_slider =
    ui.make<widget::Slider>(text_scale, "文字缩放", 0.85F, 1.40F, 0.05F)
        .width(scene::fill)
        .configure([&themes](widget::Slider& s) {
            s.set_on_change([&themes](float v) {
                const float snapped = std::round(v * 20.0F) / 20.0F;
                themes.set_text_scaling(snapped);
            });
        });
```

### 3. 离开拦截与 `AlertDialog` 预览回滚

点击左侧其他分组时，如果 `is_dirty.peek()` 为真，先暂存待执行动作并弹出不可跳过的 `AlertDialog`；用户点击「放弃并切换」时同时回滚草稿 `Signal` 与 `ThemeManager` 实时外观：

```cpp
auto switch_section = [&active_section, &is_dirty, pending_action, unsaved_weak](int target) {
    if (active_section.peek() == target) {
        return;
    }
    if (!is_dirty.peek()) {
        active_section.set(target);
        return;
    }
    *pending_action = [&active_section, target] { active_section.set(target); };
    if (const auto d = unsaved_weak.lock()) {
        d->open();
    }
};
```

## 实战踩坑与优化要点

- **放弃改动时别忘同步回滚 `ThemeManager`**：因为外观类设置是实时预览的，只重置草稿 `Signal` 而不重新应用 `committed` 到 `ThemeManager`，会导致界面样式与已保存值不一致。
- **调节 `text_scale` 用离散步长**：步进 `0.05` 既满足精细调节，又不会在拖滑块时每移动 1 像素就重算整棵树的字号。
- **禁止在 `on_theme_change` 观察回调里再次写入 `ThemeManager`**：同步发布期重入会被 `require_idle()` 拒绝。

## 完整可运行工程

- 源码：[`guides/case_settings_center/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/case_settings_center)
- 本地编译运行：

```bash
meson compile -C buildDir case_settings_center
./buildDir/guides/case_settings_center/case_settings_center
```

- 关联指南：[03 · 组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)、[08 · 定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)
- 原理参考：[主题、设计系统与样式覆盖](../references/theme_and_styling.md)
