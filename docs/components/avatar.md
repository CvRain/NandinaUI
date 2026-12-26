# Avatar

`Avatar` 是用于展示用户、成员或实体身份标识的圆形文字头像占位控件。它根据传入的完整名称自动提取首字符或双词缩写并居中渲染，同时向无障碍树暴露完整名称，适用于联系人列表、评论区、协作用户栏与账户菜单。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/avatar_dark.png">
  <img alt="Avatar 组件外观预览" src="images/avatar_light.png" width="760">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/avatar.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Avatar>(name = {})` |
| 直接工厂 | `widget::Avatar::create(std::string name = {}, theme::NanTheme theme = theme::default_theme())` |
| 语义角色 | `semantics::Role::generic`（`label` 为完整 `name()`） |
| 主题配方 | `theme::AvatarRecipe` / `theme::AvatarRecipeRule` / `theme::ResolvedAvatarStyle` |

---

## 何时使用

当界面需要以紧凑的圆形标识代表某位用户或协作者，且仅需姓名缩写占位时使用 `Avatar`：

| 场景 | 建议 |
| --- | --- |
| 成员列表、评论作者、个人资料栏中的圆形姓名缩写头像 | **本组件**（`Avatar`） |
| 需要加载并显示真实用户头像图片文件或 `res://` 纹理 | 改用 [`Image`](image.md) |
| 展示状态文本或分类胶囊徽标（如“管理员”“在线”） | 改用 [`Badge`](badge.md) |
| 需要可点击移除的联系人/接收人标签 | 改用 [`Chip`](chip.md) |

---

## 快速开始

### 声明式写法（推荐）

```cpp
#include <nandina/widget/avatar.hpp>

auto avatar = ui.make<widget::Avatar>("Ada Lovelace")
                  .initials_mode(widget::AvatarInitials::words)
                  .build();
```

### 直接构造写法

```cpp
auto avatar = widget::Avatar::create("林微音");
avatar->set_initials_mode(widget::AvatarInitials::first);
```

---

## 常见用法

### 单字首字符 vs 双词缩写

默认 `AvatarInitials::first` 取首个 UTF-8 码点（适合中文姓名或单字标识）；多词英文姓名推荐使用 `AvatarInitials::words` 提取前两个词的首字素簇：

```cpp
// "林微音" -> "林"
auto cn_avatar = ui.make<widget::Avatar>("林微音");

// "ada lovelace" -> "AL"
auto en_avatar = ui.make<widget::Avatar>("ada lovelace")
                     .initials_mode(widget::AvatarInitials::words);
```

### 用户行组合（头像 + 姓名 + 角色徽章）

```cpp
auto member_row = ui.row(
    ui.make<widget::Avatar>("Grace Hopper")
        .initials_mode(widget::AvatarInitials::words),
    ui.column(
        ui.make<widget::Label>("Grace Hopper")
            .typography_role(theme::TypographyRole::label),
        ui.make<widget::Label>("架构师")
            .typography_role(theme::TypographyRole::caption)
            .color_token(theme::ColorToken::muted_foreground)
    ).gap(2.0F),
    ui.make<widget::Badge>("维护者")
        .tone(theme::BadgeTone::primary)
        .treatment(theme::BadgeTreatment::outlined)
).gap(12.0F);
```

### 定制尺寸与强调底色

`Avatar` 默认是 40×40 逻辑像素的中性圆形，可通过 `set_override(theme::AvatarRecipeRule { ... })` 定制紧凑或大号头像及语义配色：

```cpp
auto large_avatar = ui.make<widget::Avatar>("Nandina UI")
                        .initials_mode(widget::AvatarInitials::words)
                        .configure([](widget::Avatar& a) {
                            a.set_override(theme::AvatarRecipeRule {
                                .container_fill = theme::ThemeColor::token(
                                    theme::ColorToken::primary
                                ),
                                .label_color = theme::ThemeColor::token(
                                    theme::ColorToken::primary_foreground
                                ),
                                .label_font_size = theme::ThemeScalar::literal(18.0F),
                                .metrics_box_size = theme::ThemeScalar::literal(56.0F),
                            });
                        })
                        .build();
```

### 响应式姓名绑定

通过 `ui.bind(...)` 将名称信号绑定到 `Avatar::set_name`，名称变更时缩写、布局与无障碍标签自动同步更新：

```cpp
auto& display_name = ui.signal<std::string>("Alice Chen");
auto bound_avatar = ui.make<widget::Avatar>(display_name.get())
                        .initials_mode(widget::AvatarInitials::words)
                        .build();

ui.bind(bound_avatar, &widget::Avatar::set_name, display_name);
```

---

## 外观、变体与状态

`Avatar` 是纯展示控件，无交互视觉状态枚举，提供以下缩写提取模式：

### 缩写提取模式（`widget::AvatarInitials`）

| 枚举值 | 默认 | 提取规则与示例 |
| --- | --- | --- |
| `AvatarInitials::first` | 是 | 取 `name()` 的首个 UTF-8 码点（保留前导空白行为），若为 ASCII 小写字母 `a–z` 则转为大写；空字符串返回空。例：`"alice"` → `"A"`、`"张三"` → `"张"` |
| `AvatarInitials::words` | 否 | 按与进程区域设置无关的 Unicode `White_Space` 分词，跳过连续空白，取前两个词各自的首个字素簇（经 `utf8::next_grapheme_boundary` 保留组合变音符号与 Emoji），每个词首码点若是 ASCII `a–z` 则转大写。例：`"ada lovelace"` → `"AL"`、`"  Single  "` → `"S"`、`"   "` → `""` |

---

## 结构与内部原语

`Avatar` 是**无子槽位的叶子控件**：

- 外层容器由 `primitives::BoxPainter` 按 `style.container` 绘制圆形底板（默认 `radius_full`）；
- 内部以值成员持有离树 `primitives::Text`（`overflow = TextOverflow::clip`、`max_lines = 1`），每次绘制时按松散约束测量并水平垂直居中摆放在容器内；
- `on_measure()` 始终按 `style.metrics.box_size` 请求正方形尺寸并受父约束收敛。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Avatar>(std::string name = {})` | 注入 `ui.theme()`，返回 `NodeBuilder<Avatar>` |
| 静态工厂 | `Avatar::create(std::string name = {}, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Avatar>` |
| 构造函数 | `explicit Avatar(std::string name = {}, theme::NanTheme theme = theme::default_theme())` | 直接构造，初始尺寸设为 `{box_size, box_size}` |

### 构建器链式方法（`NodeBuilder<Avatar>`）

> 通用布局约束（`.width(...)`、`.height(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`）与 `.configure(...)` 均可用。
> 注意：`set_name(...)`、`set_override(...)` 与 `set_theme(...)` 无独立构建器简写，请通过 `.configure([](widget::Avatar& a) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.initials_mode(mode)` | `widget::AvatarInitials` | 调用 `set_initials_mode(mode)` |

### 实例方法参考

#### 内容与缩写模式

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_name(std::string name)` / `name() const` | `void` / `std::string_view` | 设置或查询完整名称；更新内部缩写文本，并标记布局脏与无障碍语义脏 |
| `set_initials_mode(AvatarInitials mode)` / `initials_mode() const` | `void` / `AvatarInitials` | 切换或查询缩写模式（默认 `first`）；模式变化时重算缩写并仅标重绘（同值无操作） |
| `initials() const` | `std::string` | 按当前 `name()` 与 `initials_mode()` 计算并返回展示缩写 |

#### 主题、覆盖与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::AvatarRecipeRule rule)` | `void` | 整体替换实例级类型化覆盖规则，主题或亮暗切换时保留并重新解析；标记重绘与布局脏 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（调用后不再随全局 `ThemeManager` 切换外观） |
| `resolved_style() const` | `theme::ResolvedAvatarStyle` | 解析并返回当前外观下叠加实例覆盖后的样式 |
| `set_text_pipeline(text::TextPipeline pipeline)` | `void` | 显式设置内部文本管线并标布局脏 |
| `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 场景树默认文本管线与字体上下文注入钩子 |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，`is_focusable()` 为 `false`，不参与焦点遍历 |
| 键盘与指针 | 不消费输入事件；若需可点击头像按钮，请在外层包裹 [`PointerArea`](pointer_and_gesture_areas.md) 或使用 [`Popover`](popover.md) / [`DropdownMenu`](dropdown_menu.md) 触发器 |

---

## 无障碍语义

以 `Avatar::semantics_properties()` 为准：

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::generic` |
| `label` | 完整原始名称 `name()`（而非截断后的缩写 `initials()`），确保读屏器播报用户全名而非孤立字母 |
| `value` / `hint` | 空 |
| `state` | `focusable = false`、`focused = false`、`disabled = false` |
| `actions` | `semantics::Action::none` |

---

## 主题、配方与实例级定制

配方类型：`theme::AvatarRecipe` / `theme::AvatarRecipeRule` / `theme::ResolvedAvatarStyle`，基准由 `default_avatar_recipe()` 定义（默认设计系统无额外规则）。

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `container.fill` | `ColorToken::muted` | 圆形底板填充色 |
| `container.border` / `border_width` | `transparent(muted)` / `0.0F` | 描边色与线宽 |
| `container.radius` | `ScalarToken::radius_full`（`9999.0F`） | 圆形全圆角 |
| `label.color` | `ColorToken::muted_foreground` | 缩写文字颜色（受外层 `StyleContext` 文本色继承影响） |
| `label.font_size` / `role` | `ScalarToken::typography_role_label`（默认 14 px） / `TypographyRole::label` | 缩写排版尺度与角色 |
| `metrics.box_size` | `40.0F` | 正方形边长（逻辑 px） |

### 实例级配方覆盖示例

```cpp
auto small_ring = ui.make<widget::Avatar>("Linus Torvalds")
                      .initials_mode(widget::AvatarInitials::words)
                      .configure([](widget::Avatar& a) {
                          a.set_override(theme::AvatarRecipeRule {
                              .container_border = theme::ThemeColor::token(
                                  theme::ColorToken::border
                              ),
                              .container_border_width = theme::ThemeScalar::token(
                                  theme::ScalarToken::border_thin
                              ),
                              .label_font_size = theme::ThemeScalar::literal(12.0F),
                              .metrics_box_size = theme::ThemeScalar::literal(32.0F),
                          });
                      })
                      .build();
```

---

## 最佳实践与常见陷阱

- **传入完整姓名而非手动截断的首字母**：`Avatar` 会把 `name()` 原样暴露给无障碍 `label`，若直接传入 `"AL"` 会导致读屏器无法播报真实姓名。请传入 `"Ada Lovelace"` 并让 `initials_mode` 负责提取缩写。
- **修改头像尺寸应通过 `AvatarRecipeRule::metrics_box_size`（必要时联动 `label_font_size`）**：虽然也可直接设 `.width(...)` / `.height(...)`，但通过配方覆盖修改 `metrics_box_size` 能确保正方形测量和字号比例保持协调。
- **注意 `AvatarInitials::first` 保留前导空白**：若数据源可能带前导空格（如 `"  Alice"`），`first` 模式会取到空格而显示为空白；不确定输入是否干净时请先 trim 或使用自动跳过空白的 `AvatarInitials::words`。
- **仅做 ASCII 大小写转换**：非 ASCII 字母（如带重音的拉丁字母 `é` 或西里尔字母）在 `initials()` 中保留原始大小写。

---

## 相关组件

- [`Image`](image.md) —— 加载并展示真实头像照片与纹理资源
- [`Badge`](badge.md) —— 轻量状态与分类胶囊徽章
- [`Chip`](chip.md) —— 带可选移除动作的联系人/属性标签
- [`Label`](label.md) —— 配套展示用户名与副标题文本

---

## 已知边界

- 当前仅支持文字圆形占位，不内置图片头像与加载失败回退槽位；图片头像需使用 [`Image`](image.md) 或按加载状态切换展示。
- 大小写归一化仅转换 ASCII 小写字母 `a–z`，非 ASCII 字母保留原始大小写。
