# 布局收敛与文本测量

> 本文定形「一次布局周期必须收敛」这条契约，以及与之相关的文本测量规则。
> 起因是一次实测：`showcase` 的 Label 页面在稳态下每帧重跑一次全量布局，
> 把全部文本重新整形一遍，实测 80.4 ms/帧（12.4 fps），而同规模的 Home 页面是 7.4 ms、稳态 0 次布局。
> 本文区分「已实测的事实」「已实现的修复」「未覆盖的缺口」和「开放项」；
> 只有标注为已实现的部分才代表代码现状。

## 1. 问题的实测证据

环境：Wayland + raylib/OpenGL，窗口 1200×800（合成器实际给到 1269×1386）。
测量方式：真窗口跑 690 帧，丢弃前 90 帧预热，取稳态 600 帧。
探测程序不在版本管理内（`playground/bench/label_bench.cpp`，`playground/` 被忽略）。

| 页面 | 帧时间均值 | 每帧布局次数 | 布局耗时 | 绘制+其他 |
| --- | --- | --- | --- | --- |
| Label（修复前） | 80.4 ms（12.4 fps） | 1.00 | 71.3 ms | ~9 ms |
| Label（修复后） | 2.5 ms | 0.00 | 0.002 ms | ~2.5 ms |
| Home（修复前/后） | 7.4 ms / 0.6 ms | 0.00 | 0.007 ms | — |

同一帧内连续调用 `NanSceneTree::layout_root()`（中间没有任何外部输入）：

```
修复前  Label: 1, 1, 1     ← 布局自己把树重新标脏，永不收敛
修复后  Label: 0, 0, 0
```

修复前，一次布局跑完后仍有 13 个节点 `layout_dirty()`，构成
`RouterOutlet → ScrollView → Padding → Column → … → Column` 的祖先链，
且这些节点的 `size() == measured_size()`。也就是说：**布局周期内发生过尺寸写入，
但在周期结束时两边数值已经一致** —— 脏标记是布局自己留下的，不是外部改动留下的。

## 2. 根因：measure 与 arrange 对同一个子项给出不同尺寸

`NanNode2D::mark_dirty()` 在标到 layout 相关脏位时，会**沿 `parent()` 链把所有祖先一起标脏**
（`scene/node2d.cpp`）。而 `NanControl::layout_to()` 是**先清自己的脏标记，再执行 `on_layout()`**：

```cpp
auto NanControl::layout_to(foundation::NanRect rect) -> void {
    clear_dirty(layout_dirty_flags);   // 先清
    set_position(rect.get_top_left());
    set_size(rect.get_size());
    on_layout();                       // 子节点在这里通过 set_size() 反标父级与全部祖先
    clear_dirty(DirtyFlags::paint);
}
```

于是只要某个子项在父级清完标记**之后**再写一次尺寸，祖先链就会带着脏标记结束本帧，
下一帧继续全量布局，而每个文本节点都会在这一次布局里真的走一遍 HarfBuzz。
三个独立的尺寸不一致各自都能触发这个循环：

| 机制 | 现象 | 位置 |
| --- | --- | --- |
| **A. `Text` 写入整形结果的原始尺寸** | 紧约束下落 `wrap` 时，`size_` 记录的是最长行的内容宽度、`measured_size_` 记录的是约束后的可用宽度；arrange 再把 `size_` 写回可用宽度 | `widget/primitives/text.cpp` `update_metrics` |
| **B. `ScrollView` 两个阶段用不同的跨轴契约** | `on_measure` 只给上界（`min = 0`），`on_layout` 给紧约束（`min = max = width()`）。内容里带 `max_width` 的节点因此在「自己的上限生效」与「被父级 min 拉宽」之间每个周期跳变 | `widget/scroll_view.cpp` |
| **C. `stretch` 越过子项自己声明的交叉轴尺寸** | `stretched_extent()` 对 `stretch` 直接返回 `available_cross`，把子项的 `percent`/固定宽度丢掉；arrange 宽度与 measure 宽度不一致 | `widget/layout.cpp` `layout_linear_items` / `Wrap` |
| **D. 亚像素浮点噪声被当成几何变化** | measure 与 arrange 用不同运算顺序算同一个尺寸，实测差 1.5e-5（`153.599991` ↔ `153.600006`）；按精确相等判断时每一次翻转都标脏 | `scene/control.cpp` `set_size` |

A 与同层既有写法不一致，这是它最直接的证据：

```cpp
// primitives/editable_text.cpp —— 先收敛再写入
const auto measured = text_.measure_layout(constraints);
set_size(measured);
return measured;

// text_field.cpp —— 同上
const auto measured = constraints.constrain(foundation::NanSize(natural_width, height_));
set_size(measured);
return measured;
```

即：**节点尺寸必须等于本次 measure 契约报告的值**。`Text` 原本是这条约定的例外。

C 与 CSS / Godot 的既有语义相反：被 stretch 的子项仍受自己 `max-width`/`width` 的约束，
子项显式声明的尺寸优先于父级的"填满"意图。项目内的证据是 showcase 自己：
Label 页的 "Wrapping" 一节标注 `Assigned width: 68% of the content column`，而在修复前
那一段的百分比**完全不生效**（被 stretch 拉满），是一处静默失效。

## 3. 归属层结论

| 事实 | 归属 | 含义 |
| --- | --- | --- |
| 「测量结果必须收敛到本次约束内再写入节点尺寸」是 measure 契约 | `scene::NanControl` + 各图元的 `on_measure` | `Text` 按同层 `EditableText` / `TextField` 的既有写法对齐，不新增机制 |
| 「同一容器/滚动容器在 measure 与 arrange 必须使用同一份跨轴契约」 | 各容器自己的两个阶段 | `ScrollView` 的两处必须同源；容器不得在 arrange 阶段改变 measure 已经确定的宽 |
| 「子项显式声明的交叉轴尺寸优先于父级 stretch」 | `widget::layout` 的线性排列 | 只认 `LogicalLength` / `PercentLength`；`fill` 由父级分配、`content` 由内容决定，两者保持原语义 |
| 「亚像素差异不算几何变化」 | `scene::NanControl::set_size` | 阈值只影响是否标脏，不影响尺寸取值 |
| 「相同排版输入不重复整形」 | `widget::primitives::Text::update_metrics` 按**完整排版输入**记忆化（不是后端装饰器） | 已实施，见 [整形成本 §5.1](text_shaping_cost.md)。键含文本与所有影响排版的样式字段，命中即输入相同，因此没有「忘了失效」这一类错误；颜色与后端对象不在键里，后者由 `resolve_font()`/`set_text_pipeline()` 显式清缓存 |

不引入第二套几何：本文不改 `measured_size_` 与 `size_` 的字段含义，也不新增布局阶段。

## 4. 契约

### 4.1 测量收敛（图元侧）

1. `on_measure(constraints)` 的返回值必须已经落在 `constraints` 内；写入自身尺寸时使用**同一个值**。
2. 原始内容尺寸（例如文本未换行时的行宽）只能作为查询结果暴露
   （`Text::measured_text_width()` / `layout_result()`），不得写入节点尺寸。
3. 测量不得有绘制副作用，也不得依赖上一次测量的残留。
4. 小于 `scene::layout_size_epsilon`（1e-3 逻辑像素）的尺寸差异按「没有变化」处理：
   尺寸值照常精确更新，但不得据此标脏祖先链。

### 4.2 周期收敛（容器与场景树侧）

1. `layout_root(viewport)` 返回后，凡是在本次调用中被 `layout_to()` 摆放、且其 `size()`
   仍等于该次摆放所指派的尺寸的节点，必须不再处于 `layout_dirty()`。
2. 从构造期遗留的 loose 状态落到真实视口时，允许有限轮收敛（实测 ≤ 2 轮）；
   此后**连续多次**相同参数的 `layout_root()` 必须返回 `0`。
3. 外部改动（setter、响应式赋值、树改动）仍然照常向上失效，不受本条影响 ——
   本条只回收「布局周期自己制造的」脏标记。
4. 若某个节点在周期内被摆放后尺寸又真的变了（超过 §4.1.4 的阈值），它保持脏，
   下一次调用继续布局；这就是需要第二次布局时的唯一合法出口。
5. 容器不得在 arrange 阶段给子项一个与 measure 阶段不同的**交叉轴**尺寸；
   两个阶段必须由同一份基准推出。

## 5. 诊断

- 收敛失败时不允许静默：`layout_root()` 的返回值本身就是「跑了几轮」的可观察量，
  连续多帧非 0 即为缺陷。测试直接断言这个量，不依赖计时。
- 图元测得的尺寸与报告尺寸不一致时，属于 §4.1 违约，应在图元层修，不要在场景树层兜。
- 不引入「布局最大轮数」之类的静默截断：宁可继续布局，也不要悄悄交付残缺几何。

## 6. 已验证的故障注入与未覆盖的缺口

`tests/layout_convergence_tests.cpp`（suite `unit`）逐条钉住上面的机制。
注入方式与结果（"改坏哪一行会红"）：

| 注入 | 结果 |
| --- | --- |
| 把 `Text::update_metrics` 还原成 `set_size(layout_.size)` | 6 个用例中 5 个失败 |
| 把 `layout_linear_items` 的 stretch 判断还原成"只看 alignment" | 6 个用例中 4 个失败 |
| 把 `set_size` 的亚像素阈值还原成 `> 0.0F` | 亚像素用例失败 |
| 把 `ScrollView::on_measure` 还原成只给上界 | `layout_convergence_tests`「a scroll view measures its content on its own width」失败 |

最后一条原先**复现不出来**（缺口）：旧的最小场景里 ScrollView 自己没有宽度，父级给它的
上界恰好等于 arrange 会用的宽度，两种写法得到的几何相同。现已补上能复现的用例 ——
关键是让宽度**只来自 arrange**（控件没有 width 规格）而父级这次 measure 给的上界更大
（1205 vs 288，即侧边栏 `Expanded(ScrollView)` 的形态）；此时旧写法会让内容量到 1205，
而它随后会被摆到 288。还原该契约后这条用例失败，保留则通过。

真窗口基线的历史数据（供对照）：还原后 68.8 ms/帧、`passes_per_frame=1.000`；
保留则 0.002 ms、0.000。

## 7. 开放项

1. **`max_width` / `max_height` 优先于父级紧约束（已于 2026-11-26 收口，见 §11）。** 原 `constrained_axis()`
   先取 `minimum = max(parent_min, own_min)`，导致父级紧约束压过子项显式 `max_width` / `max_height`；
   现已按 CSS / Godot 语义定案并落地：子项自身 `min` 仍优先于自身 `max`，而子项有限 `max` 封顶父级传入的
   `parent_min`，各排列/包裹容器在 arrange 阶段保持与 measure 一致的封顶尺寸并一轮收敛。
2. **浮点噪声的根因没有消除。** 阈值只是让它不再引发无限重排；measure 与 arrange
   为什么会对同一个量算出 1.5e-5 的差异，尚未定位到具体算式。
3. **整形本身很贵：约 2 µs/字符。** 实测（`playground/bench/label_bench.cpp` 的整形探针，
   确定性输入、强制缓存失配）：

   | 文本长度 | `clip` | `wrap` |
   | --- | --- | --- |
   | 8 | 13.3 µs | 12.9 µs |
   | 32 | 37.3 µs | 37.1 µs |
   | 96 | 142.2 µs | 142.0 µs |
   | 200 | 413.6 µs | 792.6 µs |

   固定开销约 13 µs，之后近似线性。这解释了为什么一次完整布局仍要约 65 ms
   （66 个标签 × 每个被测量 2~3 次）：**布局频率已经被消除，单次布局的成本还没有。**

   本轮**试过并否决**了「整形结果缓存」：按完整排版输入做键、带 LRU 上限的装饰器实测
   命中率极低（600 次强制重排里 hits=3333 / misses=71433），原因是同一个节点在 measure 与
   arrange 拿到的紧约束高度不同、键几乎不可能重复；而失配路径要多付约 750 µs
   （键串拷贝 + 结果复制 + LRU 扫描），整体是**负收益**。下一步应在 `HarfBuzzTextLayoutBackend`
   内部找那 2 µs/字符的来源（候选：逐码点 `FT_Get_Char_Index` 的字体选择扫描、
   整段 bidi、按行重复整形），而不是在外面套缓存。

## 8. 与 D6 的关系

[D6 §9](authoring_dsl_and_content_measurement.md#9-核心前置有限宽度下文本内容自然长高) 已经列出目标契约
（「measure 可重复、无绘制副作用」「整形布局缓存只在会改变行断点/字形度量的输入改变时失效」，
「measure 与 arrange 使用同一份确定的尺寸/约束」）。本文是它的一条实施前置：
先把「一次周期必须收敛」落地并加门禁，再谈两阶段 width-for-height 与 `Section` 组合语法。
本文不改变 D6 的待审阅状态。

## 9. 未纳入本次

- 局部重绘 / 脏矩形（Slint `DirtyRegion` 形状）：本文只保证布局收敛，绘制仍是全量遍历。
- 绘制遍历的 z 序缓存与裁剪剔除：见 跨平台后端探测（已归档于 git 历史） 的记录。
- 无序绘制列表与后端无关的批处理：属于渲染后端迁移的独立工作线。
- 两阶段 width-for-height 协议：D6 定案后再定形。

## 10. 2026-11-13 Flex 测量内的主轴分配（修复）

维护者在 Collapsible showcase 页发现两个宽度的布局缺陷：`收起与展开` 右侧 `set_open(true)`
实例的内容按钮画到 example Card 之外；`Signal 与禁用` 中用户展开后内容被截断。根因不在
Collapsible：`Flex`/`Row`/`Column` 的 `on_measure()` 把容器的**完整主轴尺寸**交给每个子项，
而 arrange 阶段 `layout_linear_items()` 才按 `layout_flex_policy()` 把主轴空间分给 `Expanded`
等 flex 子项。于是换行文本在 measure 时按「整行宽度」算出一行，arrange 时却拿到半行宽度换
成两行；容器高度少算一行，内容越出自身与父 Card，运行时展开同样无法撑开。

修复：把线性容器的 measure 收敛到与 arrange 相同的分配规则（`layout.cpp` 的
`measure_linear_container()`）：

- 先按原约束测量一遍得到自然尺寸与 flex policy；有限主轴空间减去 gap 后用
  `distribute_linear()` 计算每个 flex 子项的目标主轴尺寸；
- flex 子项用「主轴紧约束、交叉轴保持原约束」再测一次，换行/内容高度按最终宽度计入；
- 非 flex 子项与无限主轴（居中/内容包络）保持原测量路径，不改变既有语义；
- `Flex`、`Row`、`Column` 共用该入口，避免三套 measure 漂移。

回归：`[layout][flex][wrap]` 用两个 `Expanded` 包裹换行 Label，断言 Row 高度
≥ 文本在最终子宽度下的测量高度；红先时（临时移除此修复）该断言失败，恢复后
`layout-convergence` 75 断言/10 用例全过。`[collapsible][showcase][layout]` 在 900/1200
宽度检查展开内容底边不超过 Collapsible 底边，并在运行时 toggle 后复检；禁用实例的
`toggle()` 必须是无操作且不请求布局。

视觉影响：Linux `collapsible` 页 CPU/SDF 两条基线因内容不再越界、下方 section 下移而变化
（其余 12 条基线 0 差异）；Windows 同页基线同步重采。候选图需维护者审阅后批准，审批记录见
[视觉回归](visual_regression.md)。

## 11. 2026-11-26 子项 `max_width` / `max_height` 优先于父级紧约束（修复 §7.1）

根因：`NanControl` 的 `constrained_axis()` 原先先将 `parent_min` 合入 `minimum`，再用 `minimum` 抬高
`maximum`，且 `measure_layout_with_basis()` 末尾用原始 `constraints.constrain(measured)` 再次把测量结果
拉回 `parent_min`；同时 `Column`/`Row`/`Flex`/`Wrap` 的 `stretch` 与单子项全槽容器（`Expanded`、`Stack`、
`RouterOutlet` 等）在 arrange 阶段未按子项 `max` 封顶，导致 `.max_width(chrome.content_max)` 在紧父容器内静默失效。

修复：

- **优先级定案（CSS / Godot 对齐）**：同一控件自身冲突时 `own_min` 优先于 `own_max`
  （`resolved_own_max = max(resolved_own_min, raw_own_max)`）；对父级传入的最小约束，有限的
  `resolved_own_max` 先封顶 `capped_parent_min = min(parent_min, resolved_own_max)`，再合并到
  `effective` 与最终 `parent_bounds.constrain(measured)`，使紧父容器不会将子项拉宽/拉高越过其 `max`。
- **Measure 与 Arrange 同源收敛**：`Column`/`Row`/`Flex`/`Wrap` 的交叉轴 `stretch` 与主轴 flex 分配
  同步纳入子项自身 `min/max` 规格；`Expanded`、`FlexItem`、`Stack`、`PointerArea`、`IfRegion`、
  `FocusScope`、`RouterOutlet`、`Resizable`、`AspectRatio`、`NanControl` 默认单子项与 `NanSceneTree`
  根布局均按 `measure_layout(tight(slot))` 返回的收敛尺寸落位，保证稳态 `layout_root() == 0`。
- **回归**：`[layout][convergence][stretch]` 与 `[layout][convergence][max-bounds]`（红先失败确认后转绿）
  锁住 `ScrollView > Padding > Column.max_width(200)`、`Column(stretch)` 像素/百分比上限、自身 `min > max`
  优先级、`Row` 内带上限 `Expanded` 余量重分配及 `Stack` 内子项上限收敛。
- **视觉影响**：裸页 1200×800 probe（无侧栏时内容区可用宽 1136 px > `chrome.content_max` 960 px）下，
  声明了 `.max_width(chrome.content_max)` 的 showcase 页面（`label`、`typography`、`table`、
  `collapsible`、`surface`）内容列宽度按预期收口到 960 px（`anchors`、`home` 保持 0 像素差异）；
  Linux 10 条受影响 CPU+SDF 基线已于 2026-11-26 经维护者实机窗口核验后重采批准，Windows 14 条基线保持未动待 Windows 重采。

## 12. 2026-12-13 排列容器的尺寸与占位修复

- `NanControl` 遵循 `NanLayoutConstraints::constrain` 的上界规则。父级传入的
  `NaN`、`-inf` 和 `+inf` 均表示无界，百分比回退到内容测量，控件自身的有限上限仍生效。
- `Row`、`Column` 和 `Flex` 在测量时纳入 `LayoutFlexPolicy::limits`，包括没有伸缩权重的项。
  策略中的非有限上界按无界处理。纵向分配高度时保留显式宽度。
  第二遍测量已分完可用主轴空间且各项仍满足排列时的上下限时，排列直接使用分配结果。
  例如宽 400 的行内，两个等权子项的基准分别为内容宽 100 和固定 0，各得 150 余量，
  最终宽度为 250 和 150。槽位或百分比上限改变时，按最终内尺寸重新分配，
  后续项的位置跟随实际分配宽度。
- 线性布局主轴总量、余量和位置以及 `Wrap` 行内长度与位置用双精度累加，几何输出仍为
  `float`。十个宽 25.6 的项在宽 256 时恰好一行，宽 255.99 时换行。
- `Grid` 的自然宽度按最宽单元格乘列数再加列间距计算。没有可见项时自然尺寸为零。
  列宽确定后按等宽槽位测量，遵守子项宽度上限与 FlexItem 的尺寸限制。
  行高取同行在最终列宽下的最大测量高度。子项百分比高度沿用
  测量时的高度上界。`stretch` 只拉伸未显式指定固定或百分比高度的项，仍遵守高度上限。
- `Padding`、`Center`、`Expanded`、`FlexItem` 和 `ScrollView` 只测量和摆放当前可见且仍属
  自己的槽位子项。空槽保留容器自身的约束和内边距。滚动范围见[溢出与裁剪契约](overflow_and_clip.md)。

回归用例位于 `tests/layout_convergence_tests.cpp`，使用 `[layout][regression]` 筛选。
