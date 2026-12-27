# 窗口与应用生命周期

本文系统介绍 NandinaUI 1.0 的应用启动入口、服务所有权模型、配置选项、每帧 12 阶段管线与树变更安全规则、高 DPI 坐标体系、异步调度、按需低功耗重绘以及安全关窗与异常清理语义。

---

## 1. 应用启动的三种入口层级

NandinaUI 提供由简入繁的三层启动入口，你可以从最轻量的单函数起步，随着应用规模增长平滑演进到完整的多页路由与自定义窗口，无需重写界面代码。

| 层级 | 入口 API | 适用场景 | 提供的能力 |
| --- | --- | --- | --- |
| **层级 1：快速单页** | `app::run(RunConfig, Factory)` | 原型验证、单视图桌面小工具 | 只需传入接收 `widget::BuildContext&` 的 lambda；自动初始化应用与默认窗口 |
| **层级 2：页面路由入口** | `app::run<PageT>(RunConfig)` / `app.run_page<PageT>(...)` | 结构清晰的单页或即将扩展多页的应用 | 首页即标准 `Page<Params>`，直接获得 `PageContext`、`AsyncScope` 与 `Navigation` |
| **层级 3：手动编排** | `NanApplication` + `NanWindow` 子类 | 真实多页桌面应用、需要全局 Store / 外壳 / 样式加载 / 自定义帧钩子 | 完整掌控应用级服务、路由表 `use_routes()`、持久外壳 `set_shell()`、帧钩子与错误界面 |

### 层级 1：快速单页函数式入口

适合把注意力全部放在界面本身的小程序。工厂函数返回任意 `NanNode2D` 构建器或 `std::shared_ptr<scene::NanNode2D>` 即可：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/widget/controls.hpp>

using namespace nandina;

auto main() -> int {
    return app::run(
        app::RunConfig {
            .id = "com.example.hello",
            .window = {
                .title = "Hello NandinaUI",
                .width = 640,
                .height = 420,
            },
        },
        [](widget::BuildContext& ui) {
            auto& clicks = ui.signal<int>(0);
            auto& label = ui.computed([&clicks] {
                return "Clicked " + std::to_string(clicks.get()) + " times";
            });

            return ui.center()
                .child(
                    ui.column()
                        .gap(12.0F)
                        .child(ui.make<widget::Label>(label))
                        .child(ui.make<widget::Button>("Increment").on_click([&clicks] {
                            clicks.set(clicks.get() + 1);
                        }))
                )
                .build();
        }
    );
}
```

### 层级 2：类型化页面入口（推荐默认起步）

将首屏实现为 `app::Page<>`（默认参数为 `app::NoParams`），未来随时可以无缝迁入多页路由表。如果首屏需要强类型初始参数，可先构造 `NanApplication` 再调用 `app.run_page<MyPage>(window_config, params)`：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/widget/controls.hpp>

using namespace nandina;

class HomePage final: public app::Page<> {
public:
    auto build(app::PageContext& ctx) -> widget::View override {
        auto ui = ctx.ui();
        return ui.center()
            .child(ui.make<widget::Label>("Welcome to HomePage"))
            .build();
    }
};

auto main() -> int {
    return app::run<HomePage>(app::RunConfig {
        .id = "com.example.home",
        .window = {.title = "Home", .width = 960, .height = 640},
    });
}
```

### 层级 3：手动编排 `NanApplication` + `NanWindow` 子类

当你需要挂载应用级 `NanStore`、加载外部样式/资源包、声明多页 `Routes`、搭建常驻导航外壳 `set_shell()`，或覆写 `on_setup()` / `on_frame()` / `on_teardown()` / `on_error()` 时，使用显式编排模式：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/widget/controls.hpp>

using namespace nandina;

class AppStore final: public app::NanStore {
public:
    explicit AppStore(reactive::Graph& graph): username(graph, "Guest") {}
    reactive::Signal<std::string> username;
};

class OverviewPage final: public app::Page<> {
public:
    auto build(app::PageContext& ctx) -> widget::View override {
        auto ui = ctx.ui();
        auto& store = ctx.store<AppStore>();
        return ui.padding(foundation::NanInsets::all(24.0F))
            .child(ui.make<widget::Label>(store.username))
            .build();
    }
};

class SettingsPage final: public app::Page<> {
public:
    auto build(app::PageContext& ctx) -> widget::View override {
        auto ui = ctx.ui();
        return ui.padding(foundation::NanInsets::all(24.0F))
            .child(ui.make<widget::Label>("Settings"))
            .build();
    }
};

class MainWindow final: public app::NanWindow {
public:
    using NanWindow::NanWindow;

protected:
    void on_setup() override {
        auto& router = use_routes(app::Routes {
            app::route<OverviewPage>({.address = "overview", .title = "Overview"}),
            app::route<SettingsPage>({.address = "settings", .title = "Settings"}),
        });

        set_shell([](app::ShellContext& shell) -> widget::View {
            auto ui = shell.ui();
            auto nav = shell.navigation();
            auto sidebar = ui.column().gap(8.0F).width(180.0F);
            for (const auto* entry: shell.routes().nav_entries()) {
                const auto key = entry->page_key;
                sidebar.child(
                    ui.make<widget::Button>(entry->options.title)
                        .on_click([nav, key] { (void)nav.navigate_to(key); })
                );
            }
            return ui.row()
                .child(ui.padding(foundation::NanInsets::all(12.0F)).child(std::move(sidebar)))
                .child(ui.expanded().child(shell.outlet()))
                .build();
        });

        (void)router.start<OverviewPage>();
    }

    void on_error(std::exception_ptr error) override {
        // 可在此接入自定义错误提示；默认实现会记录 error 日志并保留当前页面不变
        NanWindow::on_error(std::move(error));
    }
};

auto main() -> int {
    auto config = app::NanApplicationConfig::for_process("com.example.workbench");
    app::NanApplication application(std::move(config));
    application.use_store<AppStore>();

    MainWindow window(application, app::WindowConfig {
        .title = "Workbench",
        .width = 1100,
        .height = 700,
    });
    return application.run(window);
}
```

---

## 2. 服务所有权模型（无全局单例）

NandinaUI 刻意**不提供全局单例**（没有隐藏的 `App::instance()`）。所有核心服务都拥有明确的生命期归属，并沿着 **应用 → 窗口 → 上下文视图** 逐层向下传递：

```mermaid
flowchart TD
    App["NanApplication (进程级)"]
    Win["NanWindow (窗口级)"]
    PC["PageContext (单页构建期)"]
    SC["ShellContext (持久外壳构建期)"]
    BC["BuildContext (组件树构建期)"]

    App -->|"长生命周期服务引用"| Win
    Win -->|"经 NanRouter 组合注入"| PC
    Win -->|"经 set_shell() 组合注入"| SC
    PC -->|"ctx.ui()"| BC
    SC -->|"shell.ui()"| BC
```

### 2.1 两级所有权划分

| 归属层 | 持有的核心服务 | 生命周期说明 |
| --- | --- | --- |
| **`NanApplication`（进程级）** | `reactive::Graph`、`theme::ThemeManager`、应用字体族服务（`register_font_family`）、`resource::ResourceManager` 及挂载后端、`render::IImageDecoder`（默认内置 CPU stb 解码器）、`UiDispatcher`、`BackgroundExecutor`、可选 `NanStore`、系统偏好同步状态 | 覆盖整个进程运行期；**必须比任何窗口和控件存活更久**（控件卸载时需回访 `Graph` 销毁 `Effect`） |
| **`NanWindow`（窗口级）** | `scene::NanSceneTree`、`scene::OverlayHost`（始终为场景树根）、`widget::DragController`、可选 `NanRouter` 与 `shell_scope_`、`IPlatformWindow`、`render::IRenderDevice`、`render::TextureCache`、窗口级默认文本管线与不透明 `text::FontContext`、剪贴板适配器 | `open()` 时创建 GPU 设备、纹理与字形缓存；`close()` 时先卸载场景树再销毁渲染设备 |

### 2.2 上下文下发分工

- **`PageContext`（页面构建期）**：由路由在构建页面时传入 `Page::build(PageContext&)`，聚合了应用级与窗口级服务：`ui()`、`navigation()`、`store<StoreT>()`、`async_scope()`、`dispatcher()`、`resources()`、`theme_manager()`、`overlay_host()`、`defer_section()`。
  > **生命周期铁律**：`PageContext` 是栈上临时参数，**严禁在按钮回调或异步闭包中按引用捕获 `PageContext`**。需要跳转页面时请按值拷贝 `ctx.navigation()`；需要后台任务时使用 `ctx.async_scope()`。
- **`ShellContext`（持久外壳期）**：由 `NanWindow::set_shell()` 提供，暴露 `ui()`、`navigation()`、`outlet()`（页面挂载出口）、`routes()`（只读路由表）、`current_page()`（响应式 `Signal<PageKey>&`，驱动导航高亮）与 `overlay_host()`。
- **`BuildContext`（组件层轻量值）**：由 `ctx.ui()` 或 `shell.ui()` 构造，携带当前 `ReactiveScope`、`Graph`、`ThemeManager`、`ResourceManager*`、`OverlayHost*`、`DragController*` 及全部声明式布局/组件工厂方法。

---

## 3. 配置参考：`NanApplicationConfig` 与 `WindowConfig`

### 3.1 `NanApplicationConfig`

位于 `<nandina/app/application_config.hpp>`。通常建议使用 `NanApplicationConfig::for_process("com.example.app")` 生成，它会自动探测当前可执行文件路径并采集平台标准目录环境变量（Linux 遵循 XDG 规范，Windows 映射到 `USERPROFILE`/`APPDATA`/`LOCALAPPDATA`）。

| 字段 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `application_id` | `std::string` | `""` | 应用唯一标识，同时用作默认日志名与平台资源目录标识 |
| `executable_path` | `std::filesystem::path` | 空路径 | 当前可执行文件路径（`for_process()` 自动填充） |
| `environment` | `std::map<std::string, std::string, std::less<>>` | 空 | 资源定位器使用的环境变量表（`for_process()` 自动采集） |
| `resource_package` | `std::string` | `""`（空） | 相对于资源根的资源包文件名。**默认为空：启动不自动查找或打开资源包**；需要自动加载构建/打包的 `.db` 包时显式设为 `"resources.db"`，或改用 `app.mount_resource_backend(...)` 手动挂载 |
| `default_font_policy` | `DefaultFontPolicy` | `DefaultFontPolicy::system` | 默认字体解析策略：`system` 自动发现系统/桌面默认 UI 与等宽字体（250 KB 内嵌字体留在回退链尾）；`legacy_builtin` 固定使用内嵌字体与目录 CJK 回退，不读取桌面设置（适用于单元测试与视觉回归基线） |

> **提示**：无参构造 `NanApplication{}` 同样使用 `DefaultFontPolicy::system`；仅当需要确定性渲染基线时才显式指定 `DefaultFontPolicy::legacy_builtin`。若配置了 `resource_package`，应用在查找包时会自动识别开发构建目录下的 `resource-location.json`（支持相对路径可重定位），若元数据指向的旧绝对路径在目标机不存在，会自动回落加载同目录本地包。

### 3.2 `WindowConfig`

位于 `<nandina/app/window_config.hpp>`。所有字段均有合理的桌面默认值，标准窗口可直接传 `WindowConfig{}`。

| 字段 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `title` | `std::string` | `"Nandina"` | 窗口标题 |
| `width` / `height` | `int` | `1100` / `700` | 窗口初始尺寸（**逻辑单位 DIP**，非物理像素） |
| `target_fps` | `int` | `60` | 目标帧率（主要在 `continuous` 或无 VSync 场景作为节拍参考） |
| `decorated` | `bool` | `true` | 是否显示系统原生标题栏与窗口边框；设为 `false` 可创建无边框窗口 |
| `resizable` | `bool` | `true` | 是否允许用户拖拽调整窗口大小 |
| `msaa` | `bool` | `true` | 是否请求 4x MSAA 抗锯齿 |
| `vsync` | `bool` | `true` | 是否开启垂直同步 |
| `high_dpi` | `bool` | `true` | 是否按系统显示倍率缩放原生窗口与帧缓冲；设为 `false` 固定 1×（用于测试与确定性截图） |
| `background` | `std::optional<NanColor>` | `std::nullopt` | 帧清屏背景色；`nullopt` 自动实时跟随当前主题 `palette.background`（亮暗切换即时生效），显式指定则固定该色 |
| `viewport` | `std::optional<ViewportScalePolicy>` | `std::nullopt` | 可选固定设计视口缩放策略（`contain` / `cover` + 锚点）；未设置时布局直接跟随窗口逻辑尺寸 |
| `backend` | `WindowBackend` | `WindowBackend::automatic` | 平台窗口后端；有 SDL3 构建时解析为 `sdl3`（可用环境变量 `NANDINA_WINDOW_BACKEND` 覆盖），无内置后端时需在 `open()` 前通过 `set_platform_window()` 注入 |
| `frame_mode` | `FrameMode` | `FrameMode::on_demand` | 帧驱动模式：`on_demand`（默认）静止时阻塞休眠省电；`continuous` 持续逐帧渲染（适合游戏或实时可视化） |
| `gpu_power` | `GpuPowerPreference` | `GpuPowerPreference::low_power` | GPU 适配器功耗偏好：`low_power`（默认）优先低功耗核显，避免无谓唤醒独显；`high_performance` 优先独立显卡 |

---

## 4. 每帧管线 12 阶段契约与树变更安全规则

调用 `NanApplication::run(window)` 后，主循环不断重复：

```cpp
window.open();
while (!window.should_close()) {
    window.wait_if_idle();
    window.tick();
}
window.close();
```

### 4.1 每帧执行流程（12 阶段）

在每次 `NanWindow::tick()` 中，框架先重置本帧调度状态、开启响应式延迟批处理（`graph().defer_effects()`）、推进 `TextureCache::begin_frame()` 并节流轮询 OS 偏好，随后严格按以下 12 个 `scene::FramePhase` 顺序推进：

```mermaid
flowchart TD
    Pre["帧首准备: frame_time / begin_frame_schedule / defer_effects / 轮询 OS 偏好"]
    P1["1. input: 轮询并按捕获顺序派发输入事件 (合并相邻 MouseMove)"]
    P2["2. tasks: UiDispatcher::drain() 执行跨线程与延迟 UI 任务"]
    P3["3. process: SceneTree::process(dt) + NanWindow::on_frame(dt)"]
    P4["4. tree_commit: flush_tree_mutations() + flush_deferred_deletes()"]
    P5["5. physics: SceneTree::physics_step(dt)"]
    P6["6. reactive: deferred_effects.commit() 统一刷新响应式 Effect"]
    P7["7. animation: SceneTree::advance_animations(dt)"]
    SizeCheck{"窗口尺寸 > 0 ?"}
    Skip["最小化/零尺寸: 跳过布局与绘制"]
    P8["8. layout: layout_root(logical_size) 测量与排列"]
    P9["9. post_layout: flush_post_layout_actions() (可触发当帧第 2 轮 layout)"]
    P10["10. semantics: update_semantics() 更新无障碍语义树与 IME 光标区"]
    P11["11. paint: 按需重绘判定 -> begin_frame / clear / render / end_frame / present"]
    P12["12. dispose: 帧末 flush_tree_mutations() + flush_deferred_deletes()"]
    CloseCheck{"close_pending_ ?"}
    DoClose["安全执行 close()"]

    Pre --> P1 --> P2 --> P3 --> P4 --> P5 --> P6 --> P7 --> SizeCheck
    SizeCheck -->|"否"| Skip --> CloseCheck
    SizeCheck -->|"是"| P8 --> P9 --> P10 --> P11 --> P12 --> CloseCheck
    CloseCheck -->|"是"| DoClose
```

### 4.2 各阶段职责速查

| 序号 | `FramePhase` | 关键动作 | 开发者常见切入点 |
| --- | --- | --- | --- |
| 1 | `input` | 合并同帧相邻 `MouseMoveEvent`（保持跨类型事件严格相对顺序），同步视口映射并派发至命中/焦点节点 | `NanNode::on_input_capture` / `on_input`、按钮 `on_click` 等回调 |
| 2 | `tasks` | 在 UI 线程一次性执行本轮前投递到 `UiDispatcher` 的任务 | 路由导航提交、`AsyncScope` 完成回调、自定义 `dispatcher.post()` |
| 3 | `process` | 先清扫待删节点，再自顶向下遍历 `on_process(dt)`，最后调用窗口钩子 `on_frame(dt)` | 自定义控件帧逻辑、窗口子类 `on_frame(dt)` |
| 4 | `tree_commit` | 集中落地在 `process` 阶段排队的延迟树变更与销毁请求 | 由框架自动执行 |
| 5 | `physics` | 自顶向下调用 `physics_step(dt)` | 启用 `physics2d` 时的物理世界步进 |
| 6 | `reactive` | 统一提交本帧前 5 个阶段累积的响应式副作用，避免同帧内重复求值与抖动 | `reactive::Effect`、界面属性绑定更新 |
| 7 | `animation` | 推进 `AnimationHost` 中活跃的补间、弹簧与关键帧动画 | 属性过渡动画 |
| 8 | `layout` | 在输入与逻辑之后**重新采样**最新窗口尺寸，执行 `measure` + `layout_to`（消除缩放帧 1 帧错拍） | 自定义容器 `on_measure` / `on_layout` |
| 9 | `post_layout` | 执行 `tree.post_layout()` 注册的回调；若回调产生新布局失效，允许在当帧最多追加第 2 轮布局 | 依赖最终几何尺寸的滚动定位或浮层对齐 |
| 10 | `semantics` | 同步 IME 输入区（逻辑坐标）并按需重建无障碍语义树快照 | 读屏器 / 自动化测试语义树 |
| 11 | `paint` | 满足重绘条件时清屏并自顶向下遍历 `on_draw(ctx)`，最后提交呈现 | 自定义控件 `on_draw` |
| 12 | `dispose` | 落地绘制阶段产生的延迟树变更与延迟删除 | 由框架自动执行 |

### 4.3 树变更安全规则

在遍历场景树的过程中直接修改父节点的子节点数组会导致迭代器失效或悬空引用。因此，当场景树处于以下 **5 个受保护阶段**时，`tree.defers_tree_mutation()` 返回 `true`：

- `FramePhase::process`
- `FramePhase::animation`
- `FramePhase::layout`
- `FramePhase::post_layout`
- `FramePhase::paint`

不同树操作在受保护阶段的行为契约如下：

| 操作 | 遍历期（受保护阶段）的行为 | 说明与建议 |
| --- | --- | --- |
| `add_child()` / `insert_child()` / `reparent()` / `move_child()` / `replace_child()` | **自动延迟入队**，在最近的提交点落地 | 调用后立即读取 `child->parent()` 可能仍是旧值；可用 `is_reparent_deferred()` 判断 |
| `remove_child(child)` | **直接抛出 `std::logic_error`** | 因需同步返回 `std::shared_ptr<NanNode>` 所有权，无法安全延迟；遍历期禁止直接调用 |
| `remove_and_delete(child)` | 安全移除并销毁（遍历期自动延迟） | 不返回所有权，适用于无需保留节点的删除 |
| `tree.queue_delete(node)` | 安全排队，在安全点销毁（若祖先已排队则自动去重） | 节点在 `on_process` / `on_draw` 内请求销毁自身或子树的标准方式 |
| `tree.defer_tree_mutation(fn)` | 将一组复合树结构改动排到下个提交点统一执行 | 需要原子执行“摘除 + 重挂 + 状态同步”时首选 |
| `tree.post_layout(fn)` | 在 `layout` 完成后立刻执行，可安全读取最新 `rect()` / `size()` | 适合依赖布局结果的滚动定位，最多触发当帧第 2 轮布局 |

```cpp
// 在 on_process() 或自定义控件遍历回调中安全修改树结构：
void MyControl::on_process(float /*dt*/) {
    auto* tree = get_tree();
    if (!tree) {
        return;
    }

    // ❌ 错误：遍历期调用 remove_child 会抛出 std::logic_error
    // auto detached = parent()->remove_child(*this);

    // ✅ 正确 1：请求安全销毁自身
    if (expired_) {
        tree->queue_delete(*this);
        return;
    }

    // ✅ 正确 2：将需要取回所有权或成组执行的树变更延后到安全提交点
    if (needs_rebuild_) {
        needs_rebuild_ = false;
        auto self = shared_from_this();
        tree->defer_tree_mutation([self] {
            // 此处在 tree_commit 阶段执行，defers_tree_mutation() 为 false
            // 可安全执行 remove_child / add_child 等操作
        });
    }
}
```

---

## 5. 高 DPI 逻辑坐标与多显示器混合缩放契约

NandinaUI 采用彻底的**逻辑单位（DIP）作者空间**。你在代码中接触到的几乎所有尺寸和坐标都不需要手动乘以 DPI 缩放因子。

### 5.1 三层坐标空间与变换链路

```text
  逻辑坐标 (Logical DIP)
      │  × ViewportScalePolicy::scale（未配置 viewport 时恒为 1.0）
      ▼
  屏幕坐标 (Screen)
      │  × display_scale / screen_to_physical（例如 100%=1.0, 125%=1.25, 175%=1.75, 200%=2.0）
      ▼
  物理像素 (Framebuffer Pixels)
```

1. **作者全链路逻辑化**：`WindowConfig::width/height`、控件 `width/height/padding`、字体字号、鼠标指针事件坐标、无障碍语义 `bounds` 与 IME `TextInputArea` 全部使用**逻辑坐标**。
2. **渲染与文本 1:1 物理清晰度**：
   - 矢量图元与 SDF 圆角由渲染后端按 `display_scale` 放大到设备物理像素，边缘保持锐利；
   - 文本按 `逻辑字号 × logical_to_screen × screen_to_physical` 栅格化到字形图集，再按 `物理尺寸 / display_scale` 放回逻辑位置，实现 1:1 物理像素渲染而非模糊拉伸；
   - 指针点击与移动坐标由平台层除以 `content_scale` 折回逻辑空间（滚轮增量不缩放），命中区域与视觉完全一致。
3. **跨屏混合 DPI 自动适配**：
   - 当窗口在例如 `100%` 与 `200%`（或 `175%` 与 `125%`）两块不同缩放的显示器之间拖动时，窗口的**逻辑尺寸保持不变**，原生窗口与帧缓冲像素尺寸自动重算，并钳制在目标显示器可用工作区内，避免标题栏跑出屏幕。
   - 若用户拖动调整了窗口大小，新的逻辑尺寸会被记录并在跨屏后继续保持。
4. **固定 1× 确定性模式**：
   - 将 `WindowConfig::high_dpi = false` 可关闭系统内容缩放（`display_scale = 1.0`），确保布局、命中与逐像素输出跨机器完全一致，专用于自动化测试与离屏视觉基线。

### 5.2 两类正交缩放：显示 DPI vs 无障碍文字缩放

不要混淆**显示缩放**与**文字缩放**：

| 维度 | 显示 DPI 缩放（`display_scale`） | 无障碍 / 用户文字缩放（`text_scale`） |
| --- | --- | --- |
| **目的** | 适配高密度屏幕，让 16 DIP 的文字在不同 PPI 显示器上物理大小一致且清晰 | 响应用户阅读偏好，放大/缩小界面文字的逻辑字号 |
| **影响范围** | 整窗所有几何、图片与字形栅格密度 | 仅影响主题排版字号（控件随之按内容自适应撑开） |
| **来源** | 操作系统显示器缩放（自动跟随） | 操作系统辅助功能设置（Linux XDG Portal / GNOME / KDE / GTK；Windows `TextScaleFactor`），或应用手动覆盖 |
| **应用控制接口** | `WindowConfig::high_dpi` | `NanApplication::set_text_scale_override(scale, max_text_px)` |

`NanApplication` 对文字缩放的仲裁优先级固定为：**应用显式覆盖（`override`） > 操作系统偏好（`OS`） > 默认 `1.0`**。传入 `std::nullopt` 即可恢复跟随系统设置；第二个参数 `max_text_px` 可选设置字号上限（逻辑 px，`0` 表示不限制），防止极端缩放破坏紧凑布局。

---

## 6. 异步调度与按需低功耗重绘模型

### 6.1 线程规则与异步三件套

NandinaUI 遵循严格的 **单 UI 线程模型**：场景树、控件、响应式图与渲染设备只能在创建 `NanApplication` 的 UI 线程上读写（可通过 `dispatcher.is_ui_thread()` / `dispatcher.require_ui_thread()` 校验）。耗时计算或磁盘/网络 I/O 应通过以下三个组件协作完成：

| 组件 | 职责 | 关键行为 |
| --- | --- | --- |
| **`BackgroundExecutor`** | 应用级后台线程池（默认线程数 `clamp(hardware_concurrency, 1, 4)`） | 通过 `submit(task)` 投递后台工作；应用析构时自动优雅停止工作线程 |
| **`UiDispatcher`** | 线程安全的 UI 线程任务队列 | 任意线程可调用 `post(task)`，投递后自动触发平台事件唤醒休眠中的主循环；UI 线程在每帧 `tasks` 阶段执行 `drain()` |
| **`AsyncScope`** | 绑定到页面/宿主的**可取消异步作用域** | `run(work, completion)` 自动衔接后台执行与 UI 回调；支持**代次取消（Latest-wins）**与异常封箱 |

#### `AsyncScope` 的代次取消语义

每次调用 `async_scope.run(work, completion)` 都会递增内部代次号：

1. 如果前一次任务仍在后台运行，它的 `CancellationToken::stop_requested()` 立即变为 `true`；
2. 即使旧任务忽略取消信号并跑完，它的完成回调在回到 UI 线程时也会因代次过期被**自动丢弃**；
3. 当页面切换或 `AsyncScope` 析构（内部调用 `clear()`）时，所有在途任务全部作废，彻底避免访问已销毁页面状态造成的悬空引用；
4. 后台 `work` 抛出的任何异常都会被捕获并封装为 `std::expected<Result, std::exception_ptr>` 传给 UI 线程的 `completion`，不会让后台线程崩溃。

```cpp
// 在 Page::build(app::PageContext& ctx) 中发起可取消的后台加载：
auto& status = ui.signal<std::string>("Idle");
auto& async_scope = ctx.async_scope();

auto load_btn = ui.make<widget::Button>("Fetch Report").on_click([&status, &async_scope] {
    status.set("Loading...");
    async_scope.run(
        // 在 BackgroundExecutor 工作线程执行
        [](app::CancellationToken token) -> std::string {
            for (int step = 0; step < 10; ++step) {
                if (token.stop_requested()) {
                    return {};
                }
                // 模拟分块 I/O 或计算...
            }
            return "Report ready (42 rows)";
        },
        // 自动切回 UI 线程执行；若页面已切走或触发了新一轮 run()，此回调不会执行
        [&status](std::expected<std::string, std::exception_ptr> outcome) {
            if (outcome) {
                status.set(*outcome);
            }
            else {
                status.set("Failed to load report");
            }
        }
    );
});
```

### 6.2 按需低功耗重绘模型（`FrameMode::on_demand`）

桌面应用大部分时间处于静止等待状态。NandinaUI 默认启用 `FrameMode::on_demand` 与 `GpuPowerPreference::low_power`，使静止窗口几乎零 CPU/GPU 占用：

1. **静止休眠判定（`NanWindow::is_idle()`）**：仅当同时满足以下条件时，窗口进入事件休眠：
   - 窗口已打开、未请求关闭，且 `frame_mode == FrameMode::on_demand`；
   - 无首次强制渲染或脏绘制需求（`!tree.needs_paint()`）；
   - 无持续帧需求（`!tree.needs_continuous_frame()`：即无活跃动画、无待落地树变更/延迟删除/post-layout、无节点调用 `request_next_frame()`）；
   - `UiDispatcher` 无待处理任务，且 `TextureCache` 无待上传纹理。
2. **休眠与唤醒（`wait_if_idle()`）**：
   - 计算最近稀疏定时器的剩余毫秒数 `tree.next_wakeup_ms()`（若挂载了 OS 偏好来源则同时以 500 ms 节流上限约束），阻塞在 `platform->wait_events(timeout_ms)`；
   - 一旦发生键鼠输入、窗口曝光/缩放、定时器到期或后台线程调用 `UiDispatcher::post()`，主循环立刻被唤醒进入 `tick()`；
   - 从定时休眠醒来时，框架会先把真实休眠时长交给稀疏定时器推进（如光标闪烁、Tooltip 延迟），再将本帧新输入触发的过渡动画的 `frame_dt` 限制在安全步长内，避免几秒休眠时间被刚启动的动画瞬间吞掉。
3. **自定义节点如何参与按需调度**：
   - 仅视觉改变：调用 `mark_paint_dirty()` 触发单次重绘；
   - 持续逐帧动画或物理模拟：每帧在 `on_process()` 内调用 `request_next_frame()`；
   - 稀疏周期任务（例如 500 ms 刷新一次的时钟或光标闪烁）：调用 `request_wakeup_after_ms(500)`；
   - 实时游戏 / 高频画布：直接在 `WindowConfig` 中设置 `.frame_mode = FrameMode::continuous` 与 `.gpu_power = GpuPowerPreference::high_performance`。

---

## 7. 窗口关闭、最小化与异常安全清理语义

### 7.1 安全关窗：务必使用 `request_close()`

在 `on_frame()`、按钮点击或任何运行在 `tick()` 内部的回调中，**永远使用 `window.request_close()`，不要直接调用 `window.close()`**：

- `close()` 会立即销毁渲染设备（`IRenderDevice`）和原生窗口；如果在 `on_frame()` 中调用它，同一帧随后进行的 `begin_frame()` / `render()` 将失去有效设备。
- `request_close()` 是幂等的安全标记：`should_close()` 立刻变为 `true`，当前帧照常完成绘制与 `dispose` 阶段后，由 `tick()` 末尾在安全点统一执行 `close()`。

### 7.2 最小化与零尺寸保护

当用户最小化窗口，或在允许将客户区拖成 0 高度的桌面环境下窗口尺寸变为非正值时：

- `NanWindow::tick()` 会在布局前校验 `screen_size()` 与 `drawable_size()`；
- 检测到零尺寸时，**不抛出异常**，保留上一帧有效状态与视口映射，安全跳过本帧布局与绘制；
- 若此时恰好存在待处理的 `request_close()`，仍会正常执行关窗；窗口恢复正常尺寸后自动重新排版并重绘。

### 7.3 确定性销毁顺序与异常安全

GPU 资源（纹理缓存、字形图集）析构时必须访问仍然存活的 `IRenderDevice`，而场景树中的控件析构时又需要访问仍然存活的 `reactive::Graph`。为此，`NanWindow::close()` 严格按以下逆序执行清理：

1. 调用子类钩子 `on_teardown()`（此时窗口与渲染设备仍存活，适合保存窗口状态或释放自定义设备资源）；
2. 取消进行中的拖拽（`drag_controller_.cancel()`）并清空 `NanRouter`（触发当前页面 `AsyncScope` 取消与页面作用域卸载）；
3. 清空 `OverlayHost` 内容层与浮层，执行 `tree_.set_root(nullptr)`（触发全部节点 `on_exit_tree()`）；
4. 释放外壳作用域 `shell_scope_`；
5. 清空并销毁窗口级默认文本管线、`FontContext` 与 `TextureCache`（此时所有持有纹理的对象均已析构）；
6. 销毁 `IRenderDevice`；
7. 解绑剪贴板、文本输入服务、跨线程唤醒回调及平台系统偏好来源；
8. 销毁原生平台窗口（`platform_->destroy()`）。

#### 异常路径兜底保证

- **启动失败回滚**：若 `open()` 在创建渲染设备或默认文本管线时抛出异常，窗口会立刻清理已创建的上下文、解除平台系统偏好绑定并销毁原生窗口，不留半初始化状态。
- **析构兜底**：若主循环因未捕获异常提前跳出而未显式调用 `close()`，`~NanWindow()` 会自动补齐关闭流程，并确保平台系统偏好以 `noexcept` 方式从 `NanApplication` 解绑，防止悬空指针。
- **后台线程先行停机**：`~NanApplication()` 析构时会先关闭 `BackgroundExecutor`（等待工作线程退出）和 `UiDispatcher`，再按成员逆序析构 `ResourceManager`、`ThemeManager` 与 `Graph`。
- **异步导航错误隔离**：因为页面导航在 `tasks` 阶段异步提交，构建新页面抛出的异常无法直接传回点击事件调用方，而是统一交由 `NanWindow::on_error(std::exception_ptr)` 处理——默认记录错误日志并**保持旧页面与当前路由完整不变**，不会导致进程崩溃。

---

## 延伸阅读

- [构建与工程接入](build_and_integration.md)：配置 Meson 构建选项、平台后端与无头模式。
- [第一个窗口](../getting_started/2_first_window.md) 与 [页面与导航](../getting_started/7_page_and_navigation.md)：结合实例演练窗口、外壳与路由切换。
- [参考手册总览](README.md)：浏览布局、响应式状态、主题、路由、资源与输入等其余手册。
- 面向维护者的实机验证记录：[高 DPI 与多显示器契约](../engineering/high_dpi_and_multi_display.md)。
