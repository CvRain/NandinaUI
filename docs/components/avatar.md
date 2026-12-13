# Avatar

> 🟡 本文档的框架、符号表与默认值已按代码核对；带 `<!-- TODO -->` 的叙述性正文待人工手写。

<!-- TODO: 一句话说明 Avatar（圆形首字符头像占位与姓名语义）解决什么问题。 -->

## 何时使用

<!-- TODO: 补充正向场景与反向场景。 -->

| 场景 | 建议 |
| --- | --- |
| <!-- TODO --> | 本组件（`Avatar`） |
| 需要展示真实图片资源并控制裁剪/适应方式 | 改用 [`Image`](image.md) |
| 状态/分类标签展示 | 改用 [`Badge`](badge.md) |

## 快速开始

<!-- TODO: 最小可运行示例（优先 `ui.make<widget::Avatar>("Alice")`）。 -->

```cpp
// TODO
```

## 外观与变体

圆形容器（默认 `box_size = 40.0F`、`radius = radius_full`）居中显示 `initials()`。
`AvatarInitials::first`（默认）取名称的首个 UTF-8 码点，保留原有前导空白行为。
`AvatarInitials::words` 按 Unicode 空白分词，跳过连续空白，取前两个词各自的首字素簇。
例如 `ada lovelace` 显示 `AL`，单词名只取一个字素簇，空名或纯空白名显示空字符串。
两种模式都只把 ASCII 小写字母转为大写。

## 公开 API

头文件：`nandina/widget/avatar.hpp`（`namespace nandina::widget`，继承 `scene::NanControl`）。

| 成员 | 说明 |
| --- | --- |
| `Avatar::create(name = {}, theme = default_theme())` | 工厂入口 |
| `ui.make<Avatar>(name = {})` | 声明式入口，支持 `.initials_mode(AvatarInitials::words)` |
| `set_name(std::string)` / `name()` | 设置或查询完整名称（同时作为无障碍 `label`） |
| `set_initials_mode(AvatarInitials)` / `initials_mode()` | 切换或查询缩写模式，切换后立即重绘 |
| `initials()` | 根据当前模式返回缩写，`words` 保留组合字符与 emoji 字素簇 |
| `set_theme(NanTheme)` / `theme_ref()` / `set_override(AvatarRecipeRule)` / `resolved_style()` | 主题、实例覆盖与解析样式 |
| `set_text_pipeline(...)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | 文本布局管线配置 |

## 槽位与组合

无槽位（纯展示叶子控件，内部持有单个离树 `primitives::Text`）。

## 事件与绑定

纯展示组件，无用户交互事件。

## 键盘与指针行为

| 输入 | 行为 |
| --- | --- |
| Tab / 键盘 / 指针 | 纯展示控件，不可聚焦，不消费输入事件 |

## 无障碍语义

- `role`：`semantics::Role::generic`
- `label`：完整 `name()`（非截断后的首字符）

<!-- TODO: 补充读屏语义说明。 -->

## 主题与覆盖

配方类型：`theme::AvatarRecipe` / `theme::AvatarRecipeRule` / `theme::ResolvedAvatarStyle`（`default_avatar_recipe()`）。

| 配方字段 | 默认 | 说明 |
| --- | --- | --- |
| `container` | `fill = muted`，无边框，`radius = radius_full`（`9999.0F`） | 圆形底板 |
| `label` | `muted_foreground`、`TypographyRole::label`（14 px） | 居中缩写 |
| `metrics.box_size` | `40.0F` | 固定正方形边长 |

实例级覆盖示例：

```cpp
// TODO: set_override(...)
```

## 常见坑

<!-- TODO: 补充真实踩过的坑。 -->

- <!-- TODO -->

## 相关组件

- [`Image`](image.md) —— 资源图片展示组件
- [`Badge`](badge.md) —— 状态/分类徽章

## 已知空白

- 当前仅为文字圆形占位，不支持直接加载图片头像。
- 非 ASCII 字母保留原有大小写。
