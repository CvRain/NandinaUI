# 一次写计数器示例暴露出的四处 DSL 摩擦，与把 `NodeBuilder` 拆成 CRTP 能力 Mixin 的决定

**时间**：2026-12-29  
**相关提交**：`77741453`（枚举统一收口）、`b7b550c8`（`NodeBuilder` CRTP Mixin 重构与响应式/命名统一）  
**相关文档**：[编码与 API 规范 §4](../docs/engineering/coding_conventions.md#4-api-设计)、[模块依赖规则](../docs/engineering/module_dependency.md)、[作者 DSL 与内容测量](../docs/engineering/authoring_dsl_and_content_measurement.md)

---

## 起因：一段只有 40 行的计数器示例

在准备进入 `1.0.0-rc.1`、动手为独立仓库编写最基础的 `06_signal_counter` 示例时，作者写下了这样一段代码：

```cpp
auto label = ui.make<widget::Label>()
        .width(50)
        .height(50)
        .bind_text(text)
        .font_size(32.0F)
        .text_align(theme::TextAlign::center)
        .text_vertical_align(text::TextVerticalAlign::center)
        .build();
```

代码能编过、跑起来也完全正确，但写完之后立刻暴露出四处真实的心智摩擦：

1. **静态与响应式割裂**：给 `Label` 设静态文案叫 `.text("...")`，换成一个 `Computed<std::string>` 就必须改口叫 `.bind_text(text)`；同时 `NodeBuilder` 上还有一个用于锚点引用的 `.bind(node_ref)` 和用于视觉属性的 `.bind(visual::path, sig)`，同一个动词 `bind` 承担了三种语义。
2. **IDE 补全把其他组件的方法全倒在 `Label` 脸上**：在 `ui.make<widget::Label>().` 后输入 `align`，补全列表同时弹出了 `.label_align(...)`（其实是 `Button` 专属）和 `.alignment(...)`（其实是 `Popover`/`AspectRatio`/`Image` 用的）。作者几乎下意识就点选了 `.label_align(theme::TextAlign::center)`，等到编译才被概念约束打回来。
3. **成对枚举分裂在两个命名空间**：水平对齐写 `theme::TextAlign::center`，紧挨着的垂直对齐却要写 `text::TextVerticalAlign::center`。
4. **同功能不同名**：同样是设置控件内文字水平对齐，`Label` 叫 `.text_align(...)`，`Button` 却叫 `.label_align(...)`（底层还是 `Button::set_label_align`）。

这类问题单看每一条都“能忍”，但在没有外部历史项目包袱的 `1.0.0-rc.1` 节点，放任不管就会成为整个 `1.x` 生命周期的永久认知税。

---

## 追查：全仓扫描挖出的历史债务

沿着这四条线索，我们在 `nandina/theme/`、`nandina/text/`、`nandina/widget/` 里做了一次公开 `enum class` 与 `NodeBuilder` 普查，果然挖出了更深层的历史重复：

### 1. 模块 DAG 迫使下层复制的三胞胎枚举

框架强制 11 模块单向无环依赖（`foundation → theme → text → scene → widget`）。早期 `TextAlign` 放在 `theme/visual_state.hpp`（因为 `TypeStyle` 和 `ButtonRecipe` 消费它），而后来加入的 `TextVerticalAlign`、`TextWrap`、`TextOverflow` 却放在了 `text/text_layout.hpp`。

直接后果是：`theme` 层的 `AlertRecipe` 和 `DialogRecipe` 不能向上引用 `text::TextOverflow`，被迫在 `theme/visual_state.hpp` 里各自复制了一套值完全相同（`{clip, ellipsis}`）的 `AlertDescriptionOverflow` 和 `DialogDescriptionOverflow`，`alert_dialog.cpp` 里甚至为此写了专门的 `to_dialog_overflow()` / `to_text_overflow()` 转换胶水；`text/text_layout.hpp` 又反过来 `using theme::TextAlign;` 做双别名。

全仓扫完还顺带发现了两处同构重复：
- `Tooltip::Placement {top, bottom, left, right}` 与 `widget::OverlayPlacement {top, right, bottom, left}` 完全重合，`tooltip.cpp` 里有 16 行纯枚举映射 `switch`；
- `Divider::Orientation {horizontal, vertical}` 与 `ButtonGroup` / `Flex` / `Resizable` 已复用的 `widget::LayoutAxis {horizontal, vertical}` 完全重合。

### 2. 为什么 C++20 `requires` 救不了单体 `NodeBuilder` 的补全污染

`nandina/widget/authoring.hpp` 原本把约 90 个方法全塞进单个 1,500 行的 `NodeBuilder<Node>` 类模板里，靠函数签名上的 `requires` 拦住不匹配的调用。但在真实 IDE（clangd / CLion / IntelliSense）里：
- 只要方法是**成员函数模板**（例如 `template<typename Alignment> alignment(Alignment)`、`template<typename Handler> on_click(Handler&&)`），在实参未知时语言服务器根本无法消去它，**必然对所有组件全部弹出**；
- 即使是非模板成员，不同语言服务器对 constrained member 的过滤也不一致，报错时还会吐出几十行 concept 失败堆栈。

靠注释或“让开发者记住哪个组件能调什么方法”是不现实的——**约束必须体现在类的实际继承拓扑上，而不是事后靠报错拦截**。

---

## 决策与落地

经过一轮围绕“长期架构洁净度 vs 向后兼容”的直接讨论，我们定下五条落地原则并分两批完成重构：

### 批 1：枚举单一归属收口（`77741453`）

- 将 `TextVerticalAlign`、`TextWrap`、`TextOverflow` 全部下沉至 `nandina::theme`（与 `theme::TextAlign` 并排），移除 `text::TextAlign` 重复别名，彻底删除 `theme::AlertDescriptionOverflow` 与 `theme::DialogDescriptionOverflow`（全框架文本样式/对齐/换行/溢出枚举 100% 统一在 `theme::` 下，零 DAG 违规，顺手清掉 `alert_dialog.cpp` 的转换胶水）。
- `Tooltip` 直接复用 `widget::OverlayPlacement`，删除 `Tooltip::Placement` 及映射 `switch`。
- `Divider` 直接复用 `widget::LayoutAxis`，删除 `Divider::Orientation`（与 `ButtonGroup` 保持一致）。

### 批 2：`NodeBuilder` CRTP 能力 Mixin 与 DSL 语义统一（`b7b550c8`）

- **CRTP 细粒度能力 Mixin + `OptionalMixin`**：按“正交功能”拆分出细粒度空基类 Mixin（零运行时开销），仅当 `Node` 满足对应 concept 时才经由 `OptionalMixin<Cond, Mixin, NodeBuilder<Node>, Node>` 继承。对 `NodeBuilder<Label>` 而言，`on_click` / `tone` / `treatment` / `indeterminate` / `ratio` / `placement` / `alignment` 在其类型层次中**根本不存在**，IDE 补全天然 100% 精准。
- **非独断与自动类型推导**：`ToneMixin` / `TreatmentMixin` / `PlacementMixin` / `AlignmentMixin` / `OrientationMixin` / `SelectionModeMixin` / `ValueMixin` 通过 `SetterArg<decltype(&Node::set_xxx)>` 直接推导目标枚举或值类型。`Button` 只看到 `ButtonTone`，`Badge` 只看到 `BadgeTone`，`Alert` 自动获得 `AlertTone`，未来新增任何组件无需修改 `authoring.hpp` 即可复用同名方法且互不冲突。
- **开放扩展点 `BuilderExtension<Derived, Node>`**：为极度专属的组件或未来 `NandinaExtension` / 用户自定义组件预留特化入口，不改框架源码即可挂接原生链式 DSL 方法。
- **同功能同名**：`Button::set_label_align` / `.label_align(...)` 统一为 `Button::set_text_align` / `.text_align(...)`，与 `Label` / `Text` 共享 `TextAlignMixin`。
- **响应式重载与动词正交**：移除 `NodeBuilder::bind_text` / `unbind_text`，`.text(...)` 及高频单值属性（`.disabled()` / `.checked()` / `.value()` / `.open()` / `.read_only()` / `.invalid()` / `.placeholder()` / `.ratio()` / `.tone()` / `.text_align()` 等）统一按左值引用 `ReactiveSourceFor<Source, T>` 重载支持静态值与 `Signal`/`Computed`（同时在编译期拦截临时右值悬垂）；锚点节点登记从 `.bind(ref)` 改名为 `.ref(ref)`（与 `ui.ref<T>()` 天然成对），让 `.bind(visual::path, sig)` 专职视觉属性响应式绑定。
- **负向编译期回归**：在 `tests/authoring_tests.cpp` 新增整组 `static_assert` 负向断言，机械锁定 `NodeBuilder<Label>` / `NodeBuilder<Button>` 等绝不泄露无关方法，防止未来回归。

改造后，开头那段示例自然收束成：

```cpp
auto label = ui.make<widget::Label>()
        .width(50)
        .height(50)
        .text(text)
        .font_size(32.0F)
        .text_align(theme::TextAlign::center)
        .text_vertical_align(theme::TextVerticalAlign::center)
        .build();
```

---

## 沉淀下来的人机协同设计经验

这次从 40 行真实示例代码出发、经由多轮讨论直接落成架构重构的过程，有五条值得长期复用的经验：

1. **真实写一遍“新手代码”，比读十遍头文件更能照出体验盲区**。内部开发和测试往往按既有惯性调用 API，很容易对 `.bind_text()`、`theme::TextAlign` 配 `text::TextVerticalAlign` 这类割裂视而不见；只有真正从零写示例、看 IDE 弹出的补全列表，心智负担才会立刻显形。
2. **辩证看待“破坏性改动”：区分“消灭分裂的好破坏”与“制造混乱的乱改”**。在 `1.0.0` 正式版前，留着历史双轨别名不是负责，而是把临时妥协固化成长期技术债；而像 `ui.row()` / `ui.column()`（容器结构简写）配 `ui.make<T>()`（叶子组件构造）这样职责正交的语法糖则值得保留。
3. **公共词汇表必须服从依赖 DAG，一次放对层**。一旦上层放了本应属于下层设计系统的枚举（如 `TextOverflow`），下层为了不破环只能复制粘贴枚举，进而衍生出双倍命名和转换胶水。发现同构重复枚举时，先看模块 DAG 往哪一层下沉才能让所有消费者自然共享。
4. **方法名不具有独断性：按能力抽象，而不是按当下某一个组件命名**。不要因为今天只有 `Button` 用就叫 `label_align`，明天新组件进来要么被迫沿用怪名字、要么再造一个同义词。把能力抽象成非独断的 concept + Mixin，新组件只要实现对应 setter 就能自动接入同一套语言。
5. **把“不该看到的方法”交给类型系统消去，并写进负向 `static_assert`**。面向开发者的 C++ DSL 不仅要追求“写对能编过、写错编不过”，更要追求“IDE 补全只出现当前对象真的能做的事”。用 CRTP 条件继承 + 负向概念测试，既零运行时成本，又能长期守住补全洁净度。
