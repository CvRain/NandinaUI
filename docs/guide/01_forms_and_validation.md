# 构建响应式表单与实时校验

桌面应用里的注册、编辑与配置页，核心难点在于把**多种输入控件、实时校验、脏状态与键盘提交**串成一条顺手的闭环。本篇给出一套可直接复制到项目里的表单组织套路。

## 你会学到

- 用 `Signal` + `Computed` 组织表单草稿与派生校验态，并配合 `touched` / `submitted` 避免初始标红。
- 搭配 `TextField`、`TextArea`、`Select`、`Combobox`、`Checkbox`、`Switch` 与 `RadioGroup` 完成表单收集。
- 区分 `invalid`、`read_only`、`disabled` 与 `TextInputPurpose::password` 密码掩码语义。
- 实现「回车提交 + 校验失败自动聚焦首个非法字段（`request_focus()`）」的完整键盘闭环。

## 开始之前

- 建议先阅读：[用信号驱动界面更新](../getting_started/6_signal_system.md)、[使用布局系统组织界面](../getting_started/5_layout_system.md)
- 涉及组件：[`TextField`](../components/text_field.md)、[`TextArea`](../components/text_area.md)、[`Select`](../components/select.md)、[`Combobox`](../components/combobox.md)、[`Checkbox`](../components/checkbox.md)、[`Switch`](../components/switch.md)、[`RadioButton`](../components/radio_button.md)、[`Button`](../components/button.md)、[`Alert`](../components/alert.md)
- 原理延伸：[响应式状态](../references/reactive_state.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)

---

## 第一步：建立表单草稿信号与带门控的派生校验

把字段值放进 `ui.signal<T>(...)`，校验文案与错误标记全部通过 `ui.computed(...)` 自动派生。加入 `touched` / `submitted` 门控，只在用户编辑过或点过提交后才显示红框：

```cpp
#include <nandina/reactive/reactive.hpp>
#include <nandina/widget/controls.hpp>

using namespace nandina;

auto validate_email(std::string_view value) -> std::string {
    if (value.empty()) {
        return "请输入邮箱地址";
    }
    const auto at = value.find('@');
    const auto dot = value.find('.', at == std::string_view::npos ? 0 : at);
    if (at == std::string_view::npos || dot == std::string_view::npos || at == 0
        || dot + 1 >= value.size())
    {
        return "邮箱格式无效（示例：alice@example.com）";
    }
    return {};
}

// 在页面 build(ui) 内：
auto& email = ui.signal<std::string>("");
auto& password = ui.signal<std::string>("");
auto& agreed = ui.signal<bool>(false);

auto& email_touched = ui.signal<bool>(false);
auto& password_touched = ui.signal<bool>(false);
auto& submitted = ui.signal<bool>(false);

auto& email_err = ui.computed([&] {
    return (email_touched.get() || submitted.get()) ? validate_email(email.get()) : std::string {};
});
auto& password_err = ui.computed([&] {
    if (!(password_touched.get() || submitted.get())) {
        return std::string {};
    }
    return password.get().size() < 8 ? std::string {"密码长度至少需要 8 位"} : std::string {};
});
auto& email_invalid = ui.computed([&] { return !email_err.get().empty(); });
auto& password_invalid = ui.computed([&] { return !password_err.get().empty(); });
```

批量重置或回填草稿时，提前保存 `auto& graph = ui.graph();`（不要在持久回调里按引用捕获局部 `BuildContext` `ui`），再用 `reactive::batch(graph, [&] { ... })` 包起来，避免每写一个字段就触发一次 `Effect`。

---

## 第二步：组合输入控件与绑定错误提示

将输入控件的 `invalid` 态直接绑定到 `Computed<bool>`，再封装一个轻量 `field_block` 辅助函数复用「标题 + 控件 + 红色校验提示」结构：

```cpp
// 邮箱与密码框（密码通过 TextInputPurpose::password 开启视觉与无障碍掩码）
auto email_field =
    ui.make<widget::TextField>("", "alice@example.com")
        .width(scene::fill)
        .configure([](widget::TextField& f) {
            f.set_input_purpose(scene::TextInputPurpose::email);
        })
        .on_change([&](std::string_view v) {
            email_touched.set(true);
            email.set(std::string(v));
        })
        .build();

auto password_field =
    ui.make<widget::TextField>("", "至少 8 位字符")
        .width(scene::fill)
        .configure([](widget::TextField& f) {
            f.set_input_purpose(scene::TextInputPurpose::password);
        })
        .on_change([&](std::string_view v) {
            password_touched.set(true);
            password.set(std::string(v));
        })
        .build();

ui.bind(email_field, &widget::TextField::set_invalid, email_invalid);
ui.bind(password_field, &widget::TextField::set_invalid, password_invalid);

// 复用的字段行助手：标题 + 控件 + 条件错误提示
auto field_block =
    [&](std::string title,
        std::shared_ptr<scene::NanControl> control,
        reactive::Computed<std::string>& error_source) {
        auto& has_err = ui.computed([&error_source] { return !error_source.get().empty(); });
        return ui.column(
                     ui.make<widget::Label>(std::move(title))
                         .typography_role(theme::TypographyRole::label),
                     std::move(control),
                     ui.when(
                         has_err,
                         [&error_source](widget::BuildContext b) {
                             return b.make<widget::Label>(error_source)
                                 .typography_role(theme::TypographyRole::caption)
                                 .color_token(theme::ColorToken::destructive);
                         }
                     )
                 )
            .width(scene::fill)
            .gap(6.0F);
    };
```

常用表单选项控件的选型与直接写法：

```cpp
// 少量固定枚举且需要一眼看完 → RadioGroup + RadioButton
auto plan_group = widget::RadioGroup::create();
auto plan_row = ui.row(
    ui.make<widget::RadioButton>("个人版", plan_group).checked(true),
    ui.make<widget::RadioButton>("团队版", plan_group)
).gap(16.0F);

// 中等数量固定选项 → Select（直接传 Signal<int> 双向绑定）
auto& role_index = ui.signal<int>(0);
auto role_select = ui.make<widget::Select>(
    role_index,
    std::vector<std::string> {"研发工程师", "产品经理", "设计师"}
).width(scene::fill);

// 选项较多需要输入过滤 → Combobox
const std::vector<widget::MenuItem> depts {
    {.id = "eng", .label = "基础架构研发部"},
    {.id = "desktop", .label = "桌面客户端组"},
};
auto dept_combo = ui.make<widget::Combobox>(depts, "基础架构研发部", "输入关键词筛选…")
    .width(scene::fill);

// 布尔开关：即时生效用 Switch，需随表单提交确认用 Checkbox
auto notify_switch = ui.make<widget::Switch>(notify_email, "接收版本更新邮件");
auto agree_checkbox = ui.make<widget::Checkbox>(agreed, "我已阅读并同意服务条款");
```

---

## 第三步：复用提交逻辑并自动聚焦首个非法字段

按**弱引用（`std::weak_ptr`）**捕获输入框，把提交逻辑同时挂给所有 `TextField::set_on_submit` 和主提交按钮。校验失败时按视觉顺序把键盘焦点移回第一个出错字段：

```cpp
auto submit = [&submitted,
               &email,
               &password,
               &agreed,
               weak_email = std::weak_ptr<widget::TextField>(email_field),
               weak_pwd = std::weak_ptr<widget::TextField>(password_field)]() {
    submitted.set(true);

    if (!validate_email(email.peek()).empty()) {
        if (const auto f = weak_email.lock()) {
            (void)f->request_focus();
        }
        return;
    }
    if (password.peek().size() < 8) {
        if (const auto f = weak_pwd.lock()) {
            (void)f->request_focus();
        }
        return;
    }
    if (!agreed.peek()) {
        return;
    }

    // 校验通过：触发保存或交给 AsyncScope 异步提交
};

email_field->set_on_submit([submit](std::string_view /*value*/) { submit(); });
password_field->set_on_submit([submit](std::string_view /*value*/) { submit(); });

auto submit_btn = ui.make<widget::Button>("提交注册")
    .tone(theme::ButtonTone::primary)
    .on_click(submit);
```

如果表单需要发网络请求提交，在请求期间把提交按钮绑定到 `.disabled(submitting)`，服务端错误用 `ui.make<widget::Alert>(theme::AlertTone::error, "提交失败", msg)` 展示，详见 [06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)。

---

## 完整可运行示例

包含 `TextField`、`TextArea`、`Select`、`Combobox`、`RadioGroup`、`Switch`、`Checkbox`、重置与错误聚焦的完整工程已收录于 `NandinaExample`：

- 源码：[`guides/01_forms_and_validation/main.cpp`](https://github.com/CvRain/NandinaExample/tree/main/guides/01_forms_and_validation)
- 本地编译运行：

```bash
meson compile -C buildDir guide_01_forms_and_validation
./buildDir/guides/01_forms_and_validation/guide_01_forms_and_validation
```

---

## 什么时候不要这样做

- **把校验结果存成另一份手动维护的 `Signal<bool>`**：在多个 `on_change` 里手写同步极易漏分支，应改为 `ui.computed(...)` 从源字段自动派生。
- **在提交时才从各个控件调用 `value()` 拼装表单**：控件树一旦因 `ui.when(...)` 切换分支卸载，控件内部状态会丢失；状态应归属于页面作用域的 `Signal` 或 `NanStore`。
- **用 `disabled(true)` 代替 `read_only(true)`**：禁用态会移出键盘焦点链且无法选中复制文本；仅禁止编辑但允许复制的字段（如邀请码、序列号）应使用 `TextField::set_read_only(true)`。
- **刚打开空表单就满屏标红 `set_invalid(true)`**：缺少 `touched` / `submitted` 门控会造成视觉噪声，应等待用户输入或首次点击提交再呈现错误态。

## 常见问题

- **Q：如何在 `on_change` 回调里修改 `Signal`，同时防止双向绑定引发死循环或光标跳到末尾？**
  A：`TextField::set_value()` 在新值与当前文本相同时是幂等空操作，且不会反向触发 `on_change`。如果使用 `ui.make<widget::TextField>(value_signal, "placeholder")` 内置双向重载，框架已自动做好 `peek()` 判等与去重。
- **Q：`Select` 打开下拉后按方向键浏览选项时，会立刻触发表单的 `on_change` 吗？**
  A：不会。1.0 的 `Select` 将“预览高亮”和“确认提交”分离：方向键只移动高亮，按 `Enter`/`Space`/点击条目才提交并触发一次 `on_change`，按 `Escape` 或点外部会静默回退到打开前的选中项。
- **Q：回调里捕获控件 `shared_ptr` 导致页面切换后内存无法释放怎么办？**
  A：如果控件自身的回调（如 `on_submit` / `on_click`）直接按值捕获指向自己的 `std::shared_ptr`，会形成强引用环。像上面 `submit` 那样用 `std::weak_ptr` 捕获再 `if (const auto f = weak.lock())` 判空即可彻底避免（注意不要把 `scene::NodeRef<T>::lock()` 当作判空守卫，后者在目标失效时会抛出 `std::logic_error`）。

## 延伸阅读

- 综合案例：[案例 1 · 用户登录与注册页](case_auth_flow.md)
- 相关专题：[06 · 异步任务、后台线程与加载反馈](06_async_and_loading_states.md)、[03 · 组织浮层、弹窗与菜单交互](03_overlays_and_menus.md)
- 组件参考：[`TextField`](../components/text_field.md)、[`TextArea`](../components/text_area.md)、[`Select`](../components/select.md)、[`Combobox`](../components/combobox.md)、[`Checkbox`](../components/checkbox.md)、[`RadioButton`](../components/radio_button.md)
- 原理参考：[响应式状态](../references/reactive_state.md)、[输入、焦点与无障碍](../references/input_focus_and_accessibility.md)
