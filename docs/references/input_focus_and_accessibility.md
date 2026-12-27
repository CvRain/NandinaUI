# 输入、焦点、IME 与无障碍语义

本手册面向使用 NandinaUI 1.0 开发桌面应用的 C++26 开发者，系统说明统一输入事件与保序队列、捕获/冒泡事件分发与指针捕获、上下文感知的焦点提示策略与浮层焦点陷阱、`RovingFocus` 组内键盘漫游、跨平台文本输入会话（IME），以及无障碍语义树与语义动作契约。

> 若想查阅单个交互组件的键盘快捷键与无障碍细节，请配合阅读 [选择与导航的键盘模型](../components/selection_and_navigation.md) 以及 [组件手册总览](../components/README.md)。

---

## 1. 核心职责与唯一事实来源

NandinaUI 将交互管线清晰拆分为四个彼此协作、互不越界的职责：

| 职责 | 负责回答的问题 | 归属层与边界 |
| --- | --- | --- |
| **输入归一化与保序队列** | 发生了什么指针、按键或文本输入？先后顺序如何？ | `foundation/input.hpp` + 平台适配 `IPlatformWindow` → `NanWindow`；场景层不依赖任何窗口 SDK 类型 |
| **焦点与范围管理** | 当前谁持有输入焦点？焦点如何在树或浮层内移动？ | `scene::NanSceneTree` 与浮层焦点作用域；整个树只有一份逻辑焦点事实 |
| **焦点提示策略** | 当前焦点目标是否应当在视觉上呈现焦点环/编辑框提示？ | `NanSceneTree::should_show_focus_hint()` 统一决策；控件绘制只消费查询结果，不各自猜测设备类型 |
| **文本输入会话与无障碍语义** | 谁接收输入法预编辑/提交文本？辅助技术看到怎样的语义树？ | `ITextInputTarget` / `ITextInputService` 与 `semantics::Tree`；通过场景协议解耦具体控件类型 |

**三条基础原则**：

1. **逻辑焦点 ≠ 视觉焦点提示**：隐藏焦点环不会取消 `focused()`，不会改变键盘分发目标，也不会把无障碍语义树里的 `state.focused` 改为 `false`。
2. **获得焦点 ≠ 开启编辑会话 ≠ 弹出软键盘**：只读文本框可以持有逻辑焦点并显示焦点提示，但不会开启可编辑 IME 会话；开启文本会话也不等于平台一定会显示软键盘。
3. **上下文按窗口隔离**：最近交互方式（`InputModality`）、窗口活动状态（`window_active`）、悬停节点与指针捕获均归属各自的 `NanSceneTree`，不存在跨窗口的全局状态污染。

---

## 2. 输入事件模型与帧级保序队列

相关头文件：`nandina/foundation/input.hpp`、`nandina/scene/input_event.hpp`、`nandina/app/platform_window.hpp`。

### 2.1 帧级保序队列与每事件快照

平台层每帧把操作系统事件翻译并追加到 `app::FrameInput::events`（`std::vector<FrameEvent>`），`FrameEvent` 包含六种变体：

- `scene::MouseMoveEvent`
- `scene::MouseButtonEvent`
- `scene::MouseWheelEvent`
- `scene::KeyEvent`
- `scene::TextEditingEvent`（IME 预编辑更新）
- `scene::TextInputEvent`（已提交 UTF-8 文本）

**核心契约**：

1. **跨类型严格保序**：宿主按平台捕获的原顺序逐条派发，**绝不按事件类型重新分组**。例如同一帧内依次发生「点击输入框 A → 提交文字 → 点击按钮 B」时，提交文字一定会投递给点击 A 后的焦点，而不会被排到点击 B 之后。
2. **每事件坐标与修饰键快照**：每条 `MouseButtonEvent`、`MouseWheelEvent`、`KeyEvent` 都携带事件捕获瞬间的屏幕逻辑坐标与 `KeyModifiers`（`shift` / `ctrl` / `alt` / `super`）快照；`FrameInput` 中记录的帧末 `pointer` 与 `modifiers` 绝不会覆盖历史事件的字段。
3. **相邻同帧 `MouseMoveEvent` 自动合并**：高回报率鼠标（如 1000 Hz）在一帧内可能产生十余条连续移动事件。`NanWindow` 在派发前会将**相邻**的 `MouseMoveEvent` 合并为一条——保留最终 `screen_pos` 并累加 `delta`——同时严格保持与其他事件类型（点击、滚轮、按键等）的相对顺序不变。

### 2.2 `LogicalKey` vs `PhysicalKey` 与已提交文本

键盘输入明确区分为三个概念，各司其职：

| 类型 | 命名空间 | 语义 | 适用场景 |
| --- | --- | --- | --- |
| `LogicalKey` | `nandina::foundation` | 经当前系统键盘布局解析后的 Unicode 标量（如 `'a'`..`'z'`、`'0'`..`'9'`、标点）或具名非字符键（`escape`、`enter`、`tab`、`left`、`f1`..`f24`、`left_ctrl` 等） | 导航、快捷键（如 `Ctrl+C`、`Ctrl+Z`）、组件操作 |
| `PhysicalKey` | `nandina::foundation` | 与键盘布局和底层平台码无关的物理键位标识（包含主键盘区、功能键与小键盘 `keypad_0`..`keypad_enter`、`non_us_hash` 等） | 位置敏感交互（如画布 WASD 漫游、快捷键位置绑定） |
| `TextInputEvent` | `nandina::scene` | 已经过系统布局或输入法组合后的最终 UTF-8 字符串（可能含多字节字符或整词提交） | 文本录入、列表/菜单 typeahead 前缀检索 |

> **切勿用 `KeyEvent` 拼装输入文本**：字符录入与 typeahead 必须消费 `TextInputEvent`（或文本会话的 `text_input_commit`），否则死键（dead key）、非拉丁布局与中文/日文/韩文 IME 将无法正常工作。

### 2.3 按键生命周期与无 RTTI 事件分发

`KeyEvent::Action` 完整表达按键的三态生命周期：

- `Action::press`：首次按下（`is_pressed() == true`、`is_press_or_repeat() == true`）。
- `Action::repeat`：长按自动重复（`is_pressed() == false`、`is_press_or_repeat() == true`）。
- `Action::release`：松开按键（两者均为 `false`）。

例如，编辑光标移动、删除字符、列表上下滚动通常响应 `is_press_or_repeat()`；而触发一次性的弹窗确认、切换开关或 `Tab` 切焦点通常只在 `is_pressed()` 时执行，避免按住不动反复触发。

NandinaUI 支持无 RTTI（`-fno-rtti`）构建，所有 `InputEvent` 子类通过 `event.type()` 返回的 `scene::EventType` 枚举进行安全分派，**不要对 `InputEvent` 使用 `dynamic_cast`**：

```cpp
switch (event.type()) {
    case nandina::scene::EventType::key: {
        auto& key = static_cast<nandina::scene::KeyEvent&>(event);
        // 处理按键
        break;
    }
    case nandina::scene::EventType::mouse_button: {
        auto& mb = static_cast<nandina::scene::MouseButtonEvent&>(event);
        // 处理鼠标按下/释放
        break;
    }
    default:
        break;
}
```

---

## 3. 事件分发流程、指针捕获与悬停状态机

相关头文件：`nandina/scene/node.hpp`、`nandina/scene/scene_tree.hpp`。

### 3.1 命中测试、捕获与冒泡

指针类事件（点击、移动、滚轮）先通过 `NanSceneTree::hit_test(world_point)` 确定最深可见命中节点：

- 子节点按 `subtree_z_index_hint()` 从高到低（相同 z 值则后添加者在最前）自前向后遍历。
- 经过 `LayerStack` 时尊重每层的输入模式（`block_below` 层会阻断穿透到下方图层，祖先节点不会再报告命中）。
- 启用裁剪的控件会在世界坐标裁剪盒外直接剪枝子树。

确定目标节点 `target` 后（键盘与文本事件的目标为当前 `focused_node()`），事件沿「根节点 ↔ 目标节点」路径分两阶段分发：

```text
                捕获阶段（on_input_capture）
  root ─────────> ancestor ─────────> parent ─────────> target
                                                          |
  root <───────── ancestor <───────── parent <───────── target
                目标与冒泡阶段（on_input）
```

**分发与消费契约**：

1. **消费语义**：在捕获阶段或冒泡阶段的任意节点上，只要回调返回 `true` 或调用 `event.accept()`，事件即刻终止传播，后续节点不再收到该事件。
2. **适用分工**：容器拦截快捷键或观察后代交互（例如 `FocusScope` 截获 `Tab` 键、浮层监测点击）使用 `on_input_capture(event)`；控件自身处理点击与按键使用 `on_input(event)`。
3. **路径保活安全**：分发开始前，`NanSceneTree` 会对整条路径上的所有节点加引用保活直到本次分发返回。即使某个回调在内部关闭了弹窗、切换了页面或卸载了当前节点，也不会出现返回到已析构对象的悬垂问题。
4. **鼠标按下才切换焦点**：`dispatch_mouse_button` 仅在 `Action::press` 时建立 `InputModality::pointer` 并执行聚焦，**不在 `Action::release` 时重新聚焦**——这样按下时弹出的下拉菜单或浮层不会被松手瞬间意外抢走焦点而立刻关闭。

### 3.2 指针捕获（`set_pointer_capture`）

拖拽滑块、拉动分栏手柄（`Resizable`）或框选文本时，光标很容易移出控件矩形。此时控件可在收到鼠标按下后请求指针捕获：

- `tree->set_pointer_capture(node)`：将该节点设为捕获目标（节点须在树内、可见且所在图层允许输入）。
- 捕获生效期间，后续 `MouseMoveEvent` 与 `MouseButtonEvent` 会直接路由到捕获节点（并沿其祖先链冒泡），即便光标已经移到控件区域之外。
- 收到鼠标释放事件（`Action::release`）并完成分发后，场景树会自动清空指针捕获；控件也可在取消拖拽时主动调用 `tree->release_pointer_capture(this)`。
- 若捕获节点被移除出树、隐藏或所在图层被禁用，捕获会自动释放，绝不向离树节点继续投递输入。

### 3.3 悬停状态机

每次 `dispatch_mouse_move` 或树结构发生变更（如删除节点、切换根节点、提交延迟变更）时，`NanSceneTree` 都会重新计算最深命中节点并同步悬停状态：

- 仅当新旧悬停节点不同，才计算两者的**最低公共祖先（LCA）**。
- 先从旧悬停节点向上冒泡 `MouseLeaveEvent` 至 LCA（不含 LCA），再从新悬停节点向上冒泡 `MouseEnterEvent` 至 LCA（不含 LCA）；留在共享祖先链上的容器不会收到多余的进出抖动。
- 重入保护：若在 `MouseLeaveEvent` 回调中移除了新目标或引发新一轮悬停变更，旧过渡不会再向失效目标误发 `MouseEnterEvent`。

### 3.4 C++26 示例：捕获阶段监听 + 指针捕获拖拽

```cpp
#include <nandina/scene/control.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/scene_tree.hpp>

class DragKnob final: public nandina::scene::NanControl {
public:
    auto on_input(nandina::scene::InputEvent& event) -> bool override {
        using namespace nandina::scene;
        switch (event.type()) {
            case EventType::mouse_button: {
                auto& mb = static_cast<MouseButtonEvent&>(event);
                if (mb.button() != MouseButtonEvent::Button::left) {
                    return false;
                }
                if (mb.is_pressed()) {
                    dragging_ = true;
                    drag_start_x_ = mb.screen_pos().get_x();
                    if (auto* tree = get_tree()) {
                        tree->set_pointer_capture(this);
                    }
                    event.accept();
                    return true;
                }
                if (dragging_) {
                    dragging_ = false;
                    if (auto* tree = get_tree()) {
                        tree->release_pointer_capture(this);
                    }
                    event.accept();
                    return true;
                }
                return false;
            }
            case EventType::mouse_move: {
                if (!dragging_) {
                    return false;
                }
                auto& mm = static_cast<MouseMoveEvent&>(event);
                offset_x_ = mm.screen_pos().get_x() - drag_start_x_;
                mark_paint_dirty();
                event.accept();
                return true;
            }
            default:
                return false;
        }
    }

private:
    bool dragging_ = false;
    float drag_start_x_ = 0.0F;
    float offset_x_ = 0.0F;
};
```

---

## 4. 焦点模型、提示策略与浮层焦点陷阱

相关头文件：`nandina/scene/focus_hint.hpp`、`nandina/scene/node.hpp`、`nandina/scene/node2d.hpp`、`nandina/scene/scene_tree.hpp`。

### 4.1 焦点资格、委托与请求接口

- **`NanNode::is_focusable()`**：声明节点是否可持有焦点（默认 `false`；交互控件在非 `disabled` 且可见时返回 `true`）。
- **`NanNode::focus_delegate()`**：当点击落在当前节点或其子树上、且节点本身不可聚焦时，场景树沿着祖先链向上查找焦点目标，若遇到非空 `focus_delegate()` 则将焦点交给委托目标。常见于两类场景：
  1. 浮层内容挂在独立 `OverlayHost` 图层中，点击浮层条目时通过委托指向归属控件，避免误判宿主失焦。
  2. 复合组件（如 `Combobox`）将外层点击或无障碍 `Action::focus` 委托到内嵌的 `TextField`。
- **`NanNode2D::request_focus()`**：推荐的应用侧聚焦入口。节点已在树中时安排在当前布局完成后聚焦；**即使在构建期（离树状态）调用也会记住请求，并在下一次入树布局完成后自动获得焦点**。
- **`NanSceneTree` 焦点控制接口**：
  - `set_focus(node)` / `set_focus(node, FocusRequestContext)`：立即转移焦点（传 `nullptr` 清空焦点），并按 LCA 顺序派发 `FocusLeaveEvent` 与 `FocusEnterEvent`。
  - `focus_next()` / `focus_previous()`：按深度优先前序遍历全树可聚焦节点循环切换焦点（自动跳过隐藏或禁用输入的图层）。
  - `focus_first_within(scope[, context])`、`focus_next_within(scope)`、`focus_previous_within(scope)`：限定在指定子树内循环导航。

### 4.2 上下文感知的焦点提示策略

焦点提示（例如焦点环、编辑高亮边框）由 `NanSceneTree::should_show_focus_hint()` 统一决策，涉及三个类型：

- **`InputModality`**：`unknown`（尚无交互历史）、`pointer`（指向定位）、`keyboard`（键盘导航/操作）。
- **`FocusHintRequirement`**：`context_dependent`（默认，用于普通按钮、复选框等）、`always_required`（用于可编辑及只读可选择文本框，如 `TextField`、`TextArea`）。
- **`FocusRequestReason`**：`programmatic`、`pointer`、`navigation`、`restore`、`popup`、`accessibility`。

**完整决策优先级（由高到低）**：

| 优先级 | 条件 | `should_show_focus_hint()` 结果 | 说明 |
| --- | --- | --- | --- |
| 1 | `focused_node() == nullptr` 或 `!window_active()` | `false` | 窗口失活时暂停所有活动焦点提示，但**保留合法逻辑焦点**；重新激活窗口时恢复计算且不重发 `FocusEnterEvent` |
| 2 | `focus_hint_always_visible() == true`（用户偏好） | `true` | 在活动窗口内强制显示焦点提示 |
| 3 | 目标 `focus_hint_requirement() == FocusHintRequirement::always_required` | `true` | **为什么输入框鼠标点击也始终显示焦点提示**：用户必须清楚知道光标与键盘输入将落入哪个输入框 |
| 4 | `input_modality() != InputModality::pointer` | `true` | 涵盖 `keyboard` 与 `unknown`（尚无历史时默认显示，避免首帧程序化聚焦对键盘用户不可见） |
| 5 | `input_modality() == InputModality::pointer` | `false` | **为什么按钮在鼠标点击时不显示焦点环**：鼠标点击已具备明确指向反馈，无需持续残留导航焦点环 |

**哪些事件会更新 `InputModality`**：

- **切换到 `pointer`**：鼠标按下（`MouseButtonEvent::Action::press`），以及显式携带 `FocusRequestReason::pointer` 或 `modality = pointer` 的聚焦请求。
- **切换到 `keyboard`**：按下或重复 `Tab`、方向键、`Home`、`End`、`PageUp`、`PageDown`、`Enter`、`Space`、`Escape`，以及 `focus_next`/`focus_previous`/带 `FocusRequestReason::navigation` 的请求。
- **保持不变（被动事件）**：鼠标移动、悬停、滚轮、单独修饰键、普通字符键、已提交文本（`TextInputEvent`）、窗口激活/失活，以及携带 `programmatic` / `restore` / `popup` / `accessibility` 且未覆盖 `modality` 的请求。

**关键实现保证**：

- **纯提示切换仅标 `DirtyFlags::paint`**：当焦点目标未变、仅因交互模态切换导致 `should_show_focus_hint()` 翻转时（例如先用鼠标点了按钮、随后按下 `Space` 或方向键），场景树只对焦点节点标记绘制脏位，**绝不触发布局重算或无障碍语义树重建**。
- **委托绘制容器**：对于焦点停在容器自身、提示画在内部活动项上的组件（如 `Tabs`），可使用 `tree->focus_hint_context_visible()` 查询窗口活动与模态条件。

### 4.3 浮层焦点陷阱与关闭恢复（`FocusScope`）

所有模态与弹出式浮层组件——包括 [Dialog](../components/dialog.md)、[AlertDialog](../components/alert_dialog.md)、[Sheet](../components/sheet.md)、[Popover](../components/popover.md)、[DropdownMenu](../components/dropdown_menu.md)、[Combobox](../components/combobox.md) 与 [CommandPalette](../components/command_palette.md)——内部均通过焦点作用域（`FocusScope`）自动提供一致的键盘与焦点闭环：

1. **打开时记录并聚焦**：浮层进入场景树并完成 `on_ready()` 时，弱引用保存打开前位于作用域外部的 `previous_focus_`，再以 `FocusRequestReason::programmatic` 聚焦浮层内首个可聚焦控件（保持触发打开时的交互模态，不伪造键盘交互）。若浮层内容中没有任何可聚焦控件，作用域自身作为兜底承接焦点，保证 `Escape` 等按键依然可达。
2. **打开期间限制 Tab 循环**：作用域在 `on_input_capture` 中截获 `Tab` 与 `Shift+Tab`，调用 `focus_next_within(*this)` / `focus_previous_within(*this)`，防止焦点逃逸到被遮罩挡住的背景页面。
3. **关闭时按最新模态恢复焦点**：浮层退出场景树且当前焦点仍在作用域内部时，若原先保存的触发控件依然存活且可聚焦，以 `FocusRequestReason::restore` 将焦点归还给它。由于 `restore` 沿用关闭瞬间的最新 `InputModality`，因此**即使用鼠标打开弹窗，只要用户按下 `Escape` 关闭，触发按钮恢复焦点时也会立即呈现清晰的键盘焦点环**；若打开前的目标在浮层打开期间已被销毁或禁用，场景树会安全忽略恢复，绝不产生悬垂焦点。

---

## 5. 漫游焦点（`RovingFocus`）与组件键盘模式

相关头文件：`nandina/widget/roving_focus.hpp`；延伸阅读：[选择与导航的键盘模型](../components/selection_and_navigation.md)。

当一组同类交互条目（单选组、标签栏、开关按钮组、下拉选项列表）需要「方向键在组内移动、Tab 跳出整组」时，组件复用 `widget::RovingFocus` 协调器。它只维护按视觉顺序编号的索引与导航意图（`Intent`），不持有控件指针，因此成员增删不会残留悬垂引用。

### 5.1 两个正交决定与三种 `RovingMovement` 模式

方向键命中后，`RovingFocus::Intent` 给出目标 `index` 以及两个独立布尔决定：

- `move_widget_focus`：容器是否将场景树焦点移到目标成员。
- `selection_follows_focus`：容器是否同步把选中值切到目标成员。

| `RovingMovement` 模式 | `move_widget_focus` | `selection_follows_focus` | 代表组件 |
| --- | --- | --- | --- |
| `focus_and_selection` | 是 | 是 | [RadioButton / RadioGroup](../components/radio_button.md)（焦点与选中值同步移动） |
| `focus_only` | 是 | 否 | [ToggleGroup](../components/toggle_group.md)（方向键仅移动焦点，`Enter`/`Space` 才改状态） |
| `selection_only` | 否 | 是 | [Tabs](../components/tabs.md)、[Select](../components/select.md) 弹出列表（焦点留在容器，活动/预览项移动） |

### 5.2 方向过滤、程序化步进与 Typeahead

- **`RovingOrientation`**：`vertical`（仅响应 `Up`/`Down`）、`horizontal`（仅响应 `Left`/`Right`）、`both`（四向全响应）；`Home` / `End` / `PageUp` / `PageDown` 跳转首尾可聚焦成员。
- **不越权消费确认键**：`Enter`、`Space`、`Escape`、`Tab` 一律返回 `std::nullopt`，留给组件自己处理确认、取消或作用域切换。
- **边界环绕**：默认 `set_loop(true)`，可在末尾与首位之间循环；调用 `set_loop(false)` 则在边界停止。
- **程序化步进 `step(int delta)`**：`delta < 0` 上一项、`delta > 0` 下一项，遵守同样的环绕与跳过不可聚焦项规则，适合语义动作或外部命令调用，无需伪造键码。
- **Typeahead 前缀匹配**：通过 `handle_text(TextInputEvent)` 累积输入前缀，从当前项之后匹配成员标签；若累积前缀无匹配则自动回退为单字符重查；连续按键间隔超过 `typeahead_timeout`（默认 `0.5` 秒，由容器在 `on_process(dt)` 中调用 `advance_time(dt)` 驱动）后清空缓冲。

### 5.3 C++26 接入模式示例

```cpp
#include <nandina/scene/input_event.hpp>
#include <nandina/widget/roving_focus.hpp>

void configure_roving_group(nandina::widget::RovingFocus& roving, const std::vector<std::string>& items) {
    roving.set_orientation(nandina::widget::RovingOrientation::vertical);
    roving.set_movement(nandina::widget::RovingMovement::selection_only);
    roving.set_loop(true);
    roving.sync(
        items.size(),
        [](std::size_t /*index*/) { return true; }, // 返回该项是否未禁用且可聚焦
        [&items](std::size_t index) -> std::string_view { return items[index]; }
    );
}
```

---

## 6. 文本输入会话与平台 IME

相关头文件：`nandina/scene/text_input_service.hpp`、`nandina/scene/scene_tree.hpp`、`nandina/widget/text_field.hpp`。

### 6.1 会话生命周期与唯一投递通路

NandinaUI 通过窗口注入的 `scene::ITextInputService` 与场景树内嵌的会话管理器，为所有文本编辑控件提供统一且平台中立的 IME 协议：

```text
焦点进入非只读 ITextInputTarget（且 window_active == true）
  │
  ├─> NanSceneTree 分配新单调会话号 TextInputSession{id}
  ├─> service->begin_session({session, purpose, multiline})
  ├─> 每帧布局后：update_text_input_area(world_to_window, window)
  │       └─> 经 text_input_caret_rect() 上报候选窗定位矩形
  │
  ├─> 平台回报事件（经 service 标注当前 session 后发往 sink）：
  │       ├─ composition_updated   -> target->text_input_set_composition(...)
  │       ├─ composition_committed -> target->text_input_commit(...)
  │       └─ composition_cancelled -> target->text_input_cancel_composition()
  │
焦点离开 / 窗口失活 / 服务解绑 / 目标失效
  │
  └─> target->text_input_cancel_composition() + service->end_session(session, reason)
```

**关键安全机制**：

1. **会话身份双重校验**：所有从平台回传的组合与提交事件都携带 `TextInputSession`，场景树同时核对「会话 ID 与当前活动会话一致」且「目标节点仍是当前 `focused_node()`」。切换输入框或失活后迟到的旧会话事件会被直接丢弃，**绝不会串写到新输入框中**。
2. **提交文本唯一路径**：有活动文本会话时，平台提交文本只经由 `ITextInputService → sink → target->text_input_commit()` 投递；无活动会话时才回退到传统 `TextInputEvent` 派发（供 `RovingFocus` typeahead 等非编辑场景使用）。同一条提交绝不会被重复插入两次。

### 6.2 `ITextInputTarget` 协议与光标输入区

需要原生 IME 支持的自定义编辑控件只需在 `NanNode::text_input_target()` 中返回实现 `ITextInputTarget` 的对象：

| 方法 | 作用 |
| --- | --- |
| `text_input_purpose()` | 申报输入用途（默认 `TextInputPurpose::text`） |
| `text_input_multiline()` | 是否为多行编辑器（`TextField` 返回 `false`，`TextArea` 返回 `true`） |
| `text_input_read_only()` | 只读返回 `true` 时，场景树不会为其开启文本输入会话 |
| `text_input_caret_area()` | 返回编辑目标局部逻辑坐标下的光标矩形 |
| `text_input_set_composition(text, start, end)` | 设置 inline 预编辑字符串与选区；`start`/`end` 为 **Unicode 码点左闭右开区间** `[start, end)` |
| `text_input_commit(text)` | 提交最终文本到编辑器正文 |
| `text_input_cancel_composition()` | 清空当前未提交的预编辑文本并恢复正文视图 |

自定义控件在只读状态、输入用途或多行设置实际改变后，可调用受保护的 `NanNode::notify_text_input_config_changed()`。只对当前焦点生效。内置 `TextField` 和 `TextArea` 的 `set_read_only()`、`set_input_purpose()` 已自动处理。会话切换会取消未提交的预编辑文本，保留已提交内容和逻辑焦点。

**Inline 预编辑与光标输入区定位**：

- 内置 `TextField` 与 `TextArea` 将正文与当前预编辑文本合成为视觉文本实时排版，为预编辑区间绘制下划线，并在输入期间自动隐藏占位符。
- 每次布局完成后，窗口宿主调用 `NanSceneTree::update_text_input_area(world_to_window, window)`：场景树先通过 `NanNode::text_input_caret_rect()` 取得经过内边距、居中与滚动偏移换算后的节点局部光标矩形，再经节点全局变换与视口映射转成窗口客户区**逻辑坐标**交给服务，由平台适配层在调用原生 IME API 前按 DPI 比例折算为系统坐标，确保系统输入法候选窗准确跟随光标位置（包含滚动与高 DPI 缩放场景）。

### 6.3 `TextInputPurpose` 与密码安全边界

```cpp
enum class TextInputPurpose : std::uint8_t {
    text,     // 普通文本
    password, // 密码（触发平台密码输入策略 + 视觉与语义掩码）
    email,    // 电子邮件
    number,   // 数字
};
```

- **平台提示而非业务校验器**：`TextInputPurpose` 在 `begin_session` 时作为快照传递给系统输入法与软键盘提示，不会替代应用层的表单格式校验；控件应在获得焦点前完成配置。
- **`password` 安全边界**：
  - 视觉渲染层将已输入字符按字素簇折叠为 `U+2022`（`•`），隐藏真实字符。
  - 无障碍语义树的 `Properties::value` **只对外发布掩码文本**，绝不向辅助技术快照泄露明文密码。
  - 预编辑期间语义快照保留已提交态；原始明文只保留在控件内部值与显式 `on_change` / `on_submit` 回调中。

### 6.4 能力位与诚实的请求结果

平台能力通过 `TextInputCapabilities` 位掩码查询（`has_capability(caps, wanted)`）：

- `composition`（IME 组合预编辑）
- `input_area`（候选窗光标区域定位）
- `soft_keyboard`（软键盘显隐请求）
- `visibility_feedback`（软键盘实际可见性回报）
- `occlusion`（软键盘遮挡区域）

每次请求返回 `TextInputRequestResult`：`accepted`（平台已接受请求，不代表软键盘已立刻可见）、`unsupported`（平台无该能力）、`unavailable`（无活动会话或服务未连接）、`rejected`（参数非法或平台拒绝）。在桌面平台上不支持软键盘或遮挡查询时，框架会如实返回 `unsupported`，从不伪装为「已隐藏」或「零遮挡」。

### 6.5 C++26 示例：配置密码输入框与自动聚焦

```cpp
#include <nandina/scene/text_input_service.hpp>
#include <nandina/widget/text_field.hpp>

auto create_password_field() -> std::shared_ptr<nandina::widget::TextField> {
    auto field = nandina::widget::TextField::create("", "请输入密码");
    field->set_input_purpose(nandina::scene::TextInputPurpose::password);
    field->set_caret_blink(true);
    field->set_on_submit([](std::string_view /*secret*/) {
        // 仅在显式业务回调中消费明文；切勿记录到明文日志
    });
    // 可在挂载前调用，入树布局完成后自动获得焦点并建立密码输入会话
    field->request_focus();
    return field;
}
```

---

## 7. 无障碍语义树与语义动作契约

相关头文件：`nandina/semantics/semantics.hpp`、`nandina/scene/node.hpp`、`nandina/scene/scene_tree.hpp`。

### 7.1 语义快照树与更新机制

`NanSceneTree` 按需维护一棵平台中立的无障碍语义快照树（`semantics::Tree`）：

- 任何影响语义角色、文本、状态、层级或几何边界的变化都会调用 `mark_semantics_dirty()`。
- 调用 `tree.update_semantics()` 时，若脏位为真，则自顶向下构建只读快照 `semantics::Node` 树、应用 `set_semantics_transform(...)` 坐标变换、递增 `semantics_tree().revision` 并清除脏位。
- 可通过 `tree.semantics_tree().find(semantics_id)` 按稳定的 `SemanticsId`（`std::uint64_t`）查询节点快照。

### 7.2 全部 33 个冻结 `semantics::Role` 分类速查

NandinaUI 1.0 冻结了 **33** 个 `semantics::Role` 枚举值，可通过 `semantics::role_name(role)` 获取标准连字符名称：

#### 结构与通用（2 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::none` | `"none"` | 纯布局或装饰节点；在 `Composition::automatic` 下不暴露自身，其语义子节点直接提升给父级 |
| `Role::generic` | `"generic"` | 显式暴露（`Composition::expose`）但未指定具体语义角色的容器 |

#### 文本与状态展示（3 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::static_text` | `"static-text"` | 静态文本展示（[Label](../components/label.md)、[Badge](../components/badge.md)） |
| `Role::progress_bar` | `"progress-bar"` | 进度指示器（[ProgressBar](../components/progress_bar.md)、[Spinner](../components/spinner.md)） |
| `Role::alert` | `"alert"` | 内联状态提示与告警横幅（[Alert](../components/alert.md)） |

#### 按钮与开关类操作（4 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::button` | `"button"` | 标准可点击按钮（[Button](../components/button.md)、[Chip](../components/chip.md) 可移除项、折叠触发器） |
| `Role::toggle` | `"toggle"` | 二态按压切换按钮（[Toggle](../components/toggle.md)，语义区别于复选框与开关） |
| `Role::checkbox` | `"checkbox"` | 复选框，支持勾选与 `mixed` 不确定态（[Checkbox](../components/checkbox.md)） |
| `Role::switch_control` | `"switch"` | 开关控件（[Switch](../components/switch.md)） |

#### 表单输入与选择（4 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::text_field` | `"text-field"` | 单行与多行文本输入框（[TextField](../components/text_field.md)、[TextArea](../components/text_area.md)） |
| `Role::combobox` | `"combobox"` | 可选或可搜索下拉组合框（[Select](../components/select.md)、[Combobox](../components/combobox.md)） |
| `Role::radio` | `"radio"` | 互斥单选项（[RadioButton](../components/radio_button.md)） |
| `Role::slider` | `"slider"` | 连续或步进数值滑块（[Slider](../components/slider.md)、[Resizable](../components/resizable.md) 拖拽分隔手柄） |

#### 列表、表格与树集合（8 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::list` | `"list"` | 列表容器（[ListView](../components/list_view.md)） |
| `Role::list_item` | `"list-item"` | 列表项（[ListView](../components/list_view.md) 行项） |
| `Role::table` | `"table"` | 数据表格容器（[Table](../components/table.md)、[DataTable](../components/data_table.md)） |
| `Role::row` | `"row"` | 表格行 |
| `Role::column_header` | `"columnheader"` | 表格列标题（可承载排序状态与激活行为） |
| `Role::cell` | `"cell"` | 表格数据单元格 |
| `Role::tree` | `"tree"` | 层次树容器（[TreeView](../components/tree_view.md)） |
| `Role::tree_item` | `"tree-item"` | 树节点项（配合 `state.expanded` 与 `CollectionInfo::level` 表达展开与层级） |

#### 菜单体系（4 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::menu` | `"menu"` | 菜单容器表面（[DropdownMenu](../components/dropdown_menu.md)、[ContextMenu](../components/context_menu.md)） |
| `Role::menu_item` | `"menu-item"` | 菜单普通动作或子菜单项 |
| `Role::menu_item_checkbox` | `"menu-item-checkbox"` | 菜单可勾选条目 |
| `Role::menu_item_radio` | `"menu-item-radio"` | 菜单互斥单选条目 |

#### 标签页与导航地标（4 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::tab_list` | `"tab-list"` | 标签页容器（[Tabs](../components/tabs.md)） |
| `Role::tab` | `"tab"` | 单个标签项 |
| `Role::navigation` | `"navigation"` | 导航地标区域（[Breadcrumb](../components/breadcrumb.md)、[Pagination](../components/pagination.md)） |
| `Role::link` | `"link"` | 可交互导航链接（`BreadcrumbLink`） |

#### 浮层与辅助结构（4 个）

| 枚举值 | `role_name()` | 说明与代表场景 |
| --- | --- | --- |
| `Role::dialog` | `"dialog"` | 标准模态对话框或抽屉（[Dialog](../components/dialog.md)、[Sheet](../components/sheet.md)） |
| `Role::alert_dialog` | `"alertdialog"` | 断言式确认对话框，要求用户显式决策（[AlertDialog](../components/alert_dialog.md)） |
| `Role::tooltip` | `"tooltip"` | 悬浮提示气泡（[Tooltip](../components/tooltip.md)） |
| `Role::separator` | `"separator"` | 视觉与语义分隔线（[Divider](../components/divider.md)） |

### 7.3 `semantics::Properties`、`State` 与 `CollectionInfo`

每个语义节点通过 `semantics::Properties` 描述自身：

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `role` | `semantics::Role` | 33 个冻结语义角色之一 |
| `label` | `std::string` | 简洁可读的名称（辅助技术首先播报） |
| `value` | `std::string` | 当前值文本（如输入框内容、滑块数值、进度百分比；密码框只放掩码） |
| `hint` | `std::string` | 操作补充说明或占位提示 |
| `state` | `semantics::State` | 状态位集合：`focusable`、`focused`、`disabled`、`read_only`、`invalid`、`optional<bool> checked`、`bool mixed`（复选框混合态优先于 `checked`）、`optional<bool> selected`、`optional<bool> expanded` |
| `actions` | `semantics::Action` | 支持的语义动作位掩码（`none` / `activate` / `focus` / `set_value` / `increment` / `decrement`） |
| `collection` | `semantics::CollectionInfo` | 当前节点在集合或树中的位置元数据 |

**`CollectionInfo`（集合与层级成员信息）**：

- `level`：1-based 层级深度（扁平列表为 `0`）。
- `pos_in_set`：1-based 同级位置（不适用或未知为 `0`）。
- `set_size`：同级成员总数（不适用或未知为 `0`）。
- 推荐使用便捷工厂 `CollectionInfo::from_index(index, count, level = 0)`，自动将 0-based 下标安全转换为 1-based，并在空集合、越界或溢出 `uint32_t` 时回退为 `0`。

### 7.4 语义树组合模式与 `set_semantics_override(...)`

通过 `node->set_semantics_composition(semantics::Composition)` 控制节点在语义树中的呈现方式：

| 组合模式 | 行为 |
| --- | --- |
| `Composition::automatic`（默认） | 若 `role != Role::none` 则暴露本节点；否则透明跳过，将语义子节点直接挂到父节点 |
| `Composition::expose` | 强制暴露本节点（若原 `role == none` 则提升为 `Role::generic`） |
| `Composition::merge_descendants` | 将全部后代节点的 `label` / `hint`（逗号拼接）、`value`（父为空时采纳）、`actions`、`state` 与 `bounds`（并集）合并到本节点，形成单一语义叶子；**保留本节点自身的 `collection`** |
| `Composition::hidden` | 隐藏本节点及其整棵子树，不进入语义树（适合纯装饰性图标或背景元素） |

应用侧若需要为某个控件补充更明确的读屏标签（例如纯图标按钮），可调用：

- `node->set_semantics_override(semantics::Properties)`：整体替换该节点 `resolved_semantics_properties()` 返回的属性并自动标脏。
- `node->clear_semantics_override()`：撤销覆盖，恢复控件自身的 `semantics_properties()` 实现。

### 7.5 `on_semantics_action(...)` 与执行契约

外部辅助技术或测试通过 `tree.perform_semantics_action(id, ActionRequest {action, value})` 触发语义动作，遵循四条严格契约：

1. **声明与可执行性严格一致**：`perform_semantics_action` 会先刷新语义快照并校验 `supports(snapshot->properties.actions, request.action)`。控件只有在动作**当前确实可执行**时才应声明该 `Action`——例如处于 `disabled`、列表为空、或无高亮可激活条目时，必须从 `properties.actions` 中移除 `Action::activate` / `increment` / `decrement` / `set_value`。
2. **`Action::focus` 由场景树统一执行**：框架拦截 `Action::focus`，优先聚焦目标节点自身；若目标不可聚焦则自动检查其 `focus_delegate()`，委托目标可聚焦时将其设为焦点。控件只需在合适条件下声明 `Action::focus`，无需在 `on_semantics_action` 中重复实现聚焦逻辑。
3. **owner-release 安全**：执行非 `focus` 动作前，`NanSceneTree` 自动通过 `source->shared_from_this()` 保活目标节点，确保语义动作回调内同步关闭弹窗、移除自身或销毁父容器时不会发生悬垂访问。
4. **返回值语义**：动作实际完成返回 `true`，参数非法（如 `Action::set_value` 传入无法解析的数字字符串）或当前状态拒绝执行时返回 `false`。

### 7.6 C++26 示例：为自定义步进控件实现语义属性与动作

```cpp
#include <nandina/scene/control.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/semantics/semantics.hpp>

#include <algorithm>
#include <charconv>
#include <string>

class StepCounter final: public nandina::scene::NanControl {
public:
    StepCounter(int initial, int min_val, int max_val):
        value_(std::clamp(initial, min_val, max_val)),
        min_(min_val),
        max_(max_val) {}

    [[nodiscard]] auto is_focusable() const -> bool override {
        return !disabled_;
    }

    void set_disabled(bool disabled) {
        if (disabled_ == disabled) {
            return;
        }
        disabled_ = disabled;
        mark_semantics_dirty();
        mark_paint_dirty();
    }

protected:
    [[nodiscard]] auto semantics_properties() const -> nandina::semantics::Properties override {
        using namespace nandina::semantics;
        const bool is_focused = get_tree() != nullptr && get_tree()->focused_node() == this;
        Action actions = Action::none;
        if (!disabled_) {
            actions = Action::focus | Action::set_value;
            if (value_ < max_) {
                actions |= Action::increment;
            }
            if (value_ > min_) {
                actions |= Action::decrement;
            }
        }
        return Properties {
            .role = Role::slider,
            .label = "步进计数器",
            .value = std::to_string(value_),
            .hint = "使用上下方向键或步进动作调整数值",
            .state = State {
                .focusable = !disabled_,
                .focused = is_focused,
                .disabled = disabled_,
            },
            .actions = actions,
        };
    }

    auto on_semantics_action(const nandina::semantics::ActionRequest& request) -> bool override {
        using nandina::semantics::Action;
        if (disabled_) {
            return false;
        }
        switch (request.action) {
            case Action::increment:
                if (value_ >= max_) {
                    return false;
                }
                ++value_;
                mark_semantics_dirty();
                mark_paint_dirty();
                return true;
            case Action::decrement:
                if (value_ <= min_) {
                    return false;
                }
                --value_;
                mark_semantics_dirty();
                mark_paint_dirty();
                return true;
            case Action::set_value: {
                int parsed = 0;
                const char* begin = request.value.data();
                const char* end = begin + request.value.size();
                auto [ptr, ec] = std::from_chars(begin, end, parsed);
                if (ec != std::errc {} || ptr != end) {
                    return false;
                }
                value_ = std::clamp(parsed, min_, max_);
                mark_semantics_dirty();
                mark_paint_dirty();
                return true;
            }
            default:
                return false;
        }
    }

private:
    int value_ = 0;
    int min_ = 0;
    int max_ = 100;
    bool disabled_ = false;
};
```

---

## 8. 相关文档

- [参考手册总览](README.md)
- [窗口与应用生命周期](application_and_window.md)
- [布局与尺寸模型](layout_and_constraints.md)
- [主题、设计系统与样式覆盖](theme_and_styling.md)
- [资源系统、字体与纹理缓存](resources_and_fonts.md)
- [选择与导航的键盘模型](../components/selection_and_navigation.md)
- [TextField 组件手册](../components/text_field.md) / [TextArea 组件手册](../components/text_area.md)
- [Dialog 组件手册](../components/dialog.md) / [Sheet 组件手册](../components/sheet.md) / [Popover 组件手册](../components/popover.md)
- [PointerArea 与 GestureArea 手册](../components/pointer_and_gesture_areas.md)
- [组件手册总览](../components/README.md)
- [场景实战指南](../guide/README.md)
