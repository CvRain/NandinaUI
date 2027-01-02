# 组织浮层、弹窗与菜单交互

桌面应用频繁使用弹窗、侧边抽屉、下拉菜单、右键菜单与命令面板。在 NandinaUI 中，`NanWindow` 默认安装了窗口级 `OverlayHost`，所有内置浮层组件在打开时都会自动把面板送到浮层层，天然免疫父级 `ScrollView` / `Card` 裁剪，并自动管理遮罩、`Escape` 关闭与焦点归还。

## 你会学到

- 在 9 个浮层组件中快速做出正确选型。
- 编写可关闭 `Dialog`（含弹窗内嵌套 `Select`）、强制确认 `AlertDialog` 与贴边 `Sheet` 抽屉。
- 组合 `Popover`、`DropdownMenu`、`ContextMenu`、`CommandPalette`、`HoverCard` 与 `Tooltip`。
- 用 `std::weak_ptr` 守卫浮层回调，避免循环引用与所有权问题。

## 开始之前

- 建议先阅读：[添加一个按钮](../getting_started/3_button_interaction.md)、[更完整的窗口](../getting_started/4_more_complete_window.md)
- 涉及组件：[`Dialog`](../components/dialog.md)、[`AlertDialog`](../components/alert_dialog.md)、[`Sheet`](../components/sheet.md)、[`Popover`](../components/popover.md)、[`DropdownMenu`](../components/dropdown_menu.md)、[`ContextMenu`](../components/context_menu.md)、[`CommandPalette`](../components/command_palette.md)、[`HoverCard`](../components/hover_card.md)、[`Tooltip`](../components/tooltip.md)
- 原理延伸：[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)、[窗口与应用生命周期](../references/application_and_window.md)

---

## 第一步：一张表选对浮层组件

| 场景 | 选用组件 | 模态/焦点行为 |
| --- | --- | --- |
| 常规表单、编辑配置、详情预览 | [`Dialog`](../components/dialog.md) | 模态遮罩 + 焦点陷阱，默认支持 `Escape`/点击遮罩关闭 |
| 删除、覆盖、不可逆危险确认 | [`AlertDialog`](../components/alert_dialog.md) | 强制模态，**禁止** `Escape`/点遮罩跳过，必须点按钮表态 |
| 侧栏详情编辑、筛选抽屉 | [`Sheet`](../components/sheet.md) | 贴靠视口四边（`SheetSide::{left,right,top,bottom}`）的模态抽屉 |
| 全局快捷指令 / 跨页搜索跳转 | [`CommandPalette`](../components/command_palette.md) | 顶部模态查询面板，焦点常驻输入框、支持过滤与分组 |
| 依附按钮的轻量交互浮板（筛选、调色） | [`Popover`](../components/popover.md) | 非模态锚定浮层，不阻断下层，支持外部点击/`Escape` 关闭 |
| 点击按钮展开的命令列表（支持子菜单/勾选） | [`DropdownMenu`](../components/dropdown_menu.md) | 基于 `Popover` + `MenuItem` 模型，支持递归子菜单与键盘导航 |
| 区域鼠标右键 / `Menu` 键菜单 | [`ContextMenu`](../components/context_menu.md) | 包裹目标控件，在指针位置弹出 `DropdownMenu` |
| 鼠标悬停展示可移入查看的富内容预览 | [`HoverCard`](../components/hover_card.md) | 悬停延迟开合，不抢焦点，指针可移进卡片 |
| 鼠标悬停展示一行纯文字短说明 | [`Tooltip`](../components/tooltip.md) | 只读文本提示，指针移开即隐，不承载交互控件 |

---

## 第二步：模态弹窗（含内嵌 `Select`）、危险确认与侧边抽屉

构建完成后，把 `dialog` / `confirm` / `sheet` 作为页面控件树的子节点挂载（关闭态不占任何布局尺寸），并通过 `std::weak_ptr` 在触发按钮中调用 `open()` / `close()`：

```cpp
// 1. 普通 Dialog（内部可直接放 Select / DropdownMenu，框架自动提升到 nested_popup 层级）
auto dialog = ui.make<widget::Dialog>().build();
auto dialog_weak = std::weak_ptr<widget::Dialog>(dialog);

auto env_select = ui.make<widget::Select>(
    std::vector<std::string> {"开发环境", "预发布环境", "生产环境"}
).width(scene::fill).build();

dialog->set_title("发布目标配置");
dialog->set_content(env_select);
dialog->set_footer(
    ui.row(
        ui.expanded(),
        ui.make<widget::Button>("取消")
            .treatment(theme::ButtonTreatment::outlined)
            .on_click([dialog_weak] {
                if (const auto d = dialog_weak.lock()) {
                    d->close();
                }
            }),
        ui.make<widget::Button>("保存")
            .tone(theme::ButtonTone::primary)
            .on_click([dialog_weak] {
                // 保存逻辑...
                if (const auto d = dialog_weak.lock()) {
                    d->close();
                }
            })
    ).width(scene::fill).gap(8.0F).build()
);

// 2. 强制二次确认 AlertDialog（标题与描述均必填，确认文案不可为空）
auto confirm = ui.make<widget::AlertDialog>(
        "确认删除构建缓存？",
        "此操作不可撤销，删除后下次构建将重新生成缓存。"
    )
    .configure([](widget::AlertDialog& a) {
        a.set_confirm_text("确认删除");
        a.set_cancel_text("保留");
        a.set_confirm_tone(theme::ButtonTone::danger);
        a.set_on_confirm([] { /* 执行删除 */ });
    })
    .build();

// 3. 右侧贴边抽屉 Sheet（注意：第一个参数是 SheetSide，第二个参数是标题）
auto sheet = ui.make<widget::Sheet>(widget::SheetSide::right, "条目详情").build();
sheet->set_extent(360.0F);
sheet->set_content(ui.make<widget::Label>("抽屉正文内容").build());
```

---

## 第三步：接入锚定菜单、右键菜单与全局命令面板

菜单家族（`DropdownMenu`、`ContextMenu`、`CommandPalette`、`Combobox`）共用同一份值类型 `widget::MenuItem`，一次定义就能复用分组标题（`label`）、分隔线（`separator`）、子菜单（`submenu`）与快捷键提示：

```cpp
// 1. 下拉菜单（含嵌套子菜单）
const std::vector<widget::MenuItem> menu_items {
    {.id = "copy", .label = "复制链接", .shortcut = "Ctrl+C"},
    {.id = "sep", .kind = widget::MenuItemKind::separator},
    {.id = "export",
     .label = "导出为…",
     .kind = widget::MenuItemKind::submenu,
     .children = {
         {.id = "export_png", .label = "PNG 图片"},
         {.id = "export_json", .label = "JSON 数据"},
     }},
};
auto dropdown = ui.make<widget::DropdownMenu>(
        ui.make<widget::Button>("操作 ▾").treatment(theme::ButtonTreatment::outlined).build(),
        menu_items
    )
    .configure([](widget::DropdownMenu& m) {
        m.set_on_select([](std::string_view id) {
            // 按条目 id 分发动作
        });
    });

// 2. 区域右键菜单 ContextMenu（包裹任意目标控件）
auto ctx_zone = ui.make<widget::ContextMenu>(target_card, menu_items)
    .width(scene::fill)
    .configure([](widget::ContextMenu& c) {
        c.set_on_select([](std::string_view id) { /* 处理右键动作 */ });
    });

// 3. Tooltip 与 HoverCard（注意 Tooltip 参数顺序：提示文字在前，触发控件在后）
auto tip = ui.make<widget::Tooltip>(
    "只读短说明：鼠标移开即隐",
    ui.make<widget::Button>("帮助").treatment(theme::ButtonTreatment::ghost).build()
);
auto hover = ui.make<widget::HoverCard>(trigger_btn, preview_content);

// 4. 命令面板 CommandPalette（挂在页面或外壳中，按按钮或 Ctrl+K 调用 palette->open()）
auto palette = ui.make<widget::CommandPalette>(commands, "输入命令关键词…").build();
palette->set_on_select([](std::string_view id) { /* 执行命令 */ });
```

---

## 完整可运行示例

一次性集成全部 9 种浮层组件（含 `Dialog` 内嵌 `Select`、危险 `AlertDialog`、右侧 `Sheet`、多级 `DropdownMenu`、卡片右键 `ContextMenu`、`CommandPalette`、`Popover`、`HoverCard`、`Tooltip`）：

- 源码：[`guides/03_overlays_and_menus/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/03_overlays_and_menus)
- 本地编译运行：

```bash
meson compile -C buildDir guide_03_overlays_and_menus
./buildDir/guides/03_overlays_and_menus/guide_03_overlays_and_menus
```

---

## 什么时候不要这样做

- **把表单、按钮塞进 `Tooltip`**：`Tooltip` 仅供纯文本短说明且不接收焦点；需要交互浮板请改用 `Popover`。
- **用 `Dialog` 冒充危险二次确认，或把长表单塞进 `AlertDialog`**：不可逆确认用 `AlertDialog`（强迫用户明确选按钮），长表单和详情编辑用 `Dialog` 或 `Sheet`。
- **用 `Stack` 自己叠一层半透明矩形假装遮罩**：手写遮罩没有裁剪免疫、`Escape` 逐层关闭、输入阻断与焦点归还，务必使用内置浮层组件。
- **忘记把 `Dialog` / `Sheet` / `CommandPalette` 挂进页面控件树**：未挂树的模态节点离开作用域后无法响应主题变更，也拿不到正确的树内状态；将它作为 `Column` / `Stack` 末尾子节点挂入即可（关闭态占用 `0×0`）。

## 常见问题

- **Q：为什么在脱离窗口的单元测试里调用 `ui.overlay_host()` 会报错？**
  A：`NanWindow` 会自动为页面注入窗口级 `OverlayHost`；自建测试 `BuildContext` 时若需测试浮层，请显式创建 `scene::OverlayHost::create()` 并在构造 `BuildContext` 时传入。
- **Q：关闭外层 `Dialog` 时，里面还开着的 `Select` / `DropdownMenu` 会残留吗？**
  A：不会。框架会自动记录父子浮层关系，外层关闭时会先级联关闭所有子浮层，再归还焦点。
- **Q：怎么区分用户点“确认”关闭弹窗，还是按 `Escape`/点遮罩取消？**
  A：在“确认/保存”按钮回调里执行提交逻辑并更新标志位；`set_on_close` 会在所有关闭路径后统一触发，适合做清理工作。

## 延伸阅读

- 综合案例：[案例 3 · 桌面应用设置中心](case_settings_center.md)、[案例 4 · 任务管理工作台](case_task_workbench.md)
- 相关专题：[01 · 构建响应式表单与实时校验](01_forms_and_validation.md)、[05 · 组织多页面应用与状态分层](05_app_architecture_and_routing.md)
- 组件参考：[`Dialog`](../components/dialog.md)、[`AlertDialog`](../components/alert_dialog.md)、[`Sheet`](../components/sheet.md)、[`Popover`](../components/popover.md)、[`DropdownMenu`](../components/dropdown_menu.md)、[`ContextMenu`](../components/context_menu.md)、[`CommandPalette`](../components/command_palette.md)
- 原理参考：[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
