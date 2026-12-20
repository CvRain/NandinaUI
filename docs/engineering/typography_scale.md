# 排版尺度与单位（P4.6 Step 1 + Step 2a + Step 2b + Step 3）

> **状态（2026-11-11）**：Step 1 已实施——Tailwind 兼容的 13 档字号枚举、可主题覆盖的
> `NanTypeScale`、`Leading` 行高 token、`TextStyle` 行高乘数与 `Label` 作者入口。
> **Step 2a 已实施**：语义 `TypographyRole` 7 角色与 `Label::set_typography_role()`。
> **Step 2b 已实施（2026-11-11）**：role 表纳入 `NanTypeScale::roles` 并支持主题覆盖；
> **Label 默认 role 改为 body（16 px / normal 1.5）**，未显式设置字号/行高的文本获得中文优先
> 的正文行高；显式字号仍保留后端默认行高。新增 showcase Typography 展示页（字号/行高/role/
> body 默认四节）。**组件配方已迁移到语义 role 尺寸 token**（`ScalarToken::typography_role_*`，
> 默认配方只引用语义 role 字号（旧 `typography_label_*` 标量 token 已在 2026-12-05 移除）；C++ 主题覆盖 role 表会同步改变组件字号），
> styles.toml 也可引用 `$tokens.typography.role.*`；role 表可通过 styles.toml
> `[themes.<name>.roles.<role>]` 覆盖。**Step 2b 收口已实施（2026-11-12）**：默认组件配方消费
> role 的 leading/weight/slant（`TypeStyle::role` → `ResolvedTypeStyle` → 统一文本桥），
> 手工构造文本样式的组件迁移到 `widget::internal::apply_type_metrics()`；双平台各 8 条
> （共 16 条）SDF/CPU 页面 golden 重新采集并由维护者批准，label/typography 页 **0 像素差异**，
> 差异集中在按钮文字的 500 合成字重与随后的 1–2 px 宽度调整。
> **Step 3 模型已实施（2026-11-12）**：`NanTypeScale` 新增 `text_scale`（rem 语义的用户文字
> 缩放因子）与 `max_text_px`（可选 cap，0 关闭）；token/role 字号按
> `root × ratio × text_scale` 解析后再 cap，显式 `.font_size(px)` 保持 fixed；运行时宿主入口
> `ThemeManager::set_text_scaling()` 已提供（重建快照 + 发布 revision）。
> **OS 来源子批已实施（2026-11-13）**：`app/system_preferences.hpp` 的
> `ISystemPreferencesSource` 经 `IPlatformWindow::system_preferences_source()` 注入，
> `NanApplication` 负责 attach/sync/poll 与 override 仲裁；Windows SDL 平台从注册表
> `TextScaleFactor` 节流读取并在首帧前应用。
> **Linux 桌面设置与跨平台外观/减弱动效桥接已实施并复核（2026-11-24）**：
> `SystemPreferencesSnapshot` 新增 `appearance` / `reduced_motion` 与纯校验函数
> `text_scale_from_factor()` / `text_scale_from_dpi()`；`NanApplication` 将三项 OS 偏好
> 桥接到 `ThemeManager::set_system_preferences()` 与 `set_text_scaling()`（异常安全解绑与缓存回滚），
> `NanWindow` 在关闭、析构及打开失败路径自动解除平台来源；`SdlPlatformWindow` 组合跨平台
> `SDL_GetSystemTheme()` / `SDL_EVENT_SYSTEM_THEME_CHANGED` 与平台子源（Linux：
> `LinuxSystemPreferencesSource` 按 XDG Desktop Portal `busctl` → `gsettings` / KDE
> `kcmfonts`/`kdeglobals` / GTK `settings.ini` 顺序读取，子进程带 150 ms 超时，稳态由配置文件
> `stat()` 门控不拉起子进程；Windows 沿用注册表来源，待 Windows 实机复验）。GNOME Wayland
> 实机启动同步与运行期亮暗/辅助功能实时切换已验收通过；持久化归应用（框架不写用户配置）。
> 本文是契约；`docs/components/label.md` 与 `docs/engineering/design_tokens.md` 记录用法。

## 1. 单位决定

1. **作者字号单位是逻辑像素（DIP）**，等价于 CSS px：布局、测量、命中与绘制都在逻辑空间，
   平台内容缩放（P4.5a/b 的 `display_scale`）最后一步才映射到物理像素。**OS 缩放始终跟随**，
   不为字号提供绕过通道；物理像素字号只属于测试/探针（`WindowConfig::high_dpi=false`）。
2. **不提供 pt**。pt 在 Web/桌面里通常只是 4/3 逻辑 px 的换算糖；引入两套单位语义会让
   “这个字号到底跟不跟随缩放”变得不可判定。确需印刷来源的数值时，作者自己乘 4/3 后写逻辑 px。
3. **不提供物理像素字号**。同一窗口跨 125%/175% 显示器时物理字号恒定会让文字在另一块屏上
   不可读，破坏 P4.5b 已验收的混合 DPI 行为。
4. **`TextSize` 是相对量，显式 px 是绝对量**（与 CSS 的 rem/px 分野一致）：
   - `TextSize` 通过主题的 `NanTypeScale.root_base`（默认 16）× 比例解析；主题或未来的
     用户文字缩放调整 root_base 时，所有 token 字号一起变化；
   - `Label::set_font_size(px)` / builder `.font_size(px)` 是绝对逻辑 px，不随 root_base 变化，
     即“固定 28px”的语义（在 175% 屏上仍是 28 逻辑 px，由 OS 缩放映射为 49 物理像素）。
5. **不做 vw/vh、em、字符串 class 解析**。桌面 UI 的文字不应随窗口宽高变化；em 的父字号
   相对链当前没有作者需求；字符串 `"text-sm"` 会丢失类型安全，保持 typed DSL。

## 2. 字号尺度（Tailwind 兼容）

`theme::TextSize` 与 `NanTypeScale`（`nandina/theme/typography_scale.hpp`）定义 13 档，
默认 root base = 16 逻辑 px：

| 枚举 | 名称 | ratio | 默认逻辑 px | Tailwind |
| --- | --- | --- | --- | --- |
| `TextSize::xs` | xs | 0.75 | 12 | `text-xs` |
| `TextSize::sm` | sm | 0.875 | 14 | `text-sm` |
| `TextSize::base` | base | 1.0 | 16 | `text-base` |
| `TextSize::lg` | lg | 1.125 | 18 | `text-lg` |
| `TextSize::xl` | xl | 1.25 | 20 | `text-xl` |
| `TextSize::xl_2` | 2xl | 1.5 | 24 | `text-2xl` |
| `TextSize::xl_3` | 3xl | 1.875 | 30 | `text-3xl` |
| `TextSize::xl_4` | 4xl | 2.25 | 36 | `text-4xl` |
| `TextSize::xl_5` | 5xl | 3.0 | 48 | `text-5xl` |
| `TextSize::xl_6` | 6xl | 3.75 | 60 | `text-6xl` |
| `TextSize::xl_7` | 7xl | 4.5 | 72 | `text-7xl` |
| `TextSize::xl_8` | 8xl | 6.0 | 96 | `text-8xl` |
| `TextSize::xl_9` | 9xl | 8.0 | 128 | `text-9xl` |

> **命名说明**：C++ 标识符不能包含 `-`（`xl-3` 会被解析成减法），所以 Tailwind 的 `2xl … 9xl`
> 在代码里写作 `xl_2 … xl_9`；`text_size_name()` 与 Tailwind class 仍是 `2xl … 9xl`。
> 不提供 `xl2` 这类紧凑拼写，避免两个名字并存。

- 常用档位是 xs…xl_5；xl_6…xl_9 面向展示级内容（桌面应用很少用），但一次写入，避免以后
  因缺档位而破坏 API。
- `NanTypeScale` 同时携带 `ratios[13]` 与 `leading[6]`；主题可改 `root_base`、任意单档
  ratio 或任意 leading 值。非法（非有限/≤0）的覆盖在解析时回退到标准值，不产生 NaN 布局。
- 现有 `NanTypographyTokens::label_sm/md/lg` 与 `TypographyRoles` 保留；Step 2 迁移时
  `label_sm/md/lg`（14/16/18）与 `TextSize::sm/base/lg` 数值一致，迁移只改归属不改视觉。

## 3. 行高（Leading）

`theme::Leading` 定义 6 档乘数（相对字号）：

| 枚举 | 名称 | 乘数 |
| --- | --- | --- |
| `Leading::none` | none | 1.0 |
| `Leading::tight` | tight | 1.25 |
| `Leading::snug` | snug | 1.375 |
| `Leading::normal` | normal | 1.5 |
| `Leading::relaxed` | relaxed | 1.625 |
| `Leading::loose` | loose | 2.0 |

- **中文优先**：Step 2 起 body/paragraph 等正文角色默认 `normal`（1.5）；紧凑控件标签可用
  1.25–1.375。当前所有既有文本仍走 `TextStyle::line_height = 0` 的历史默认（字体度量；无度量
  后端回退 `1.2×字号`），所以 Step 1 **不改变现有视觉**；Step 2 迁移并重批 golden 后才切换默认。
- `TextStyle::line_height` 语义：`0` = 后端默认；`>0` = `font_size × 该乘数`（HarfBuzz 与
  deterministic 后端都已消费）。数值必须是有限非负，非法值抛 `std::invalid_argument`。

## 4. 作者 API（Step 1 + Step 2a）

```cpp
// 语义 role：一次给出字号 + 行高 + 字重/斜体默认值（颜色仍走组件的颜色 token）。
ui.make<widget::Label>(graph, "Title")
    .typography_role(theme::TypographyRole::heading)
    .build();

// Token 路径：跟随主题 root base/ratio，以及未来的用户文字缩放。
ui.make<widget::Label>(graph, "Title")
    .text_size(theme::TextSize::xl_3)    // 默认 30 逻辑 px
    .leading(theme::Leading::tight)     // 1.25 × 字号
    .build();

// 数值 override：覆盖 token；line_height(0) 恢复 token/role/后端默认。
label->set_line_height(1.9F);

// 绝对逻辑 px：不随 root base 变化，等价 CSS px（不是物理像素）。
label->set_font_size(28.0F);
```

优先级（与组件既有语义一致）：

1. 显式 `set_font_size(px)` / `.font_size(px)`（实例覆盖）；
2. 继承的 `StyleContext.font_size`（父级显式字号）；
3. `set_text_size(TextSize)`（组件级尺度 token）；
4. `set_typography_role(role)` 的 role 字号；
5. 组件默认（Label 默认 role = `body`：base 16 px + normal 1.5 leading）。
   行高：显式 `set_line_height()` > `set_leading()` token > role 的 leading > body 默认
   （仅当没有显式/继承/`text_size` 字号时）> 后端默认；
   字重/斜体：显式 `set_font_weight/slant` 或继承 font context > role 的 weight/slant；
   主题变化时 token/role 会重新解析，显式数值保持不变。
6. `set_leading()` / `set_line_height()` 都是布局相关变更：会重测文本（不是 paint-only）。

## 5. 语义排版 role（Step 2a）

`theme::TypographyRole` 在尺度/行高之上定义 7 个用途角色。role 只描述类型度量（字号、行高、
字重、斜体），**颜色不属于 role**，仍由组件的语义色 token（如 `foreground`）决定，避免角色与
配色耦合。默认映射（root base 16）：

| role | TextSize | 默认逻辑 px | Leading | weight | 典型用途 |
| --- | --- | --- | --- | --- | --- |
| `display` | xl_4 | 36 | tight (1.25) | 600 | 页面主视觉标题 |
| `heading` | xl_2 | 24 | snug (1.375) | 600 | 区块标题 |
| `title` | xl | 20 | snug (1.375) | 600 | 卡片/列表标题 |
| `subtitle` | lg | 18 | normal (1.5) | 500 | 次级标题 |
| `body` | base | 16 | normal (1.5) | 400 | 正文（中文优先行高） |
| `label` | sm | 14 | tight (1.25) | 500 | 控件标签 |
| `caption` | xs | 12 | snug (1.375) | 400 | 说明/元数据 |

- role 的 px 与 leading 仍经主题 `NanTypeScale` 解析：主题改 `root_base`、ratio 或 leading
  factor，role 结果随之变化（见 `[widget][label][typography]` 的自定义主题用例）。
- **Step 2b：role 表可通过 `NanTypeScale::roles` 主题覆盖**（例如
  `scale.roles[typography_role_index(TypographyRole::heading)] = {.size = TextSize::xl_5, ...}`）；
  未覆盖的 role 保持 canonical 表。role 的 weight/slant 自 P4.7 起可见（合成回退）。
- **Label 默认 role = body**：没有显式字号/`text_size`/继承字号时，Label 使用 16 px + normal
  1.5 leading；`set_font_size()`、`set_text_size()` 或 StyleContext 字号会保留后端默认行高，
  除非作者显式给 leading/role/line-height。现有页面 golden 不受影响（showcase 文本大多显式指定
  字号）；Typography 展示页演示了这条默认。
- **组件配方消费 role 尺寸与度量（2026-11-12 收口）**：默认 `Button`/`TextField`/`TextArea`/
  `Alert`/`EmptyState`/`Dialog`/`Tabs`/`Tooltip`/菜单与选择器族等配方改用
  `ScalarToken::typography_role_*` 并给文本槽位带上语义 `role`；解析后 role 的 leading/
  weight/slant 经 `TypeStyle::role` → `ResolvedTypeStyle` → 统一文本桥（手工构造路径用
  `widget::internal::apply_type_metrics()`）进入控件。紧凑控件映射 label role（1.25 / 500），
  多行 `TextArea` 用 body role（1.5）；字号 token 不变。显式样式上下文字体与组件级显式
  weight/slant（如 `Button::set_font_weight()`）保持优先。
- **豁免**：Slider 的数值标签沿用字面 12 px，没有配方 `TypeStyle`，本批不接入 role 度量；
  正文行高的完整 CJK 页面审计按需扩展。
- Step 2a 只新增 API/测试，不改任何组件默认；Step 2b 的 Label 默认变化不改变已批准的
  8 条页面 golden（Windows/Linux 复测 0 差异）。

## 6. 主题覆盖入口

- C++：`NanTokens::typography.scale`（`root_base` / `ratios` / `leading` / **`roles`**）随
  `DesignSystem`/`ThemeSchemeContent` 快照进入主题；控件在 `on_theme_changed` 重新解析 token。
- 文件主题：`styles.toml` 的配方字段可以引用 `$tokens.typography.role.display…caption`
  （解析到当前 role 尺寸），见 `design_tokens.md`“令牌的引用形式”。**role 表可按主题覆盖**：

```toml
[themes.dark.roles.label]
size = "xl"        # TextSize 名称
leading = "loose"  # Leading 名称
weight = 700       # 1..1000
slant = "italic"   # normal / italic / oblique
```

  未给出的字段保留默认 canonical 值；未知 role/枚举值会作为解析错误返回。C++ 仍可直接改
  `NanTypeScale::roles`。

## 7. 验证（Step 1 + Step 2a + Step 2b）

- 单测：`[theme][typography]`（13 档映射/名称/ratio、自定义 root base 与单档覆盖、非法值回退、
  leading 乘数、默认 DesignSystem 携带标准尺度、7 个 role 的映射/名称、**role 表主题覆盖与
  越界 role 回退 body**）；`[widget][label][typography]`
  （**Label 默认 body 16/1.5**、显式字号/`text_size` 后的行高行为、token 解析、主题变化重解析、
  显式字号优先、行高 token/数值优先级、role 字号/行高/字重、**主题覆盖 role 表**）；
  `[theme][typography][recipe]`（默认 `Button` 配方引用 role 尺寸 token；覆盖 label role
  为 xl 后解析字号 20 px）；`[theme][toml][typography]`（styles.toml 引用
  `$tokens.typography.role.subtitle` 解析为 18 px）；`[theme][typography][scaling]`（用户缩放
  1.25× 下 base 16→20、caption 12→15、display 36→45；cap 28 后 display 被限制；非法因子/cap
  回退）；`[widget][label][typography][scaling]`（Label 默认 body 随 1.25× 变为 20 px，
  显式 21 px 保持 fixed，token 字号缩放，cap 18 生效）；`[theme][manager][typography][scaling]`
  （运行时 `set_text_scaling(1.25,28)` 发布 revision、DesignSystem/theme 同步缩放，Button
  标签 14→17.5 px；外观切换后保持；相同值不发布；NaN/-1 重置为 1.0/0）；
  `[theme][typography][role-metrics]`（`TypeStyle::role` 把 leading/weight/slant 带入
  `ResolvedTypeStyle`，role 表覆盖后 700/italic/2.0 生效）与
  `[widget][typography][role-metrics]`（统一文本桥把行高/字重/斜体写入 `TextStyle`；
  显式样式上下文字体仍优先）；
  `[theme][toml][typography][roles]`
  （styles.toml 的 `[themes.dark.roles.label]` 覆盖 size/leading/weight/slant，Button 标签
  随之变为 20 px；未知 role/尺寸名返回解析错误）；
  `[text][layout][line-height]`；`[authoring][typography]`。
- 红先记录：Step 1 行高后端、Step 2a display role size；Step 2b role 表覆盖/越界回退；组件
  role 消费用例把 Button 配方临时改回 legacy 字号 token 后失败（`*token` 是 label_sm、不是
  role_label），恢复后通过；styles.toml role 表用例临时跳过 `parse_role_overrides()` 后
  label role 仍为 sm、测试失败；Step 3 临时让 `text_size_px()` 直接返回 `root × ratio` 后，
  `[theme][typography][scaling]` 的 `16 == 20` 失败；运行时入口用例把 `set_text_scaling()`
  临时改成 no-op 后 revision 未变化而失败；role metrics 用例把解析结果临时改回默认
  0/400/normal 后行高断言失败，文本桥用例把映射临时改回默认后同样失败；恢复后均通过。
- **2026-11-12 B1 收口验证**：`[theme][typography][recipe][role-metrics]`（默认配方带 role；
  覆盖 role 表同时改变字号/行高/字重/斜体）、`[widget][button][typography][role-metrics]`、
  `[widget][text-field][typography][role-metrics]`。红先：默认配方去掉 `.role` 后断言失败，
  组件侧移除 `apply_type_metrics()` 调用后行高/字重断言失败。Windows 全量 125/125（unit
  104/104）、Linux 全量 129/129；矩阵 ASan unit 104（+1 预期 SKIP）、no-RTTI unit 106/106、
  no-SQLite unit 101（+1 预期 SKIP）、纯 tools 8/8，`release_check --ci` 8/8；双平台各 8 条
  页面 golden 按原始协议重采（CPU = GPU 设备 + SDF off，SDF = GPU 设备）后由维护者批准：
  label/typography 8 条 0 像素差异，home/anchors 差异只落在按钮文字与 1–2 px 宽度调整。
- **2026-11-13 OS 来源子批验证**：`[app][system-text-scale]` 覆盖 percent 映射边界（100/125/
  150/225/0/99/226/0xFFFFFFFF）、override > OS > 1.0 仲裁、同值不重复发布 theme revision、
  非法值回退、首个来源生效与 detach；`[app][windows][text-scale]` 在 Windows 上真实读取注册表
  并只断言文档范围 1.0–2.25。**2026-11-13 端到端验收**：临时将注册表设为 150 后以
  `NANDINA_EXPECT_TEXT_SCALE=1.5` 运行真实来源用例，OS→`WindowsSystemTextScaleSource`→
  `NanApplication`→`ThemeManager` 全链路通过（39 断言），随后恢复原值并复跑通过（详见
  [Windows 验收](windows_acceptance.md) §10）；窗口内文字重排的人工目检仍待。红先：临时忽略
  override 后 23 条断言中 1 条失败；临时放宽 percent 上界后 32 条断言中 1 条失败，恢复后通过。
  Windows 全量 129/129；Linux 全量 133/133，矩阵 ASan unit 108（+1 预期 SKIP）、no-RTTI 110、
  no-SQLite 105（+1 预期 SKIP）、纯 tools 通过，`release_check --ci` 8/8。
- 全量 Windows/Linux 套件与 release gates 在提交时运行；**2026-11-11 中文版重批**仍是
  TextField hover/菜单高 DPI/图集修复后的历史基线记录。

## 8. Step 3：用户文字缩放与 cap（已实施 2026-11-12）

`NanTypeScale` 新增两个字段，默认值保证现有视觉不变：

| 字段 | 默认 | 语义 |
| --- | --- | --- |
| `text_scale` | `1.0` | 用户/无障碍文字缩放因子（rem 语义）；非有限/非正回退 1.0 |
| `max_text_px` | `0.0` | 可选上限（逻辑 px），0 关闭；正有限值在缩放后对 token/role 结果取 min |

解析规则（唯一入口 `text_size_px()`）：

```text
text_size_px(scale, size)
  = min(root_base × ratio[size] × text_scale, max_text_px if > 0)
```

- **fixed**：显式 `.font_size(px)` / `set_font_size(px)` 是绝对逻辑 px，不乘 `text_scale`、
  不受 cap 影响（CSS px 语义）；`TextSize`/role 派生字号才缩放。这保留“作者明确指定像素”
  的稳定性，同时让正文/标题等 rem 语义文本跟随用户设置。
- **cap**：`max_text_px` 是唯一 cap 入口。例如主题设 `text_scale=1.5, max_text_px=28`，
  display role 的 36 px 结果被限制在 28 px；普通 body 16×1.5=24 px 不受影响。
- **行高**：`leading` 仍是字号倍数，缩放过字号后行距自然跟随；role 的 leading/weight 消费
  限制同 §7。
- **宿主运行时入口**：`ThemeManager::set_text_scaling(scale, max_px)` 接受宿主/应用传入的用户
  或无障碍文字缩放；它重建带缩放 token 的有效 `DesignSystem` 快照并发布一次 theme revision，
  已挂载控件因此在 `on_theme_changed` 中重解析。覆盖值是宿主状态，切换外观/方案后仍保持；
  相同值不重复发布，非法值重置为 1.0/0。应用可通过 `NanApplication::theme_manager()` 调用。
  显式 `.font_size(px)` 仍 fixed。
- **OS 来源子批（2026-11-13）**：`nandina/app/system_preferences.hpp` 定义
  `SystemPreferencesSnapshot`、`ISystemPreferencesSource`（`snapshot()` + 自节流的
  `poll_changes()`）与纯函数 `text_scale_from_percent()`（Windows 100–225 → 因子，越界
  视为无来源）。`IPlatformWindow::system_preferences_source()` 默认返回 nullptr；
  `NanWindow::open()` 在首帧构建前 attach 平台来源并 sync 一次，`tick()` 在输入阶段前
  `poll_system_preferences()`。仲裁顺序为 **应用 override > OS 快照 > 1.0**，非法值按 1.0；
  同一有效值/ cap 不重复发布 theme revision。Windows SDL 平台读取
  `HKCU\Software\Microsoft\Accessibility\TextScaleFactor`（REG_DWORD，约 500 ms 节流）；
  持久化归应用（框架不写配置/注册表）；显式 `.font_size(px)` 仍 fixed。
- **Linux 桌面设置与跨平台系统偏好桥接（2026-11-24 已复核提交）**：
  - `SystemPreferencesSnapshot` 扩展 `appearance`（`std::optional<theme::ColorAppearance>`）与
    `reduced_motion`（`std::optional<bool>`），并新增纯函数 `text_scale_from_factor(double)`
    （接受有限 `[0.5, 3.0]`，越界返回 `nullopt` 不静默钳位）与 `text_scale_from_dpi(double)`
    （按 `dpi / 96.0` 经前者校验，`0` 视为未设置）。
  - `NanApplication::sync_system_preferences()` / `poll_system_preferences()` 将 `appearance`
    （回退 `light`）与 `reduced_motion`（回退 `false`）合并成一次
    `ThemeManager::set_system_preferences()` 提交，使 `ThemePreference::system` 与
    `MotionPreference::system` 跟随系统；显式 `light`/`dark` 或固定方案仍受用户优先保护。
    `NanWindow::close()` 与 `open()` 失败路径会在 `platform_->destroy()` 之前自动解除由窗口
    接入的平台来源（应用显式注入的自定义来源不受影响）。
  - `SdlPlatformWindow` 使用 `SdlSystemPreferencesSource` 组合 SDL3 原生 `SDL_GetSystemTheme()`
    + `SDL_EVENT_SYSTEM_THEME_CHANGED`（事件驱动、跨 Linux/Windows，返回 `UNKNOWN` 时回退
    平台子源）与平台子源。Linux 下 `LinuxSystemPreferencesSource` 不新增硬编译依赖：优先在
    会话 D-Bus 可用时用 `busctl --user --json=short` 一次读取 XDG Desktop Portal
    （`org.freedesktop.appearance` + `org.gnome.desktop.interface`），按桌面环境顺序回退
    `gsettings` 与纯文件读取（KDE `kcmfonts`/`kdeglobals`、GTK4/GTK3 `settings.ini`）；
    外部命令统一带 150 ms 超时与输出上限；`poll_changes()` 先按 500 ms 节流再对用户配置文件
    做 `stat()` 门控，稳态零子进程。`page_probe` 不经 `NanWindow`，28 条页面 golden 与宿主
    桌面完全隔离。
- `em` 父字号相对链、每组件独立 fixed 列表不是本批目标；“fixed/cap”指上述显式 px 与全局上限。

## 9. 系统默认 UI 字体发现（Linux 与 Windows）

> 背景：应用默认应直接使用当前操作系统的桌面 UI 字体，而不是固定呈现一套内嵌字体；同时在缺字形、
> 无字体服务或确定性测试/视觉回归场景下仍需可靠的兜底路径。仓库内仅随源码保留一份约 250 KB 的
> 内嵌回退字体 `nandina/assets/default_font/default-ui.ttf`（`families/default-ui` / `fonts/default`），
> 历史上未被引用的 24 MB `subprojects/caskaydia-cove` Git 子模块已于 2026-12-20 移除（仓库现为 0 子模块）。

### 9.0 跨平台统一策略与确定性边界

- **策略开关**：`NanApplicationConfig::default_font_policy` 为公开枚举
  `DefaultFontPolicy::{legacy_builtin, system}`。自 2026-12-12 起，`NanApplication{}` 无参构造、
  `NanApplicationConfig` 聚合构造与 `NanApplicationConfig::for_process()` 均默认 `system`，
  让最小应用在 Linux 与 Windows 上开箱即用系统桌面字体；确定性单元测试、`page_probe`、
  `sdf_device_test` 与 `window_lifecycle` 测试显式指定 `legacy_builtin`，确保 26 条 Linux 页面
  golden 与宿主桌面字体完全隔离。
- **跨平台环境变量覆盖**：两端均优先识别 `NANDINA_FONT_FAMILY`（默认 UI 字体族）与
  `NANDINA_MONO_FONT_FAMILY`（等宽字体族 `families/system-mono`），方便调试与用户显式指定。
- **事务性提交与安全网**：字体计划经 `FontFamilyRegistry::apply_system_font_plan()` 一次性提交；
  主字体解析失败时保持注册表原状（回落到内嵌 `families/default-ui`），且成功时始终将
  `families/default-ui` 保留在回退链最末尾，保证即使极端无字体环境也不会出现空白字形。
- **通用边界**：默认字体发现只决定 family 与受控 fallback；桌面字号（如 GNOME `11`）不改写
  typography token，字重元数据不全局覆写默认 body weight；系统字体设置变更需重启应用，运行时
  热更新不在本范围。

### 9.1 Linux：桌面偏好 + Fontconfig（2026-12-10）

- **分层来源**：
  1. `NANDINA_FONT_FAMILY` / `NANDINA_MONO_FONT_FAMILY`；
  2. GNOME/GTK：`gsettings get org.gnome.desktop.interface font-name` /
     `monospace-font-name`，失败时读 GTK4/GTK3 `settings.ini`；
  3. KDE Plasma：`kreadconfig6` → `kreadconfig5` → `~/.config/kdeglobals`（KDE 路径不查
     gsettings，避免机器上附带 GNOME schema 时读到错误默认值）；
  4. 纯 WM/未知环境：直接使用 Fontconfig 的 `sans-serif` / `monospace`。
  XDG Desktop Portal 继续只承载外观/文字缩放/减弱动效，不用来读取字体名。
- **族名校验**：Fontconfig 已知 family 列表用于最长前缀校验，而不是把整串当族名。
  例如 GNOME 的 `'Google Sans Flex Medium 11'` 解析为 family `Google Sans Flex`、
  weight 500、size 11；若直接把 `Medium` 留在 family 中，Fontconfig 会回退到
  `wqy-zenhei`。GTK 逗号格式、Qt5/Qt6 `QFont::toString()` 序列化串与无 Fontconfig
  启发式都有独立测试。
- **Fontconfig 接入**：运行时 `dlopen("libfontconfig.so.1")`，不新增编译/链接依赖；
  `FcGetVersion()`/符号表校验失败时静默降级。通过 `FC_FILE`/`FC_INDEX` 直接加载
  `FreeTypeFontFace`，支持 `.ttc` 与可变字体命名实例；跳过不可缩放位图字体，
  `(canonical_path, face_index)` 去重，fallback 链上限 6 个 face，并显式检查代表性 CJK
  码位（`U+4E2D`/`U+95E8`）覆盖，不足时补旧目录 CJK，链尾始终保留内嵌 `families/default-ui`。
- **Linux 验证**：主套件、ASan、no-RTTI、no-SQLite、tools、`release_check --ci` 与 Linux
  13 页 CPU/SDF golden 各 13/13 0 差异；当前 GNOME 实测选中 `Google Sans Flex`、CJK 覆盖、
  mono `JetBrainsMono Nerd Font`。

### 9.2 Windows：桌面消息字体 + DirectWrite 运行时发现（2026-12-20）

- **零额外构建/链接依赖**：`nandina/text/detail/windows_font_backend.cpp` 在运行期通过
  `LoadLibraryW(L"dwrite.dll")` + `GetProcAddress("DWriteCreateFactory")` 接入 DirectWrite，
  并使用显式本地 IID 常量（不依赖 MSVC 专属 `__uuidof`，也不链接 `dwrite.lib`/`uuid.lib`），
  兼容 MSVC 与 MSYS2/MinGW-w64。`dwrite.dll` 不可用时静默回落，不阻塞应用启动。
- **分层来源与候选顺序**：
  1. 环境变量 `NANDINA_FONT_FAMILY`（若设置且在系统字体集合中可解析）；
  2. 系统当前桌面 UI 字体：`SystemParametersInfoW(SPI_GETNONCLIENTMETRICS)` 读取
     `lfMessageFont.lfFaceName`（英文 Windows 通常为 `Segoe UI`，简体中文 Windows 通常为
     `Microsoft YaHei UI`）；
  3. 兜底候选：`Segoe UI` → `Microsoft YaHei UI` → `Microsoft YaHei` → `Arial`。
- **字重/斜体变体与去重**：为主 UI 族加载原生 `{400/500/700 normal, 400/700 italic}` 最多 5 个
  变体，跳过 DirectWrite 合成（`DWRITE_FONT_SIMULATIONS_NONE` 以外）的次级匹配，交由框架统一的
  FreeType/HarfBuzz 合成回退处理，并按 `(canonical_path, face_index)` 去重（支持 `.ttc` 集合索引）。
- **受控回退链（上限 6 个 face）**：
  1. 若主 UI 族未覆盖代表性 CJK 码位（`U+4E2D`/`U+95E8`），按序取首个可用且覆盖 CJK 的系统族：
     `Microsoft YaHei UI` → `Microsoft YaHei` → `Yu Gothic UI` → `Malgun Gothic` → `SimSun`；
  2. 若主族不是 `Segoe UI`（例如中文 Windows 上主族为 `Microsoft YaHei UI`），追加 `Segoe UI`；
  3. 追加 `Segoe UI Symbol`；
  4. 若上述仍无 CJK 覆盖，再回退旧目录扫描 `find_system_cjk_font()`；
  5. 链尾保留内嵌 `families/default-ui`。
- **可选等宽族（`families/system-mono`）**：优先 `NANDINA_MONO_FONT_FAMILY`，其次按序尝试
  `Cascadia Mono` → `Cascadia Code` → `Consolas` → `Courier New`（加载 Regular/Bold/Italic），
  缺失不影响 UI 字体族提交。
- **验证状态（平台分记）**：
  - **Linux**：跨平台计划装配与回退逻辑经注入式 `FakeWindowsFontBackend` 在 Linux 单元测试中验证（`tests/system_fonts_tests.cpp` `[windows]` 覆盖英文/中文 Windows 偏好、模拟面跳过、环境变量覆盖、旧目录 CJK 兜底与重复注册原子失败），`buildDir` 全量 unit 117/117、ASan/no-RTTI `system-fonts`、`nandina-subproject-fixture`（0 子模块离线 SDK）与 `release_check --ci` 8/8 全部通过。
  - **Windows 实机（2026-12-20）**：Windows 11（MSVC 19.52 `/W4 /WX` 零警告通过 `windows_font_backend.cpp` 与 `system_fonts.cpp`，MSYS2 UCRT64 Clang 23.1.3 编译并运行 `system_fonts_tests.exe` 全部 10 用例 / 94 断言通过，`header-surface` 229 头文件通过）：
    - 默认配置实机日志：`ui='Microsoft YaHei UI' (2 faces, 2 fallbacks, cjk=true, source=directwrite) mono='Cascadia Mono'`；
    - 环境变量覆盖实机日志（`NANDINA_FONT_FAMILY="Segoe UI"` + `NANDINA_MONO_FONT_FAMILY="Consolas"`）：`ui='Segoe UI' (5 faces, 2 fallbacks, cjk=true, source=env) mono='Consolas'`。
    - 桌面交互窗口（`nandina_showcase.exe`）中文字体渲染观感仍由维护者在真实桌面目检确认。

### 9.3 声明字体的资源与回退顺序

内置字体族键为 `families/default-ui`，对应的资源键为 `fonts/default`。TOML 的
`faces[].resource` 引用资源键，C++ 可直接取 `resource::builtin_default_font_key`。
检查声明是否生效时，核对首个解析结果的资源和声明字重。系统 CJK 回退也能提供可用字形，
仅判断结果非空会掩盖资源键错误。

`FontFamilyRegistry::resolve()` 按请求族、默认族、默认回退族的顺序遍历各自的回退链。
共享族保留首次深度优先访问的位置。例如 UI 依次回退到 Latin 和 CJK，两者又都回退到
Symbols，解析顺序为 UI、Latin、Symbols、CJK。沿当前路径回到祖先时返回 `invalid_fallback`。

字体族、别名或回退链更新后，`FontPipelineCache` 在下一次请求时丢弃旧缓存并重新解析。
注册失败不影响缓存。调用方已持有的管线仍可使用，现有控件重新请求时才会取得新管线。

## 10. 后续（未实施）

- **Step 2b 已收口（2026-11-12）**：默认组件配方消费 role 的尺寸与 leading/weight/slant，
  手工文本样式组件已迁移到统一 bridge；仅 Slider 数值标签按豁免保留字面字号。
  正文行高的完整 CJK 页面审计按需扩展。
- **Step 3 剩余**：Windows 与 Linux OS 来源均已接（2026-11-13 / 2026-11-23；Windows 跨平台
  外观联动仍待 Windows 实机复验）；应用级持久化决策仍归应用层；如需要，再评估纯 D-Bus 信号
  监听替代 500 ms `stat()` 门控轮询、每角色独立 cap 或组件级 fixed 列表。`em` 父字号相对链仍非目标。
- **P4.7**：默认字体族只有 Caskaydia Cove Regular 一个 face；合成回退已于 2026-11-10
  实施，因此 role 表的 500/600 字重现在可见。**2026-11-12 决策：本轮不投资真实多 face
  资产**（许可、包体积、CJK 覆盖与全部页面 golden 重批成本），合成回退继续作为默认路径；
  若后续要做真实 Medium/Bold/Italic，按 P4.7 后续增强单独立批。
