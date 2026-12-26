# Sheet

`Sheet`（贴边模态抽屉 / Drawer）用于在不离开当前页面的前提下，从视口上、右、下、左任一边缘停靠展开模态面板——适合承载属性检查器、详情编辑侧栏、筛选抽屉或二级导航面板。它与 [`Dialog`](dialog.md) 共用统一浮层设施与 `DialogRecipe`，默认以直角贴齐视口边缘，并自动处理遮罩、输入阻断、焦点循环与关闭后焦点恢复。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/sheet_dark.png">
  <img alt="Sheet 组件外观预览" src="images/sheet_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/sheet.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Sheet>(title = {}, content = nullptr)` / `ui.make<widget::Sheet>(side, title = {}, content = nullptr)` |
| 直接工厂 | `widget::Sheet::create(side = right, theme)` / `widget::Sheet::create(title, side = right, theme)` |
| 语义角色 | 面板暴露 `semantics::Role::dialog` |
| 主题配方 | 复用 `theme::DialogRecipe` / `theme::DialogRecipeRule` / `theme::ResolvedDialogStyle`（默认 `panel.radius = 0.0F`） |

---

## 何时使用

| 场景 | 建议 |
| --- | --- |
| 从视口右侧/左侧/顶部/底部滑出的详情检查器、筛选器、编辑抽屉或导航面板 | **本组件**（`Sheet`） |
| 居中聚焦的简短决策弹窗或小型模态表单 | 改用 [`Dialog`](dialog.md) |
| 禁止外部关闭、必须点击按钮表态的高风险确认 | 改用 [`AlertDialog`](alert_dialog.md) |
| 锚定在某个触发控件旁的非模态浮层 | 改用 [`Popover`](popover.md) |
| 页面内常驻的可拖拽双栏分屏面板 | 改用 [`Resizable`](resizable.md) |

---

## 快速开始

### 声明式写法（推荐）

`ui.make<widget::Sheet>(...)` 自动注入当前主题与窗口级 `OverlayHost`：

```cpp
#include <nandina/widget/button.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/sheet.hpp>

auto sheet = ui.make<widget::Sheet>(widget::SheetSide::right, "条目详情")
                 .configure([](widget::Sheet& s) {
                     s.set_description("查看并编辑当前选中条目的属性。");
                     s.set_extent(420.0F);
                 })
                 .build();

sheet->set_content(ui.make<widget::Label>("主体属性表单区域").build());

const std::weak_ptr<widget::Sheet> weak_sheet = sheet;
sheet->set_footer(
    ui.row(
          ui.make<widget::Button>("关闭")
              .treatment(theme::ButtonTreatment::outlined)
              .on_click([weak_sheet] {
                  if (auto current = weak_sheet.lock()) {
                      current->close();
                  }
              }),
          ui.make<widget::Button>("保存")
              .tone(theme::ButtonTone::primary)
              .on_click([weak_sheet] {
                  // 保存修改
                  if (auto current = weak_sheet.lock()) {
                      current->close();
                  }
              })
    )
        .gap(8.0F)
        .build()
);

auto open_btn = ui.make<widget::Button>("打开检查器")
                    .on_click([sheet] { sheet->open(); });
```

### 直接构造写法

```cpp
auto sheet = widget::Sheet::create("筛选条件", widget::SheetSide::left);
sheet->set_extent(320.0F);
sheet->set_content(widget::Label::create("筛选面板内容"));
sheet->open();
```

---

## 常见用法

### 四个停靠边缘与主轴厚度

`SheetSide` 支持 `right`（默认）、`left`、`top`、`bottom` 四个边缘。左右抽屉铺满视口高度并控制宽度，上下抽屉铺满视口宽度并控制高度（不显式设置 `set_extent` 时上下抽屉按三槽位自然总高自适应）：

```cpp
// 底部操作抽屉：未调用 set_extent，按内容自然高度贴底展开
auto bottom_sheet = ui.make<widget::Sheet>(widget::SheetSide::bottom, "批量操作").build();
bottom_sheet->set_description("已选择 12 项记录，请选择要执行的批处理动作。");
bottom_sheet->set_content(
    ui.row(
          ui.make<widget::Button>("导出 CSV").treatment(theme::ButtonTreatment::outlined),
          ui.make<widget::Button>("归档所选").tone(theme::ButtonTone::primary)
    )
        .gap(8.0F)
        .build()
);
```

### 响应式开关与多播关闭事件

`Sheet` 同时提供 `set_open(bool)`（对应构建器 `.open(bool)`）与多播事件 `closed()`（以及单回调便捷入口 `set_on_close(...)`），便于与响应式状态双向同步：

```cpp
auto& drawer_open = ui.signal<bool>(false);
auto sheet = ui.make<widget::Sheet>(widget::SheetSide::right, "外观设置")
                 .open(drawer_open.get())
                 .build();

ui.bind(sheet, &widget::Sheet::set_open, drawer_open);
ui.connect(sheet->closed(), [&drawer_open] {
    if (drawer_open.peek()) {
        drawer_open.set(false);
    }
});
```

### 长表单主体与贴底操作栏

在左右停靠模式中，面板高度铺满视口：`header` 固定置顶、`footer` 固定贴底，`content` 槽位自动分配中间剩余可用高度。将 `ScrollView` 放入 `content` 槽位即可实现“头部与底部操作栏固定、中间表单独立滚动”的典型桌面检查器布局：

```cpp
sheet->set_content(
    ui.scroll_view(
          ui.column(
                ui.make<widget::Label>("常规设置"),
                ui.make<widget::TextField>("", "配置名称").width(widget::authoring::fill)
                // 更多表单字段...
          )
              .gap(12.0F)
    )
        .width(widget::authoring::fill)
        .height(widget::authoring::fill)
        .build()
);
```

---

## 停靠方向与尺寸规则

`enum class SheetSide { top, right, bottom, left }`（默认 `SheetSide::right`）：

| 停靠方向 | 停靠原点 | 交叉轴（铺满视口） | 主轴（抽屉厚度） |
| --- | --- | --- | --- |
| `SheetSide::right` | `(max(0, W - panel_w), 0)` | 高度 = 视口高度 `H` | 宽度 = `min(extent(), W)`（默认 `360.0F` 逻辑 px） |
| `SheetSide::left` | `(0, 0)` | 高度 = 视口高度 `H` | 宽度 = `min(extent(), W)`（默认 `360.0F` 逻辑 px） |
| `SheetSide::top` | `(0, 0)` | 宽度 = 视口宽度 `W` | 高度 = 显式 `set_extent(h)`，或未设时取三槽位自然总高（夹取到 `[min_height, H]`） |
| `SheetSide::bottom` | `(0, max(0, H - panel_h))` | 宽度 = 视口宽度 `W` | 高度 = 显式 `set_extent(h)`，或未设时取三槽位自然总高（夹取到 `[min_height, H]`） |

---

## 结构与槽位

`Sheet` 内部同样由 `DismissLayer` → `FocusScope` → `SheetPanel` 三层构成。面板包含 `header` / `content` / `footer` 三个固定语义槽位，均缺省为空且不占高度：

```text
SheetPanel (padding_x / padding_y)
 ├─ header   ← 内置 title（单行省略）+ description（最多 4 行自动折行，间距 4 px）
 │             或 set_header() 自定义控件（两者互斥，后设置者生效）
 ├─ [gap]
 ├─ content  ← 占据 header 与贴底 footer 之间的剩余可用高度
 ├─ [gap]
 └─ footer   ← 贴齐面板底部内边距（不低于 content 底部）
```

**槽位节点校验规则**：传入 `set_header` / `set_content` / `set_footer` 的节点必须非空（`std::invalid_argument`）、不可包含所属 `Sheet` 或 `SheetPanel`（防止自引用/祖先环，`std::invalid_argument`）、不可重复挂入本 `Sheet` 其他槽位（`std::invalid_argument`），且尚未挂载到其他父节点（`std::logic_error`）。将同一节点再次设置到同一槽位为安全 no-op。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式入口（默认右侧） | `ui.make<widget::Sheet>(std::string title = {}, std::shared_ptr<scene::NanControl> content = nullptr)` | 默认 `SheetSide::right`，自动注入 `ui.theme()` 与窗口 `OverlayHost` |
| 声明式入口（指定边缘） | `ui.make<widget::Sheet>(SheetSide side, std::string title = {}, std::shared_ptr<scene::NanControl> content = nullptr)` | 指定停靠方向；非法枚举值抛 `std::invalid_argument` |
| 静态工厂 | `Sheet::create(SheetSide side = SheetSide::right, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Sheet>` |
| 静态工厂（带标题） | `Sheet::create(std::string title, SheetSide side = SheetSide::right, theme::NanTheme theme = theme::default_theme())` | 返回 `std::shared_ptr<Sheet>` |

### 构建器链式方法（`NodeBuilder<Sheet>`）

> 除下表与通用 `NanControl` 方法外，`set_side`、`set_extent`、`set_title`、`set_description`、`set_header`、`set_content`、`set_footer`、`set_dismissible`、`set_override` 请通过 `.configure([](widget::Sheet& s) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.open(value)` | `bool` | 调用 `set_open(value)` |
| `.on_close(handler)` | `std::function<void()>` | 安装作用域守卫的关闭回调（`set_on_close`） |

### 实例方法参考

#### 停靠方向与主轴厚度

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_side(SheetSide side)` / `side() const noexcept` | `void` / `SheetSide` | 切换或查询停靠边缘（默认 `right`）；非法枚举值抛 `std::invalid_argument` |
| `set_extent(float extent)` | `void` | 显式设置主轴厚度（`left`/`right` 为宽，`top`/`bottom` 为高）；非有限或 `<= 0` 抛 `std::invalid_argument` |
| `clear_extent() noexcept` | `void` | 清除显式厚度，恢复默认策略（`left`/`right` 回退到配方 `panel_width`，`top`/`bottom` 恢复自然内容高度） |
| `has_explicit_extent() const noexcept` | `bool` | 查询是否设置了显式 `extent` |
| `extent() const` | `float` | 返回显式厚度，或未设置时 `DialogRecipe::metrics.panel_width` 的配置回退值；`top`/`bottom` 清除显式值后的实际自然高度以布局结果为准 |

#### 标题、说明与命名槽位

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_title(std::string title)` / `title() const noexcept` | `void` / `std::string_view` | 内置头部标题（单行 `ellipsis`、`TypographyRole::subtitle`）；与 `set_header()` 互斥 |
| `set_description(std::string description)` / `description() const noexcept` | `void` / `std::string_view` | 内置头部说明（自动折行、`clip`、最多 4 行、`TypographyRole::label`）；与 `set_header()` 互斥 |
| `set_header(std::shared_ptr<scene::NanControl>)` / `header() const` | `Sheet&` / `scene::NanControl*` | 设置自定义头部控件或查询当前生效头部节点（优先自定义，其次内置标题/说明） |
| `set_content(std::shared_ptr<scene::NanControl>)` / `content() const` | `Sheet&` / `scene::NanControl*` | 设置或查询主体内容槽位 |
| `set_footer(std::shared_ptr<scene::NanControl>)` / `footer() const` | `Sheet&` / `scene::NanControl*` | 设置或查询底部操作区槽位 |

#### 打开、关闭与事件

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `open()` / `close()` / `set_open(bool)` / `is_open() const noexcept` | `void` / `void` / `void` / `bool` | 开关抽屉与查询打开状态；`close()` 启动淡出，淡出期间 `is_open()` 为 `false` 但面板保持挂载直至动画结束 |
| `set_dismissible(bool) noexcept` / `dismissible() const noexcept` | `void` / `bool` | 默认 `true`（允许点击遮罩或按 `Escape` 关闭）；`false` 时吞掉输入且不关闭 |
| `set_on_close(std::function<void()> callback)` | `void` | 淡出完成、面板卸载且焦点恢复后触发；允许在回调内释放最后一个 `shared_ptr<Sheet>` |
| `closed() const noexcept` | `const reactive::Event<>&` | 关闭完成的多播事件（推荐配合 `ui.connect(...)` 订阅） |

#### 主题、样式与文本管线

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_override(theme::DialogRecipeRule rule)` | `void` | 实例级覆盖规则；可覆写默认 `0.0F` 的面板圆角、内边距、遮罩色等 |
| `set_theme(theme::NanTheme theme)` / `theme_ref() const` | `void` / `const theme::NanTheme&` | 整份主题快照覆盖 |
| `resolved_style() const` | `theme::ResolvedDialogStyle` | 解析后的样式（先将基础 `panel.radius` 归零，再叠加 `override_`，最后应用显式 `extent_`） |
| `set_text_pipeline(text::TextPipeline)` / `apply_default_text_pipeline(...)` / `apply_font_context(...)` | `void` | 设置或注入内置标题与说明的文本管线和字体上下文 |
| `z_index_hint() const` | `int` | 树内回退打开期间返回 `1`，其余情况返回 `0` |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| 下层页面输入 | 打开期间托管于 `OverlayLevel::modal`（`block_below = true`），阻断其下全部指针、滚轮与键盘输入 |
| 点击遮罩 / 按 `Escape` | `dismissible() == true` 时关闭抽屉；`false` 时吞掉事件且不关闭 |
| `Tab` / `Shift+Tab` | 由 `FocusScope` 限制在抽屉内循环聚焦；无可聚焦子项时由 `FocusScope` 自身兜底以保证 `Escape` 可达 |
| 焦点恢复 | 关闭卸载后恢复本次打开前的焦点节点；`Sheet` 离树（`on_exit_tree()`）时清空恢复目标并立即卸载浮层 |
| 嵌套浮层 | 抽屉内打开 [`Select`](select.md)、[`DropdownMenu`](dropdown_menu.md) 等子浮层时，自动抬升至模态遮罩之上正常操作 |
| 无窗口回退 | 无 `OverlayHost` 的单元测试或离屏渲染树自动回退为树内模态，行为与浮层托管一致 |

---

## 无障碍语义

| 节点 | `role` | 说明 |
| --- | --- | --- |
| 内部面板（`SheetPanel`） | `semantics::Role::dialog` | `label` 取当前 `title()`，边界即抽屉面板边界 |
| 槽位内的子控件 | 保留各自原有角色 | 按钮、输入框、列表等保留独立语义与动作 |
| 页面中的 `Sheet` 锚点节点 | 无独立对话框角色 | 浮层承载时不可见、零尺寸，不占父容器 `gap` |

---

## 主题、配方与实例级定制

`Sheet` 复用 `DialogRecipe` 与 `DialogRecipeRule`（完整字段与默认值见 [`Dialog` 主题与配方](dialog.md#主题配方与实例级定制)），仅有一处面向贴边形态的默认差异：

- **默认圆角为 `0.0F`**：`Sheet::resolved_style()` 先将基础配方解析出的 `panel.radius` 置为 `0.0F`（直角贴齐视口边缘），随后再应用 `set_override(DialogRecipeRule)`；若希望抽屉带有微圆角，在 `DialogRecipeRule::panel_radius` 中显式指定即可。
- **宽度优先级**：显式 `set_extent(...)` 覆盖 `DialogRecipeRule::metrics_panel_width` 与主题默认值；调用 `clear_extent()` 后恢复配方继承。

```cpp
sheet->set_override(theme::DialogRecipeRule {
    .panel_radius = theme::ThemeScalar::literal(8.0F),
    .metrics_padding_x = theme::ThemeScalar::literal(20.0F),
    .metrics_gap = theme::ThemeScalar::literal(16.0F),
});
```

---

## 最佳实践与常见陷阱

- **将 `Sheet` 锚点放入当前页面场景树**：与 `Dialog` 相同，未挂载的 `Sheet` 无法通过 `on_process` 推进淡入淡出和触发 `closed()`。
- **槽位回调中避免强捕获自身**：`footer` / `content` 里的关闭按钮请捕获 `std::weak_ptr<Sheet>`，防止循环引用。
- **不要把 `set_title`/`set_description` 与 `set_header` 混用期待叠加**：内置标题/说明与自定义 `set_header` 互斥，后调用者会移除前者的可见节点；如需同时显示图标和标题描述，请统一放进自定义 `set_header(...)`。
- **内容较长时在 `content` 内嵌 `ScrollView`**：`Sheet` 面板本身不提供滚动条；左右抽屉将剩余高度分配给 `content`，搭配 `ScrollView` 即可固定头尾并滚动中间区域。

---

## 相关组件

- [`Dialog`](dialog.md) —— 视口居中的模态对话框，共享 `DialogRecipe` 与三槽位结构
- [`AlertDialog`](alert_dialog.md) —— 不可外部关闭的断言式确认框
- [`Popover`](popover.md) —— 锚定在触发控件旁的非模态浮层
- [`Resizable`](resizable.md) —— 页面内常驻的可拖拽分栏容器

---

## 已知边界

- 淡入淡出使用统一的透明度过渡（`motion.long_duration`），当前 v1 不含侧向位移动画与拖拽边缘手势关闭。
- 不支持运行时手动拖拽抽屉边缘调整宽度/高度。
- `SheetPanel` 不内置滚动条，超长内容需由调用方在 `content` 槽位内包裹 `ScrollView`。
