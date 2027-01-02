# 高频操作速查（Quick Recipes）

面向已经能跑起窗口、只想**快速找一段干净代码直接复制到项目里使用**的开发者。每个条目只保留：一句话用途、最小可编译片段、最容易踩的坑，以及深入阅读入口。

## 快速跳转

| 分类 | 常见任务 |
| --- | --- |
| [1. 外观与主题](#1-外观与主题) | 切换亮/暗/跟随系统 · 一键翻转亮暗 · 切换内置主题族 · `Select` 主题下拉框 · 响应式读取 `is_dark()` / `reduced_motion()` · 调整全局文字缩放 |
| [2. 资源、图片与字体](#2-资源图片与字体) | 开发期挂载本地目录 · 显示静态/响应式图片 · 注册本地自定义字体族 · 切到 `nanres` 发布包 |
| [3. 布局与响应式](#3-布局与响应式) | 居中限宽内容列 · 两端推开工具栏 · `Grid` 网格与间距 · 信号绑定与 `batch()` · `ui.when()` 条件显隐 |
| [4. 浮层与弹窗](#4-浮层与弹窗) | `Dialog` 普通弹窗 · `AlertDialog` 二次确认 · `Sheet` 侧边抽屉 |
| [5. 路由、共享状态与异步](#5-路由共享状态与异步) | 无参/带参页面跳转 · `NanStore` 跨页共享 · `AsyncScope` 后台线程回写 UI |
| [6. 高频组件选型防混用速查表](#6-高频组件选型防混用速查表) | `Tabs` vs `ToggleGroup` · 浮层家族选型 · 表格/列表/树选型 · `fill` vs `Expanded` |

---

## 1. 外观与主题

> 常用头文件：`<nandina/widget/controls.hpp>`、`<nandina/theme/builtin_themes.hpp>`。
> 深入原理见 [主题、设计系统与样式覆盖](../references/theme_and_styling.md) 与 [08 · 定制品牌主题](08_theming_and_branding.md)。

### 1.1 切换亮色 / 暗色 / 跟随系统

```cpp
auto& themes = ui.theme_manager();

// 强制暗色 / 亮色 / 恢复跟随操作系统外观
(void)themes.set_appearance_preference(theme::ThemePreference::dark);
(void)themes.set_appearance_preference(theme::ThemePreference::light);
(void)themes.set_appearance_preference(theme::ThemePreference::system);

// 单按钮一键翻转当前亮/暗
(void)themes.toggle_appearance();
```

- **注意点**：在 `Switch` 的 `on_change` 中结合 `ui.theme_state().is_dark()` 绑定 `.checked(...)`，不要在构造期只读一次 `.get()`，否则系统切换深浅模式时开关不会自动同步。

### 1.2 响应式读取当前暗色态与减弱动效

```cpp
auto& theme_state = ui.theme_state();

auto& dark_now = ui.computed([&theme_state] {
    return theme_state.is_dark();
});
auto& reduced_motion = ui.computed([&theme_state] {
    return theme_state.reduced_motion();
});

auto dark_switch = ui.make<widget::Switch>("暗色模式")
    .checked(dark_now)
    .on_change([&themes = ui.theme_manager()](const bool dark) {
        (void)themes.set_appearance_preference(
            dark ? theme::ThemePreference::dark : theme::ThemePreference::light
        );
    });
```

- **注意点**：`ui.theme_state()` 是当前作用域持有的**只读投影**，写回一律走 `ui.theme_manager()`；不要在主题变更回调内部重入写入 `ThemeManager`。

### 1.3 切换内置主题族（单行切换 & `Select` 下拉联动）

`NanApplication` 默认已注册全部 4 套内置亮暗成对主题族（`default_theme` / `butter` / `fluent` / `material`），切换主题族时会自动保留当前的亮/暗/跟随系统偏好：

```cpp
auto& themes = ui.theme_manager();

// 方式 A：直接按强类型枚举切换
(void)themes.select_family(theme::BuiltInFamily::butter);

// 方式 B：枚举所有亮暗成对主题族，驱动 Select 下拉框
auto& theme_state = ui.theme_state();
const auto families = themes.catalog().paired_families();
std::vector<std::string> labels;
for (const auto& f : families) {
    labels.push_back(f.display_name);
}

auto& active_idx = ui.computed([&theme_state, families]() -> int {
    const auto active = theme_state.active_family();
    for (std::size_t i = 0; active && i < families.size(); ++i) {
        if (families[i].id == *active) {
            return static_cast<int>(i);
        }
    }
    return -1;
});

auto family_select = ui.make<widget::Select>(labels)
    .width(scene::fill)
    .configure([&themes, families](widget::Select& s) {
        s.set_on_change([&themes, families](const int idx) {
            if (idx >= 0 && idx < static_cast<int>(families.size())) {
                (void)themes.select_family(families[idx].id);
            }
        });
    })
    .build();
ui.bind(family_select, &widget::Select::set_selected_index, active_idx);
```

### 1.4 调整全局无障碍文字缩放

```cpp
// 应用级覆盖（优先级：显式覆盖 > OS 系统设置 > 1.0）
app.set_text_scale_override(1.25F);

// 传入 std::nullopt 恢复跟随操作系统文字缩放设置
app.set_text_scale_override(std::nullopt);
```

- **注意点**：使用 `.typography_role(...)` / `.text_size(...)` 的文本会自动随缩放比例变化；显式写死的 `.font_size(px)` 保持固定逻辑像素，不参与缩放。

---

## 2. 资源、图片与字体

> 常用头文件：`<nandina/app/nan_application.hpp>`、`<nandina/foundation/nan_logger.hpp>`、`<nandina/resource/resource.hpp>`、`<nandina/theme/font_request.hpp>`。
> 深入原理见 [资源系统、字体与纹理缓存](../references/resources_and_fonts.md) 与 [09 · 管理图片/字体资源与 `nanres` 发布打包](09_resources_fonts_and_packaging.md)。

### 2.1 开发期挂载本地资源目录

```cpp
// 在创建窗口与首次消费资源之前调用！
// assets/logo.png -> res://assets/logo.png
if (const auto ok = app.mount_directory("./assets", "assets"); !ok) {
    log::warn("mount assets failed: {}", ok.error().message);
}
```

- **注意点**：目录内的文件名必须符合 `ResourceKey` 规范——**仅允许小写字母 `a-z`、数字 `0-9`、`.`、`_`、`-`**，不允许大写字母、空格或中文字符。

### 2.2 显示本地图片（静态 URI 与响应式切换）

```cpp
// 静态图片
auto banner = ui.make<widget::Image>()
    .source("res://assets/banner.png")
    .image_scale(widget::ImageScale::cover)
    .width(scene::fill)
    .height(200);

// 响应式切换图片（例如按登录用户切换头像）
auto avatar = ui.make<widget::Image>()
    .source(avatar_uri_signal) // Signal<std::string> 或 Computed<std::string>
    .image_scale(widget::ImageScale::cover)
    .width(64)
    .height(64);
```

- **注意点**：头像与封面首选 `ImageScale::cover`，完整展示防裁切用 `ImageScale::contain` 配合 `.alignment(widget::ImageAlignment::center)`；长列表大图不要设 `ImageLoadMode::synchronous`。

### 2.3 注册本地自定义字体族

```cpp
// 先通过 mount_directory() 或 nanres 挂载字体文件，再在窗口打开前注册字体族
const auto ok = app.register_font_family(theme::FontFamilyDeclaration{
    .family = resource::ResourceKey("families/app-mono"),
    .faces = {
        theme::FontFaceDeclaration{
            .resource = resource::ResourceKey("assets/fonts/jetbrains-mono-regular.ttf"),
            .weight = 400,
            .slant = theme::FontSlant::normal,
        },
    },
    .is_default = false, // 设为 true 可替换全局默认字体族
});
```

在控件上局部应用与撤销覆盖：

```cpp
auto code_label = ui.make<widget::Label>("route://account/profile")
    .typography_role(theme::TypographyRole::caption)
    .font_family(resource::ResourceKey("families/app-mono"));
// 如需恢复主题继承：code_label_ptr->clear_font_family();
```

- **注意点**：无需手动手写 CJK 回退族——字体解析链会自动沿 `请求族 → 显式 fallbacks → 默认系统族 → 默认回退链（含 CJK 与内置安全网）` 查找，中英文混排不会出豆腐块。

### 2.4 从本地目录平滑切换到 `nanres` 发布包

```cpp
// 界面代码里的 res://assets/... 一行不改，发布期通过 for_process() 填充可执行路径与环境变量后自动发现 resources.db
auto cfg = app::NanApplicationConfig::for_process("com.example.myapp");
cfg.resource_package = "resources.db";
app::NanApplication app{std::move(cfg)};
```

配套打包与生成可重定位发布目录命令（manifest 模式，读取项目根目录 `resources.toml`）：

```bash
# 0. 首次创建资源清单 resources.toml（声明 package 与 source / [[roots]]）
nanres init

# 1. 按 resources.toml 扫描并生成 TOML 锁文件（默认 resources.lock.toml）
nanres scan --lock resources.lock.toml
nanres pack --lock resources.lock.toml --output ./dist_res
nanres keys --header ./generated/res_keys.hpp

# 2. 组装免工作目录依赖的可重定位发布包
python3 tools/portable_stage.py --executable ./buildDir/myapp --resources ./dist_res --output ./stage
```

---

## 3. 布局与响应式

> 深入原理见 [布局与尺寸模型](../references/layout_and_constraints.md)、[响应式状态模型](../references/reactive_state.md) 与 [02 · 搭建常见桌面端页面版式](02_desktop_layouts.md)。

### 3.1 居中限宽内容列与两端推开工具栏

```cpp
// 顶部工具栏：左标题 + 中间吃满空隙 + 右侧操作区
auto toolbar = ui.row(
        ui.make<widget::Label>("文档列表").typography_role(theme::TypographyRole::subtitle),
        ui.expanded(),
        ui.make<widget::Button>("新建").tone(theme::ButtonTone::primary)
    )
    .width(scene::fill)
    .cross_alignment(widget::LayoutAlignment::center);

// 居中弹性阅读列：窄屏贴满，宽屏不超过 720px 且水平居中
auto reading_col = ui.column(toolbar /*, ...*/)
    .width(scene::fill)
    .max_width(720)
    .gap(16);

auto page_body = ui.scroll_view(
        ui.padding(
            foundation::NanInsets::all(24),
            ui.column(std::move(reading_col))
                .width(scene::fill)
                .cross_alignment(widget::LayoutAlignment::center)
        )
    )
    .width(scene::fill)
    .height(scene::fill);
```

### 3.2 `Grid` 网格与间距

```cpp
auto grid = ui.grid(2) // 静态 2 列；如需动态改列数，链式追加 .columns(cols_signal)
    .gap(12)           // 或 .gap(col_gap, row_gap)
    .children(btn1, btn2, btn3, btn4);
```

### 3.3 信号、派生值、批处理与条件显隐

```cpp
auto& count = ui.signal<int>(0);
auto& label_text = ui.computed([&count] {
    return "计数：" + std::to_string(count.get());
});
auto& has_items = ui.computed([&count] {
    return count.get() > 0;
});

// 一次修改多个信号时用 batch() 合并通知
reactive::batch(ui.graph(), [&] {
    count.set(0);
    // other_signal.set(...);
});

// 条件显隐分支
auto tip = ui.when(has_items, [](widget::BuildContext branch_ui) {
    return branch_ui.make<widget::Badge>("有数据").tone(theme::BadgeTone::success);
});
```

- **注意点**：在 `on_click` 回调内如果要操作构建出来的控件指针，请用 `builder.build()` 持有 `std::shared_ptr`（不要用 `.get()`）；但优先推荐直接修改 `Signal` 驱动声明式属性，避免手动操作控件指针。

---

## 4. 浮层与弹窗

> 深入实战见 [03 · 组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)。

### 4.1 弹出 `Dialog` / 强制确认 `AlertDialog` / 侧边抽屉 `Sheet`

```cpp
// 1. 普通可关闭弹窗（Escape / 点击遮罩可关）
auto dialog = ui.make<widget::Dialog>()
    .configure([&](widget::Dialog& d) {
        d.set_title("编辑配置");
        d.set_content(ui.make<widget::Label>("这里放表单或详情内容").build());
        d.set_footer(
            ui.row(
                ui.expanded(),
                ui.make<widget::Button>("关闭").on_click([&d] { d.close(); })
            )
                .width(scene::fill)
                .build()
        );
    })
    .build();
// 点击触发按钮时调用：dialog->open();

// 2. 不可逆操作二次确认（禁止 Escape / 点击遮罩关闭，必须做选择）
auto confirm = ui.make<widget::AlertDialog>(
        "确认删除该项目？",
        "删除后将无法恢复本地记录，请确认是否继续。"
    )
    .configure([](widget::AlertDialog& a) {
        a.set_confirm_text("确认删除");
        a.set_cancel_text("取消");
        a.set_confirm_tone(theme::ButtonTone::danger);
        a.set_on_confirm([] { /* 执行删除 */ });
    })
    .build();
// 点击删除按钮时调用：confirm->open();

// 3. 贴边抽屉（第一个参数为停靠边 SheetSide::{left, right, top, bottom}）
auto drawer = ui.make<widget::Sheet>(widget::SheetSide::right, "详情面板")
    .configure([&](widget::Sheet& s) {
        s.set_extent(360.0F);
        s.set_content(ui.make<widget::Label>("抽屉正文").build());
    })
    .build();
// 点击触发按钮时调用：drawer->open();
```

- **注意点**：弹窗/抽屉节点必须挂在当前页面或外壳的控件树里（例如作为 `Column` / `Stack` 的子节点，关闭态不占布局空间），这样 `open()` 才能拿到窗口级 `OverlayHost`、不被父容器裁剪。

---

## 5. 路由、共享状态与异步

> 深入原理见 [路由、页面与状态共享](../references/routing_and_pages.md) 与 [06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)。

### 5.1 页面跳转与跨页 `NanStore`

```cpp
// 在 Page::build(app::PageContext& context) 内：
const auto nav = context.navigation();   // 回调中按值捕获 nav，切勿按引用捕获 context！
auto& store = context.store<AppStore>(); // 在 main() 中经 app.use_store<AppStore>() 注册

auto jump_btn = ui.make<widget::Button>("查看详情")
    .on_click([nav] {
        // 无参页：
        (void)nav.navigate<ProfilePage>();
        // 带参页：
        // (void)nav.navigate<UserDetailPage>(UserDetailParams{.section = "permissions"});
    });
```

### 5.2 后台线程计算并安全回写 UI（`AsyncScope`）

```cpp
// PageContext::async_scope() 与当前页面生命周期绑定：离开页面时自动请求取消，过期回调不会执行。
auto& scope = context.async_scope();
scope.run(
    [](app::CancellationToken token) -> std::string {
        // 后台线程：执行耗时 I/O / 计算，按需轮询 token.stop_requested()
        if (token.stop_requested()) {
            return {};
        }
        return "加载完成";
    },
    [&result_signal](std::expected<std::string, std::exception_ptr> outcome) {
        // 已回到 UI 线程：安全更新 Signal
        if (outcome) {
            result_signal.set(std::move(*outcome));
        }
    }
);
```

- **注意点**：永远不要在后台线程直接读写 `Signal`、控件树或 `ThemeManager`；所有 UI 状态修改都在 `AsyncScope::run` 的第二个回调（UI 线程）或 `UiDispatcher::post` 中完成。

---

## 6. 高频组件选型防混用速查表

| 容易混用的组合 | 推荐选型规则 | 详见 |
| --- | --- | --- |
| **`fill` vs `ui.expanded()`** | 交叉轴贴满容器用 `.width(scene::fill)` / `.height(scene::fill)`；在 `Row` / `Column` 主轴上瓜分剩余空间（如把按钮推到右侧、让中间列表吃满剩余高度）必须用 `ui.expanded(...)` | [02 · 桌面端版式](02_desktop_layouts.md) · [布局参考](../references/layout_and_constraints.md) |
| **`Tabs` vs `ToggleGroup`** | 切换同一区域下的**不同内容视图**用 [`Tabs`](../components/tabs.md)；工具栏里的**模式/筛选/对齐开关组**（如左/中/右对齐、单选/多选筛选项）用 [`ToggleGroup`](../components/toggle_group.md) | [Tabs](../components/tabs.md) · [ToggleGroup](../components/toggle_group.md) |
| **`Dialog` / `AlertDialog` / `Sheet` / `Popover`** | 居中可关闭表单/预览用 [`Dialog`](../components/dialog.md)；不可逆危险确认（禁止 Esc/点外关闭）用 [`AlertDialog`](../components/alert_dialog.md)；大段详情/筛选侧栏用 [`Sheet`](../components/sheet.md)；依附触发按钮的轻量非模态浮层用 [`Popover`](../components/popover.md) | [03 · 浮层与菜单](03_overlays_and_menus.md) |
| **`Table` / `DataTable` / `ListView` / `TreeView`** | 几十行静态小表用 [`Table`](../components/table.md)；上千行带排序/选择/自定义列的表格用 [`DataTable`](../components/data_table.md)；大批量单列条目用 [`ListView`](../components/list_view.md)；层级折叠目录用 [`TreeView`](../components/tree_view.md) | [04 · 数据视图](04_data_views.md) |
| **`ui.theme_state()` vs `ui.theme_manager()`** | 在 UI 中**响应式读取**当前是否暗色、主题族、减弱动效用 `ui.theme_state()`；**修改**外观偏好或切换主题族用 `ui.theme_manager()` | [08 · 定制品牌主题](08_theming_and_branding.md) · [主题参考](../references/theme_and_styling.md) |
| **`Signal::get()` vs `Signal::peek()`** | 在 `Computed` / `Effect` 内部需要建立自动依赖追踪时用 `get()`；在按钮 `on_click` 或仅做一次性日志快照时用 `peek()` | [响应式状态模型](../references/reactive_state.md) |
