# Changelog

本文件记录 **NandinaUI** 的重要变更，格式遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/) 与 [语义化版本（SemVer 2.0.0）](https://semver.org/lang/zh-CN/)。

> 工程级详细契约与每批验收证据见 [docs/engineering/sdk_surface.md](docs/engineering/sdk_surface.md) 与 [docs/engineering/development_roadmap.md](docs/engineering/development_roadmap.md)。

---

## [Unreleased]

---

## [1.0.0-rc.1] - 2026-12-29

### 新增（1.0.0 收口）

- **1.0 公开 API 冻结、DSL 能力 Mixin 重构与枚举统一**：
  - 冻结 `230` 个头文件的三档分类（`178 public` / `22 experimental` / `30 internal`），通过 `tools/check_headers.py` 机械门禁强制 `11` 模块单向无环 DAG、`public ↛ experimental/internal` 与零第三方/引擎内部符号泄露。
  - 提供不透明公开句柄 `text::FontContext` 与 `NanApplication::register_font_family()`，公开头不再暴露 FreeType / HarfBuzz / Box2D / SQLite 内部类型。
  - `NodeBuilder<Node>` 重构为非独断 CRTP 能力 Mixin + `BuilderExtension<Derived, Node>` 开放扩展点，IDE 自动补全与类型检查精准收敛到当前组件实际支持的能力；`.text(...)` 及高频单值属性统一支持静态值与响应式源重载（移除 `.bind_text()` / `.unbind_text()`），锚点引用登记统一为 `.ref(NodeRef)`，`Button` 文本对齐统一为 `set_text_align` / `.text_align(...)`。
  - 消除全仓同构重复枚举：`TextVerticalAlign` / `TextWrap` / `TextOverflow` 统一归入 `theme::`（移除 `AlertDescriptionOverflow`、`DialogDescriptionOverflow` 与 `text::TextAlign` 别名），`Tooltip` 复用 `widget::OverlayPlacement`，`Divider` 复用 `widget::LayoutAxis`。
- **桌面交互与文本编辑完备性**：
  - `EditableText`、`TextField`、`TextArea` 补齐按词/按行选区与编辑（`Ctrl+Left/Right`、`Ctrl+Backspace/Delete`、`Ctrl+Home/End`、`Shift` 扩选）、双击选词、三击选行、拖拽自动滚动，以及内置惰性右键 / `Menu` / `Shift+F10` 编辑菜单（支持 `.context_menu_enabled(bool)`）。
  - 密码掩码模式（`TextInputPurpose::password`）禁止 `copy`/`cut` 并以不透明词块与掩码语义值保护输入内容。
  - 统一文本换行与溢出正交枚举（`TextWrap::{no_wrap, wrap}`、`TextOverflow::{clip, ellipsis}`、`max_lines = 0`），支持光标形状（`bar`/`outline`/`block`）与闪烁动画、IME 预编辑下划线与 `notify_text_input_config_changed()` 实时同步。
- **原生覆盖式滚动条体系与平滑滚轮体验**：
  - 新增 `NanNode::on_draw_overlay()`、`scene::ScrollbarVisibility::{automatic, always, hidden}`、`scene::ScrollBehavior::{automatic, stepped, smooth}` 与主题配方 `theme::ScrollbarRecipe`（含 `ScrollbarBehavior` 空闲透明度、悬停防抖延迟、自动隐藏延迟/淡出时长与平滑滚动刚度）。
  - `ScrollView`、`ListView`、`DataTable`（限定于 sticky 表头下方的 body 视口）、`TreeView`、`TextArea` 全面接入覆盖式滚动条（默认空闲自动隐藏、悬停防抖避免快速扫过误闪、滑块拖拽/点击直达、轨道翻页与阻尼平滑滚轮，支持 `reduced_motion` 自动退化及 `.scrollbar_visibility(...)` / `.scroll_behavior(...)`）；`ScrollView` 补齐 `PageUp`/`PageDown`/`Home`/`End`/方向键冒泡滚动。
- **46 个内置组件、布局与数据虚拟化**：
  - 覆盖基础展示、表单输入、反馈提示、导航、浮层菜单、模态抽屉（`Dialog` / `AlertDialog` / `Sheet` / `Popover` / `DropdownMenu` / `ContextMenu` / `Combobox` / `CommandPalette` / `HoverCard` / `Tooltip`）、布局容器（`Column` / `Row` / `Flex` / `Wrap` / `Grid` / `Stack` / `AnchorCanvas` / `AspectRatio` / `Resizable` / `Accordion` / `Collapsible`）与窗口化虚拟数据视图（`DataTable` / `ListView` / `TreeView`）。
  - 全部 `33` 个 `semantics::Role`、集合元数据 `semantics::CollectionInfo` 与 `on_semantics_action()` 均已完成接线。
- **渲染、主题、动效与功耗**：
  - 生产 SDL3 后端接入高精 SDF 渲染（填充、描边、圆、线段、圆环扇区、软阴影、圆角裁剪），Vulkan（SPIR-V）与 Windows D3D12（DXIL）均通过设备级像素验收；窗口实时缩放采用 `1:1` 离屏目标与 `MAILBOX` 节流。
  - 默认启用 `FrameMode::on_demand` 按需重绘与 `GpuPowerPreference::low_power` 低功耗 GPU 偏好，支持多窗口隔离的 `UiDispatcher` 唤醒令牌。
  - 内置 4 套 OKLCH 主题族（`default` / `butter` / `fluent` / `material`）、亮暗模式、对比度诊断门禁（`ThemeContrastMode`）与 Linux/Windows 桌面系统偏好（明暗、减少动效、字体缩放）及默认系统字体自动发现。
  - 提前合入 L2 跨节点动效组合、组内 `Spring` / `Keyframes` 与 `Popover` 过渡动画，以及可选 `physics2d`（Box2D）刚体动力学、空间查询与关节约束。
- **资源构建与打包工具链**：
  - 独立 `nanres` CLI 与 `resources.toml` 声明式打包工作流，支持 SQLite / 目录 / 内存三类后端、作用域缓存回收、相对路径可重定位 `resource-location.json` 与 C++ 常量头生成。
- **CI 与发布质量门禁**：
  - CI 全量纳入 `release_check.py --ci`（头文件边界、文档链接、shader 产物哈希、golden 清单、测试套件、`nanres` 边界）、`-Ddoc_snapshots=true`、固定 `clang-format 23.1.1`、无 GPU Linux 13 页 CPU 视觉回归阻断门禁、ASan+UBSan+LSan（配合 `tools/lsan.supp` 仅豁免系统 `libfontconfig.so`）及实验性 Windows MSYS2 UCRT64 CI 任务。
  - 完成 Linux 26 项（13 页 × CPU/SDF）与 Windows 26 项（13 页 × CPU/SDF，D3D12 实机采集）共 52 项视觉回归金标准审批入库。

### 修复（1.0.0 稳定化）

- **文字排版垂直居中与横向亚像素字距**：
  - `HarfBuzzTextLayoutBackend` 对显式 `line_height` 锚定主字体 strut 并计算对称 half-leading，消除按钮/徽章/标签页等控件文字轻微下沉与降部裁切问题。
  - FreeType 字形栅格化切换至垂直微调 `FT_LOAD_TARGET_LIGHT` / `FT_RENDER_MODE_LIGHT`，`GlyphAtlas` 与 `GlyphRunRenderer` 接入 4 档四分之一像素水平亚像素相位，消除 1× 缩放下英文字母粘连与间距抖动。
- **文本编辑与多选模型边界修复**：
  - 修复密码掩码与 IME 预编辑状态下光标偏移映射错位，减少高频文本编辑时的冗余内存分配（PR #45）。
  - 修复 `SelectionModel` 借用选中项引用时的锚点错位，并抑制去重后选区未变化时的重复通知（PR #44）。

- **GPU / 字体生命周期安全**：`IRenderDevice` 新增存活令牌（`lifetime_token()` / `invalidate_resources()`），`CachedTexture` / `GlyphAtlasTexture` 与 `SdlRenderDevice::~SdlRenderDevice()` 彻底消除控件晚于窗口关闭析构导致的 UAF；`Text` / `Select` / `Tabs` / `Breadcrumb` / `Pagination` / `TextField` / `TextArea` 在 `on_exit_tree()` 自动解绑窗口级 `FontContext*`。
- **Wayland 剪贴板与事件循环健壮性**：为 Linux 剪贴板子进程读写增加 500 ms 超时与 16 MiB 字节上限，避免 UI 线程阻塞；修复 `FrameMode::on_demand` 提前唤醒时的双重 `process()` 与 `dt = 0`；修复 `RadioGroup` 初始化互斥、`EditableText` 字素拼接光标定位、虚拟数据视图同帧滚动偏移与 `Combobox` 模型替换回滚。
- **构建与 SDK 打包**：`tools/sdk_bundle.py` 裁剪开发期文档/测试/示例/golden 与 `Catch2`，大幅缩小源码 SDK 分发包；补齐 Windows 静态 `SDL3-static` 所需系统库链接（`winmm` / `imm32` / `version` / `setupapi` / `cfgmgr32`）及运行时 DLL 复制依赖；移除 `probe/doc_snapshots` 中的 RTTI `dynamic_cast`。

### 已知边界与 1.1+ 规划

- **平台承诺**：正式支持 Linux 桌面源码集成（Wayland / X11，Meson 静态库）；Windows（原生 MSVC / MSYS2 UCRT64）处于实验性/预览阶段；暂不支持 macOS。
- **明确归入 1.1+ 的能力**：自定义标题栏（CSD / `TitleBar`）、通用 2D 画布 `widget::Canvas`、数据视图 v2（变高行、横向滚动、列宽拖拽、冻结列、内联编辑）、原生候选窗精确定位、CMake package / C++ Modules 与安装式二进制分发。

---

## [0.1.0-alpha.1] - 2026-10-20

- 初始公开 alpha 工程基线：确立 Meson + C++26 + SDL3 渲染架构、响应式信号图、声明式构建器、资源打包工具 `nanres`、首批基础组件与工程门禁体系。
