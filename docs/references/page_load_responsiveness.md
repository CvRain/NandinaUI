# 页面加载响应性：文本密集型页面的首帧阻塞

> **状态（2026-12-01）**：**P4.8a 结构化路由/延迟节计时（`PageTimingEvent` / `NANDINA_PAGE_TIMING`）与
> P4.8b 渐进式分节挂载均已实施**（`PageContext::defer_section` + Router 泵任务 + showcase Label 页迁移
> + 逐节 `build/mount` 采样）；诊断输入保留在 §1–§2，P4.8b 首帧测量见 §1 末，P4.8a 契约与实测见 §8。
> P4.8c（opt-in 构建期批量测量）与长期异步整形仍按实测瓶颈按需评估。触发场景：从 Sidebar 进入
> showcase Label 页（大量 Label/文本段落）时，页面要等构建与首次排版完成才出现，期间
> UI 线程不可交互。

## 1. 现象与实测

复现：showcase 点击 Label 导航，或 `page_probe` 以 `NANDINA_PROBE_PAGE=label` 启动。
表现为进入页面后数百毫秒的黑/旧帧，滚动、点击、切换都无响应，直到页面整体挂载完成。

`page_probe` 进程墙钟（含应用/字体初始化，3 帧；Windows 175% 桌面会话 GPU 路径、
Linux GNOME Wayland + RADV，各取两次稳定值）：

| 页面 | Windows | Linux |
| --- | --- | --- |
| home | ~465 ms | ~155 ms |
| anchors | ~371 ms | ~121 ms |
| **label** | **~778 ms** | **~352 ms** |
| label − anchors（近似页面成本） | **~408 ms** | **~231 ms** |

结论：文本密集页比轻页面多出约 **0.2–0.4 秒**的阻塞；这与历史
[文本整形成本](text_shaping_cost.md) 记录的 Label 页构建 159 ms + 首帧布局 ~112 ms 同源，
但当前页面内容更多，实际用户感知为一帧到数帧的卡顿。进程墙钟包含启动公共成本，因此只看
页面差值，不把它当作精确的页面耗时。

**P4.8b 实施后（2026-11-11，Windows/Linux 同一 probe 口径）**：Windows Label 页首帧
（`FRAMES=1`）相对 anchors 的差值为 **~85 ms**（实施前按 `FRAMES=3` 口径约 ~408 ms）；
Linux 同口径首发为 **~38 ms**（Label 165 ms vs anchors 127 ms，`FRAMES=1`）。`FRAMES=1`
只显示页面壳 + 已构建的简介节，Typography 及之后的节在后续帧出现。完整 30 帧 PNG 与迁移前
golden 为 **0 像素差异**；总整形工作仍是线性的，只是从“导航事务一次完成”分散到多帧。
Linux 短帧 probe 曾在退出时 SIGSEGV（泵任务强引用页面根，页面树拖到 render device 之后
析构），已改为弱引用并加回归测试；修复后 `FRAMES=1/3` 均正常退出。复测命令与首帧/完整截图
记录见 §7。

## 2. 根因

1. **同步构建整页**：`NanRouter::apply_navigation()` 在 UI 线程的 dispatcher task 中调用
   `page->build(context)`，页面作者在 `build()` 里一次创建所有节点；文本节点构造时会测量，
   样式分步应用又触发多次测量（已有每 Text 8 条/64 KB 的输入记忆化，剩余 26% 是真实输入差异）。
2. **首次真实整形**：页面节点进入场景树后才注入字体上下文，首次布局用 HarfBuzz + 字形图集
   真正整形；每个不同字号/字重/斜体组合还会新建 `FontPipeline` 与图集。整形成本本身是线性的
   （约 0.4–0.9 µs/字符），文本节点多、标点多、换行多时线性放大。
3. **没有让出帧**：构建、首次布局与字形上传都发生在同一帧内，UI 无法先画出页面外壳或骨架，
   也不能处理输入。

历史上已经解决的部分（不要重复优化）：逐簇 O(n²)、确定性 fallback 的换行 O(n²)、
每 Text 输入记忆化、空闲时每帧全量布局、图集起始尺寸；整形结果装饰缓存曾实测否决（键命中率低、
失配更贵）。详见 [text_shaping_cost.md](text_shaping_cost.md)。

## 3. 候选方案

| 方案 | 预期收益 | 成本/风险 |
| --- | --- | --- |
| **A. 渐进式分节挂载**（推荐） | 首帧立刻出现页面外壳/首节，其余节在后续帧按预算挂载；用户可先看到并操作 | 需要 Page/BuildContext 的延迟挂载 API、占位容器与生命周期/取消语义；页面作者需迁移 |
| B. 按视口虚拟化页面内容 | 只构建可见区域，长页面成本与首屏解耦 | 章节高度不固定，虚拟化/滚动稳定性复杂；showcase 场景不一定值得 |
| C. 异步整形/增量布局 | 把整形移出 UI 线程，理论最优 | HarfBuzz/FreeType face 非线程安全；图集上传必须在 UI 线程；大改文本管线 |
| D. 构建期批量模式（抑制急切 relayout、样式原子应用） | 减少重复测量；可能把构建再降 20–40% | 改变“脱离树的控件立刻有尺寸”的既有契约；需要 opt-in 与回归 |
| E. 页面实例/构建结果缓存 | 二次进入页面变快 | 首次进入无帮助；缓存失效/主题/路由参数复杂 |
| F. 跨节点排版结果共享缓存 | 重复文本/相同输入命中 | 历史 in-node 整形缓存已否决；跨节点命中率未测，需先加计数器评估 |

## 4. 实施顺序与当前状态

1. **P4.8a 测量基线与结构化计时（2026-11-11 probe 墙钟基线；2026-12-01 结构化计时落地）**：首轮用
   `page_probe` 的进程墙钟差值（轻页/重页、`FRAMES=1/3/30`）建立了可重复的对比口径；2026-12-01 在
   `NanRouter` 落地 `PageTimingEvent`、`set_page_timing_sink` / `set_page_timing_logging`、
   `NANDINA_PAGE_TIMING` 与 `PageContext::defer_section(..., label)` 逐节 `build/mount` 诊断（见 §8）。
2. **P4.8b 渐进式分节挂载（已实施，2026-11-11）**：`PageContext::defer_section` 注册
   “占位 → builder”的节；Router 在页面首帧后每帧最多构建一节、在原兄弟位置替换占位；
   换页/销毁丢弃未执行节；builder 异常上报；无 dispatcher 宿主同步完成。showcase Label 页
   只同步构建简介节，Typography/Font style/颜色/Wrapping/Overflow/Alignment/Reactive/
   Semantics 共 8 节按帧挂载。`[app][router][deferred]` 覆盖首帧、逐帧、同步 fallback、
   换页丢弃、异常继续与**页面生命周期**；红先把泵任务改成空实现，3 个用例失败（`runs` 停在
   0）；生命周期修复前 Linux 短帧 probe（`FRAMES=1/3`）在退出时 SIGSEGV（泵任务强引用页面根，
   页面树被拖到 render device 之后才析构），改为弱引用根 + 锁后使用，并加
   `pending deferred pumps do not extend the page lifetime` 回归（红先恢复强引用后该用例失败）。
3. **P4.8c 构建期测量收敛**（未实施）：样式原子应用 / opt-in 批量构建，先量后改，
   不破坏“构建后即有尺寸”的契约。
4. **长期**：若分节后仍有单节超大文本，再评估异步整形或按需段落布局；
   `CachedTextLayoutBackend` 的历史结论仍有效，不要在没有新测量前重试。

## 5. 验收标准（P4.8b）

- `page_probe` 记录：Label 页首帧（外壳+已构建节）页面成本 ≤ 100 ms（Windows；已测 ~85 ms），
  全部节在有限帧内挂载（8 个延迟节 = 8 个 dispatcher drain）；轻页面（home/anchors）不回退。
- 导航切换/快速连点/离开页面无 use-after-free、无悬挂任务（`retiring a page drops pending
  deferred sections` 覆盖）；builder 抛错只影响该节并上报。
- 占位替换保持兄弟顺序（`replace_child` 的“删除后追加”语义不满足，Router 用 remove +
  insert at index）；滚动位置在分节挂载后不回跳。
- 语义树包含所有最终节点；6 条页面 golden 迁移前后 0 差异（当时基线；2026-11-11 本地化重批后
  每平台 8 条，2026-11-13 B2a/B2b 后每平台 14 条，见[视觉回归](visual_regression.md) §7）。
- 文档记录 API、取消语义、占位策略，并更新本页与 `text_shaping_cost.md` 的交叉链接。

## 6. 与 P4.6 Step 2b 的关系

Step 2b 会新增 showcase 排版展示页、正文默认行高变化并让组件消费 role，文本节点数还会增加；
如果先完成 P4.8b，新页面可以直接用分节挂载开发，避免之后再次迁移；因此建议把 P4.8b 排在
Step 2b 的视觉迁移之前（P4.7 字重/斜体已完成，视觉验收不受影响）。

## 7. 证据

- Windows/Linux `page_probe` 墙钟测量：2026-11-11，见 §1；
- 历史文本整形成本曲线与已否决缓存：`text_shaping_cost.md` §3–§5；
- 2026-11-23 数据工作台切页阻塞（离树虚拟化预排/样式上下文/DesignSystem 快照，本地临时插桩、
  非 CI 证据）：`text_shaping_cost.md` §14；
- showcase Label 页当时包含 Typography / Font style / Semantic colors / Wrapping / Overflow /
  Alignment 六节；P4.8b 迁移后为简介节同步构建 + Typography / Font style / Semantic colors /
  Wrapping / Overflow / Alignment / Reactive / Semantics 共 8 个延迟节（各占一个 dispatcher
  drain），构建期节点数与测量次数见 `text_shaping_cost.md` §5.1。

## 8. P4.8a 结构化路由与延迟节计时诊断（2026-12-01）

### 8.1 契约与观测入口

- **事件模型**（`nandina/app/nan_router.hpp`）：
  - `PageTimingKind::{page_navigation, deferred_section}` 区分同步换页事务（`apply_navigation()`）与单节渐进挂载（`pump_deferred_sections()`）。
  - `PageTimingEvent` 记录单调递增的 1 基 `navigation_id`、`page_key`、`route_address`、`succeeded`（仅当 `build()`/builder 成功且实际完成 `RouterOutlet`/占位节点替换时为 `true`）、`async_dispatched`（`start()` 或无 `UiDispatcher` 宿主为 `false`，经 `UiDispatcher::drain()` 派发为 `true`）、0 基 `section_index`、`section_label`、本步完成后的 `pending_sections`，以及基于 `std::chrono::steady_clock` 的 `build_ms`、`mount_ms`（旧帧退役 + `RouterOutlet`/占位交换耗时；不含换页泵投递后的新页焦点交接，场景树遍历期若延迟换页则只计排队开销）、`total_ms`（错误处理器 `report_page_error()` 耗时排除在外）。
  - 无 `UiDispatcher` 同步回退宿主上，`page_navigation` 事件恒先于其内联执行的 `deferred_section` `0..N-1` 事件发出。
  - 被合并覆盖的未执行 `PendingNavigation`、未进入 `apply_navigation()` 的非法请求、页面退役丢弃的未执行延迟节、以及泵任务到达前占位已脱离父节点（`placeholder->parent() == nullptr`）的节均不执行 builder 也不产生计时事件（后续节仍保留注册期 `section_index`）；构建失败、返回已挂载视图、或构建期间页面已退役/占位脱离的节记录 `succeeded = false`（失败换页分配独立 `navigation_id`，不污染当前活动页仍在途的延迟节序号）。
- **双通道 opt-in 与零稳态开销**：
  - 程序化观察：`NanRouter::set_page_timing_sink()` / `has_page_timing_sink()`；回调拷贝、执行与日志记录均在 `emit_page_timing() noexcept` 内多层 `try/catch` 隔离，绝不改变 `start()`/`navigate()` 返回值、不误报给 `page_error_handler`、也不阻断后续延迟节泵任务。
  - 环境变量与日志开关：`NanRouter` 构造时经无区域设置依赖的纯函数 `parse_page_timing_env()` 解析 `NANDINA_PAGE_TIMING`（剔除首尾 6 类 ASCII 空白后大小写不敏感匹配 `1/true/on/yes`），也可运行期调用 `set_page_timing_logging(bool)`；启用时向 `nandina::log::get("app.router.timing")` 输出 `format_page_timing()` 单行记录（自动转义单引号、将控制字符替换为空格，并将非正数/非有限耗时归一为 `0.000ms`）。两通道均未启用时跳过时钟采样与字符串格式化。
- **可选节标签与重入守卫**（`nandina/app/nan_page.hpp` / `nan_router.cpp`）：
  - `PageContext::defer_section(placeholder, builder, label = {})` 新增默认空串标签参数（为空时回退注册时刻 `placeholder->name()`），既有双参数调用点保持 100% 源码兼容。
  - `Frame` 以 `std::shared_ptr` 持有 `ReactiveScope` 与 `AsyncScope`，`pump_deferred_sections()` 在栈上共同持有二者并在运行 `section.builder` 前快照当前帧身份（`navigation_id`/`page_key`/`route_address`），挂载前校验返回视图未入树、挂载与嵌套提交时复核 `current_ && current_->root == root`，且若构建期页面已被同步替换/清空则在退出时再次 `clear()` 临时存活的作用域，彻底消除无 dispatcher 宿主上 builder 内同步 `navigate()`/`clear()` 的 `PageContext` 悬垂（heap-UAF）与错页挂载。

### 8.2 Showcase `LabelPage` 逐节实测（Linux GNOME Wayland + RADV，Release `-O2`）

运行命令：`NANDINA_PAGE_TIMING=1 NANDINA_PROBE_PAGE=label NANDINA_PROBE_FRAMES=12 ./buildDir-probe/probe/cross_platform/desktop/nandina_sdl_page_probe`（`label_page.cpp` 的 8 个延迟节均通过 `defer_section(..., label)` 显式命名，日志按 `section=0 ('Typography')` 形式输出；下表为 2026-12-01 维护者 Release 会话采集值）：

| 事件 | `section` | `build_ms` | `mount_ms` | `total_ms` | `pending` | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| `page_navigation` | — | 3.261 ms | 2.194 ms | 5.455 ms | 8 | 页面壳 + 简介节 + 8 个占位容器 |
| `deferred_section` | `0`（Typography） | 1.355 ms | 1.248 ms | 2.602 ms | 7 | 字号阶梯标本 |
| `deferred_section` | `1`（Font style） | 1.334 ms | **18.417 ms** | 19.751 ms | 6 | 首次入树创建合成粗/斜体 `FontPipeline` 与字形图集 |
| `deferred_section` | `2`（Colors） | 1.011 ms | 1.792 ms | 2.802 ms | 5 | 语义色标本 |
| `deferred_section` | `3`（Wrapping） | 0.576 ms | 0.990 ms | 1.566 ms | 4 | 折行段落 |
| `deferred_section` | `4`（Overflow） | 0.888 ms | 1.273 ms | 2.161 ms | 3 | 省略与行数上限 |
| `deferred_section` | `5`（Alignment） | 0.668 ms | 0.839 ms | 1.507 ms | 2 | 水平/垂直盒内对齐 |
| `deferred_section` | `6`（Reactive） | 0.511 ms | 0.858 ms | 1.369 ms | 1 | 响应式文本绑定 |
| `deferred_section` | `7`（Semantics） | 0.597 ms | 0.683 ms | 1.281 ms | 0 | 无障碍属性说明 |

**对 P4.8c 的定量结论**：经过前期 `Text` 输入记忆化、`ResolvedStyleContext::operator==` 子树剪枝与 `default_design_system_shared()` 快照共享后，`LabelPage` 离树 `build_ms` 在首节仅为 `3.26 ms`、8 个延迟节单节仅为 `0.51–1.36 ms`（合计 `6.94 ms`），唯一的单帧峰值在 `section=1` 入树挂载阶段（`mount_ms = 18.42 ms`，源于首次构造合成字重/斜体字体管线与图集，而非离树重复测量）。因此当前无需破坏“离树控件构造即有尺寸”契约去强推构建期批量模式，P4.8c 维持按需留存。

2026-12-02 复核轮以 headless `SDL_VIDEODRIVER=dummy` + `NANDINA_PROBE_RENDERER=sdl2d`（`buildDir-probe`，Debug `-O0`）复跑同一命令：日志按 `section=0 ('Typography')` … `section=7 ('Semantics')` 输出显式节名，逐节 `build_ms` `0.50–1.39 ms`、唯一峰值仍在 `section=1` 的 `mount_ms`（`20.64 ms`；Debug 下略高于上表 Release `18.42 ms`），与上表结论同量级。显式标签只增加一次注册期字符串拷贝，不改变构建/挂载结构与页面 golden。

### 8.3 验证记录

- 红先证明（初版）：先以空实现编译运行 `./buildDir/tests/router_tests "[timing]"`，4 个测试全部失败（`19` 处断言失败，Catch2 `exit 42`）；独立复核轮补充无 dispatcher 宿主同步换页/清空重入测试并在修复 `Frame::scope` 栈共持前实测触发 ASan `heap-use-after-free`；全部修复后 `router` 全套 **48 用例 / 629 断言**通过。
- 二次复核（2026-12-02）：新增单引号/控制字符格式化、构建期同步换页后再抛异常的帧身份、成功换页 sink 抛异常不阻断内联节、以及 `PageContext` 旧构造与双参数 `defer_section` 源码兼容用例；`router` 全套 **51 用例 / 679 断言**通过，ASan 下 `[app][router][timing]` 5 用例 / 176 断言无 UAF。故障注入（逐项恢复）：去掉单引号转义 → 2 处断言失败；错误处理器改读当前帧地址 → `reported_route "plain" != "retire"`；删除 label 默认参数 → 既有双参数调用点编译失败。
- 全量门禁（2026-12-02 复核轮，Linux）：主套件 `buildDir` **0 FAIL**（145 OK + 2 SKIP；本会话无 GPU，`sdf-device`/`sdf-state-probe` 按 77 分类；维护者桌面会话记录 147/147）、`buildDir-physics` unit **124/124**、`buildDir-asan` **122 + 1 SKIP**、`buildDir-no-rtti` **124/124**、`buildDir-nosqlite` **119 + 1 SKIP**、`buildDir-tools` **8/8**、`release_check.py --ci` **8/8**、Linux CPU 页面 golden **9/9** `0` 差异（`deterministic=true`）；本会话无 GPU，SDF 页面 golden 仍以维护者桌面 RADV 会话记录 **18/18** 为准。
