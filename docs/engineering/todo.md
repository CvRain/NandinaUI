# 工程待办清单（TODO）

> **更新时间**：2026-12-29
> **定位**：维护者与 AI 协作的活跃待办队列，按优先级分为 **1.0 前体验收口**、**1.0.0 正式版阻断项（RC → GA）**、**1.1.0 增量特性**、**远期构想池（1.2+ / Backlog）** 与 **1.1+ 内部可读性债**。
> 总体排期见 [开发路线](development_roadmap.md)，历史阶段与门禁状态见 [项目进度与下一步](project_status.md)。

---

## 一、1.0 前开发者体验收口（✅ 已完成 2026-12-12）

以下 4 项来自编写 `NandinaExample` 时的真实上手摩擦，已全部收口并通过验证：

- [x] **1. 文本承载组件支持默认空文本参数**
  - 已为 `Button`、`Checkbox`、`Switch`、`Toggle`、`Badge`、`Chip`、`RadioButton`、`Slider` 的构造函数、`create()` 与 `ComponentTraits<T>::make()` 补齐默认空文本参数，并同步补齐 `TextField`、`TextArea`、`Avatar`、`Dialog`、`Alert`、`Tabs`、`Select` 及 `Signal` 重载的 `ComponentTraits::make` 默认值；保留 `Collapsible`（非空触发文案）与 `AlertDialog`（非空描述）的无障碍不变量；`authoring_tests` 新增 `[authoring][defaults]` 回归。

- [x] **2. `NanApplication{}` 默认开启系统字体发现**
  - 已将 `NanApplicationConfig::default_font_policy` 与 `NanApplication{}` 无参构造默认策略统一改为 `DefaultFontPolicy::system`，最小窗口示例开箱即用桌面字体；`page_probe` 与确定性单元测试显式指定 `DefaultFontPolicy::legacy_builtin`，既有 26 条 Linux CPU/SDF golden 保持 0 差异；同步更新 [SDK 表面](sdk_surface.md) 与 [排版尺度](typography_scale.md)。

- [x] **3. 收窄 `NanWindow::use_router()` 公开入口并明确单页挂载方式**
  - 已移除公开无参 `NanWindow::use_router()`（收口为私有 `create_router()`，内部 `NanApplication::run_page()` 改为走 `use_routes()`），窗口公开挂载面收敛为 `set_content()` / `use_routes(Routes)` / `set_shell()`；`router_tests` 补充编译期约束断言，[页面与路由契约](page_and_router.md) 明确单页与多页推荐入口。

- [x] **4. 明确布局容器 `.add()` 与 `NanNode::add_child()` 的分工并核对回归**
  - 保留底层 `NanNode::add_child()`，在 `nandina/widget/layout.hpp` 为 `Column`/`Row`/`Flex`/`Wrap`/`Stack` 明确 `.add()`（类型安全、链式返回容器自身）与 `add_child()`（通用场景树原语、返回子节点）的分工，并在 `layout_convergence_tests` 新增 `[layout][containers][add_child]` 确认动态挂载同样触发布局脏标记且与 `.add()` 几何完全一致。

- [x] **5. 1.0 前稳定性、桌面交互与 CI 硬化收口（2026-12-27）**
  - **P0 稳定性与打包（`2601ad8b`）**：`IRenderDevice` 存活令牌彻底消除控件晚于窗口关闭析构的 GPU 纹理 UAF；Wayland 剪贴板增加 500 ms 超时与 16 MiB 上限；修复 `FrameMode::on_demand` 提前唤醒双重 `process()` 与多窗口 `UiDispatcher` 唤醒隔离；`tools/sdk_bundle.py` 裁剪开发期目录与 `Catch2` 并补齐 Windows 运行时 DLL 复制依赖。
  - **批 A 桌面文本编辑与原生覆盖式滚动条（`e107e98f`）**：补齐按词/按行编辑快捷键、密码防复制剪切、双击选词/三击选行/拖拽自动滚动与内置右键编辑菜单；落地 `NanNode::on_draw_overlay()`、`ScrollbarRecipe` 与 5 大可滚动控件（`ScrollView`/`ListView`/`DataTable`/`TreeView`/`TextArea`）覆盖式滚动条及 12 项受影响 Linux CPU+SDF golden 重批（26/26 零差异）。
  - **批 B CI 硬化与 LSan 门禁（`339e8223` / `79b7b055`）**：将 `release_check.py --ci` 与 `-Ddoc_snapshots=true` 纳入 CI 阻断门禁；以 `tools/lsan.supp`（仅豁免 `libfontconfig.so`）恢复 CI LSan 泄漏检测；新增实验性 `windows-msys2` CI 任务并补齐 `pilot_scenes` 无 RTTI 修复与 Windows 静态 `SDL3-static` 系统库链接。

- [x] **6. 1.0.0-rc.1 排版精度、滚动条手感与双端 52 项金标准收口（2026-12-29）**
  - **文字垂直居中与横向亚像素字距（`e06e434e`）**：显式 `line_height` 锚定主字体 strut 对称 half-leading 解决组件文字轻微下沉与降部裁切；FreeType 切换 `FT_LOAD_TARGET_LIGHT` + 4 档四分之一像素水平亚像素字形图集消除 1× 缩放下英文字母粘连与间距抖动。
  - **滚动条自动隐藏、悬停防抖与平滑滚轮（`e06e434e`）**：5 大可滚动组件统一接入空闲自动隐藏、悬停意图防抖、可配置阻尼平滑滚轮（`reduced_motion` 自动退化）。
  - **社区 PR 吸收与双端 52 项金标准审批**：合入 PR #44（`SelectionModel` 锚点与去重通知）与 PR #45（密码/预编辑光标映射与内存分配优化）；完成 Linux 26 项（`sdl2d` CPU + Vulkan SDF）与 Windows 26 项（D3D12 实机 CPU + SDF）共 52 项视觉回归基线审批并切入 `1.0.0-rc.1`。
  - **枚举单一归属与 `NodeBuilder` CRTP 能力 Mixin 重构（`77741453` / `b7b550c8`，见 [story 017](../../stories/017-dsl-ergonomics-and-crtp-builder-mixins.md)）**：`TextVerticalAlign`/`TextWrap`/`TextOverflow` 归入 `theme::`（消灭 `AlertDescriptionOverflow`/`DialogDescriptionOverflow` 与 `text::TextAlign`），`Tooltip` 复用 `OverlayPlacement`，`Divider` 复用 `LayoutAxis`；`NodeBuilder<Node>` 拆分为非独断 CRTP 能力 Mixin + `BuilderExtension` 开放扩展点，统一 `Button` `.text_align()`、高频属性静态/响应式重载（移除 `.bind_text()`）与锚点 `.ref()`，补齐编译期零补全污染 `static_assert` 回归。

---

## 二、阶段 3 / 阶段 4：`1.0.0-rc.1` → `1.0.0` 正式版必办项

> **RC 纪律**：本节仅保留 `1.0.0` 正式版退出所需的文档补全、实机残余验收与缺陷修复；所有新功能构想统一记入下方「第三节（1.1.0）」或「远期构想池（1.2+）」，不向 1.0 冻结期扩张范围。

- [ ] **阶段 3：人类友好文档与外部生态（维护者主导）**
  - 补全 [docs/getting_started/](../getting_started/README.md) 剩余 5 章正文（`4_more_complete_window.md` 撰写中，`5_layout_system.md`、`6_signal_system.md`、`7_page_and_navigation.md`、`8_theme_and_resources.md` 当前仍为提纲）。
  - 手工编写（AI 协作润色）[docs/references/](../references/README.md)（8 篇待写）、[docs/guide/](../guide/README.md)（9 篇待写）与 [docs/components/](../components/coverage.md) 剩余 **37** 篇 `🟡` 提纲的正文（2026-12-14 复核实况为 `9 ✅ + 37 🟡`）。
  - 在独立仓库 `NandinaExample` 中基于 1.0 API 编写完整可运行示例，与主仓文档互链。
  - 在独立仓库 `NandinaExtension` 中沉淀系统扩展与风格化主题（如手绘风、像素风）。
- [ ] **阶段 4：跨平台验收与 `1.0.0` 发布**
  - Windows 真机复验：MSYS2 双屏混合 DPI + D3D12/DXIL、原生 **MSVC（VS 2026）**零外部依赖构建、DirectWrite 默认字体发现，以及 **13 页新版 showcase CPU+SDF 共 26 条 Windows golden 采集审批**（2026-12-29，详见 [Windows 人工验收清单 §16](windows_acceptance.md)）均已完成；**剩余**：桌面复跑 `sdf-state-probe`、系统文字缩放设置实时重排目检（清单见 [Windows 人工验收清单](windows_acceptance.md)）。
  - P3.3b2b 平台 IME 验收：独立 Xorg / 支持 on-the-spot 的 X11 inline preedit、Windows 交互桌面真实 IME 与候选窗定位实机验证（见 [统一输入、焦点与文本编辑](focus_and_input.md)）。
  - P4.5 高 DPI 残余验收：Linux Wayland 分数缩放、显示器热插拔与系统缩放在线变化（见 [高 DPI 与多显示器](high_dpi_and_multi_display.md)）。
  - 发版工程收尾：`CHANGELOG.md` 与版本通道一致校验（`tests/release_metadata_test.py`）已就绪；待上述实机验收与阶段 3 文档收口后，同步 `meson.build` 与 `release-metadata.toml` 版本号/通道，执行完整 `python3 tools/release_check.py --build-dir <release-dir> --report <perf.json>`、Linux 13 页 GPU/SDF golden 复验与多配置矩阵，正式发布 `1.0.0`。

---

## 三、1.1.0 增量特性规划（不阻塞 1.0）

按 SemVer 约定，以下新增公开能力统一归入 `1.1.0` minor 版本，不混入 `1.0.0` 冻结期或 `1.0.x` patch：

- [ ] **自定义标题栏（Client-Side Decorations, CSD）**
  - 接入 SDL3 窗口无边框与 hit-test 回调（标题栏拖拽、四边/四角缩放热区、双击最大化、系统窗口菜单）。
  - 补齐窗口状态同步（最大化/还原/最小化/全屏/激活态）与语义化 `TitleBar` 组合组件，覆盖 Wayland / X11 / Windows 实机退化行为。
- [ ] **通用 2D 绘制原语与自定义画布（`widget::Canvas` & 基本图形）**
  - 扩展 `IRenderDevice` 矢量绘制能力（多边形、折线、路径/填充描边扩展）。
  - 提供公开的 `widget::Canvas`（携带 `PaintContext` 与可选自定义命中测试）以及矩形、圆形、三角形等基础图形原语，支撑异形自定义控件、数据可视化与轻量 2D 游戏绘制。
- [ ] **`physics2d` 特色物理交互扩展**
  - [x] 在现有 `PhysicsWorld2D`（Box2D 封装）之上补齐刚体阻尼/重力倍率、冲量/力与力矩、AABB/点/射线空间查询与距离/转轴/焊接关节约束（2026-12-13 PR #35 已提前合入 `main`，详见 [SDK 表面](sdk_surface.md)）。
  - [ ] 探索与 `NodePresentation` 表现层的联动（弹簧阻尼、按钮点击冲击波震荡周围组件等生动 UI 效果）及 2D 小游戏场景。
- [ ] **其余既定 1.1+ 增量方向**（详见 [开发路线](development_roadmap.md#明确留给-11-的增量能力不阻塞-10)）
  - [x] 动画 L2 语法糖首批：同树跨节点编排、浮点 `Spring` 进组、`Keyframes` DSL、以及 `Popover` 过渡动画（2026-12-13 PR #38 已提前合入 `main`，其余组件/浮层过渡按需扩展）。
  - [ ] 数据视图 v2（变高行、横向滚动、列宽拖拽、冻结列、内联编辑、`TreeView` 懒加载/拖拽；基础覆盖式滚动条已于 2026-12-27 批 A 提前落入 1.0）。
  - [ ] 扩展组件与排版增强（Chart/DatePicker/Calendar、多字重真实字体资源、golden CJK Regular 独立重拍批、圆角子树裁剪）。
  - [ ] 构建与分发扩展（一等 CMake package + `nandina_add_resources()` + vcpkg port、C++ Modules、后端拆库、发行版打包；1.0 保持 Meson 源码静态集成，不承诺预编译 C++ DLL ABI）。

### 远期构想 / 待评估池（1.2+ / Backlog）

> 记录尚未排期或仍需调研的灵感与长期方向，不构成版本承诺；待某一特性正式进入某次 minor 周期时，再升格至上方版本清单并补充专题设计文档。

- （按需追加：每条建议用 1–2 句话记录目标与动机即可）

---

## 四、1.1+ 内部可读性整理（Boy Scout Rule，1.0 前不主动翻动）

> **执行原则**：以下为经源码核实的长函数/深嵌套可读性债，**1.0 冻结前不为整理而翻动已验证稳定的代码**；仅在 1.1+ 因功能或缺陷修改对应文件时顺手在同一 `.cpp` 内拆出私有辅助函数，保持行为与门禁不变。

- [ ] **`nandina/widget/select.cpp`**
  - 将 `Select::on_input`（~221 行）按按键、指针、文本输入拆分为私有辅助方法。
  - 将 `Select::sync_portal`（~167 行）拆分为状态计算与浮层同步两步。
- [ ] **`nandina/widget/data_table.cpp`**
  - 将 `DataTable::handle_key` 深层嵌套按按键分支提取为私有辅助函数并采用早返回。
  - 按需拆分 `validate_columns` 与 `set_sort` 中的单列校验/视图刷新逻辑。
- [ ] **`nandina/app/detail/sdl_platform_window.cpp`**
  - 将 `create()`（~238 行）按初始化阶段拆分为 `init_window` / `init_gpu` / `init_frame_target`。
  - 将 `poll_input()`（~181 行）按 SDL 事件类型提取私有辅助函数。
  - **保留** `translate_physical_key` / `translate_logical_key` 的零开销 `switch` 映射表，不改为堆分配哈希表。
- [ ] **`nandina/text/harfbuzz_text_backend.cpp`**
  - 仅在 1.1+ 扩展文本整形能力时，将 `layout()`（~253 行）按阶段提取私有辅助，并用 `WrapContext` 结构体收拢 `wrapped_ranges` 的多参数传递；1.0 前不动已验证的高频热路径。
- [ ] **`nandina/theme/style_document.cpp`**
  - 仅在后续扩展 TOML 样式语法时，将 `StyleImport::apply` 与 `parse_style_document` 按节拆分为私有辅助，消除深层嵌套。

### 已核实并明确不采纳的静态扫描建议（备忘）

在吸收历史 `optimization.md` 时已逐项核对源码，以下自动化扫描建议属于误报或反模式，明确不进入待办：

1. **所谓“静默忽略错误率 96%/52%/25%”**：实测 `select.cpp` 无 `catch`/文件 I/O（扫描器把 `(void)measure_layout()` 等非错误返回误计为忽略错误）；`data_table.cpp` 无空 `catch`（仅 `std::exception_ptr` 捕获并重抛）；`style_document.cpp` 全部 `catch` 均转为 `std::unexpected` 返回。
2. **用 `std::unordered_map` 替换 `switch` 键码/令牌映射**：会引入静态初始化与哈希查表开销，不如编译器生成的跳转表高效且难以做编译期完备检查。
3. **声称 `select.cpp` 存在“两个冲突的 `on_input`”**：实为 `SelectPopup::on_input` 与 `Select::on_input` 两个独立类的虚函数覆写。
4. **机械拆分单文件为多 `.cpp` 与强制 15% 注释率**：按组件内聚组织文件与写“解释 why 而非 what”的精炼注释更符合 [编码与 API 规范](coding_conventions.md)。
