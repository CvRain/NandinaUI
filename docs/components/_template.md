# 组件文档模板

> **这是模板，不是组件文档。** 新增或重构组件文档时复制本文件结构，并删除本提示区块与核对清单。
>
> 本模板综合 QML / GTK（gi-docgen）的**精确 API 规格表**、shadcn/ui 的**场景驱动示例与选型对照**，以及 Angular Material 的**分层使用手册与无障碍契约**。所有符号名、签名、默认值、键盘行为与语义属性均须对照源码逐项核对，不凭记忆编写。

## 提交前核对清单

- [ ] 头文件、命名空间、继承链、API 级别与 `tools/header_surface.toml` 及源码一致
- [ ] 所有构造器、`ComponentTraits` 重载、`NodeBuilder` 链式方法与实例方法均与当前代码一致
- [ ] 无 `NodeBuilder` 简写的方法已明确注明通过 `.configure(...)` 或实例指针调用
- [ ] 默认值（尺寸、间距、圆角、状态、配方规则顺序）与 `default_*_recipe()` 及默认 `DesignSystem` 一致
- [ ] 键盘、指针、焦点、滚轮与禁用态行为与 `on_input()` 实际实现一致
- [ ] 语义（`role` / `label` / `value` / `hint` / `state` / `actions` / `on_semantics_action`）与源码一致
- [ ] 已链接至 [`README.md`](README.md) 与 [`coverage.md`](coverage.md) 并通过 `python3 tools/release_check.py --ci` 文档检查
- [ ] 「已知边界」如实写明，不编造也不隐瞒

---

# `<ComponentName>`

<!-- 一句话清晰说明组件定位与核心价值，面向应用开发者。 -->

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/xxx.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl`（或 `primitives::Pressable → scene::NanControl`） |
| 声明式入口 | `ui.make<widget::ComponentName>(...)` |
| 直接工厂 | `widget::ComponentName::create(...)` |
| 语义角色 | `semantics::Role::...` |
| 主题配方 | `theme::XxxRecipe` / `theme::XxxRecipeRule`（或“无独立配方，由委托/子控件承担”） |

## 何时使用

<!-- 简述 2~3 条典型适用场景，再用反向对照表明确与相似组件的分工。 -->

| 场景 | 建议 |
| --- | --- |
| 适用场景描述 | **本组件**（`ComponentName`） |
| 相近但不适合本组件的场景 | 改用 [`OtherComponent`](xxx.md) |

## 快速开始

### 声明式写法（推荐）

```cpp
// 使用 BuildContext（自动继承当前主题并按构建作用域守卫回调生命周期）
auto control = ui.make<widget::ComponentName>(/* ... */).build();
```

### 直接构造写法

```cpp
auto control = widget::ComponentName::create(/* ... */);
```

## 常见用法

<!-- 按真实业务场景组织 3~6 个渐进式示例：基础变体、响应式绑定、状态控制、组合/槽位、主题微调等。 -->

### 场景一：……

```cpp
// 示例
```

### 场景二：响应式绑定与事件处理

```cpp
// 示例
```

## 外观、变体与状态

<!-- 列出所有语义变体枚举（Tone / Treatment / Size / Variant）与交互状态（VisualState），
     说明各自用途、默认值以及视觉搭配建议。 -->

## 结构与槽位

<!-- 若为叶子控件：列出内部原语与 visual_part；
     若有命名槽位或数据模型/委托分层：说明各槽位接受的节点约束、替换行为与生命周期。 -->

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| `ui.make<T>(...)` | `ui.make<widget::ComponentName>(...)` | 声明式入口及所有 `ComponentTraits` 重载（含 `Signal` 绑定重载） |
| `create(...)` | `ComponentName::create(...)` | 静态工厂方法 |
| 构造函数 | `ComponentName(...)` | 直接构造 |

### 构建器链式方法（`NodeBuilder`）

> 以下列出最常配合本组件使用的 `NodeBuilder` 链式方法；所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.anchor_to(...)` 等）与 `.configure([](ComponentName& c) { ... })` 同样适用。

| 构建器方法 | 参数 | 对应实例方法 / 说明 |
| --- | --- | --- |
| `.xxx(...)` | `Type` | 对应 `set_xxx(...)`；说明作用与默认值 |

### 实例方法参考

<!-- 按功能分组（内容与外观 / 状态与交互 / 事件与响应式绑定 / 布局与查询 / 主题与文本管线），
     写清签名、默认/返回值、静默 setter vs 触发事件、异常条件及回调安全契约。 -->

#### 内容与外观

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_xxx(T)` / `xxx()` | `void` / `T` | 说明 |

#### 状态与交互

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_disabled(bool)` / `disabled()` | `void` / `bool` | 说明 |

#### 事件与响应式绑定

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_on_xxx(std::function<...>)` | `void` | 说明触发时机、是否静默 setter 触发、是否允许回调内释放控件 |

#### 主题、样式与管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::XxxRecipeRule)` | `void` | 类型化增量覆盖；跟随主题切换重解析 |
| `set_theme(theme::NanTheme)` / `theme_ref()` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖（不再跟随全局切换） |
| `visual_state()` / `resolved_style()` | `...` | 当前视觉态与已解析样式 |

### 辅助类型与枚举（按需）

<!-- 列出与本组件强绑定的结构体/枚举及其字段默认值。 -->

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 焦点获取与退出条件 |
| `Enter` / `Space` | 激活行为（区分按下与长按 repeat） |
| 方向键 / `Home` / `End` | 导航或调整行为 |
| `Escape` | 取消或关闭行为 |
| 指针操作 | 悬停、按下、移出、释放、拖拽、滚轮等 |
| 禁用态（`disabled`） | 焦点、命中与事件抑制规则 |

## 无障碍语义

| 属性 | 值与说明 |
| --- | --- |
| `role` | `semantics::Role::...` |
| `label` | 来源与调用方需补充的场景 |
| `value` | 当前值表达方式（若有掩码或格式规则需写明） |
| `hint` | 提示文本（无则写“无”） |
| `state` | `focusable` / `focused` / `disabled` / 其余状态位 |
| `actions` | 声明的动作集合及 `on_semantics_action()` 实际执行行为 |

## 主题、配方与实例级定制

<!-- 列出默认配方字段、默认 Token/字面量、默认规则覆盖顺序（以及与视觉状态的交互），
     给出 `set_override(...)` 实例微调示例；若支持 `visual::*` 表现属性或动效，一并说明。 -->

| 配方字段 | 默认值 | 说明 |
| --- | --- | --- |
| `...` | `...` | 说明（含像素/圆角等单位语义） |

```cpp
control->set_override(theme::XxxRecipeRule {
    // 只填写需要覆盖的字段，其余继续跟随主题
});
```

## 最佳实践与常见陷阱

- **……**：说明具体坑点与正确做法。

## 相关组件

- [`OtherComponent`](xxx.md) —— 简述定位与区别

## 已知边界

- 如实列出当前版本尚未覆盖的能力或刻意不做的功能；若无则写“暂无”。
