# 09 · 管理图片/字体资源与 `nanres` 发布打包

> 🟡 本文档为写作骨架，已按 1.0 公开 API 规划章节、关键符号与结构提要；示例程序与正文由维护者补充后协作完善。

<!-- TODO: 导语：承接入门指南第 8 章，说明开发期直接读散落文件与发布期可重定位交付之间的差距，引出 ResourceManager + nanres + portable_stage 的一体化路径。 -->

## 你会学到

- 理解 `res://` 逻辑资源键与开发期目录挂载、发布期 `nanres` SQLite 包的无感切换
- 使用 `nanres` CLI 扫描资源目录、打包 `resources.db`，并通过 `nanres keys` 生成编译期资源键常量头
- 结合 [`Image`](../components/image.md) 与 `render::TextureCache` 实现同步/异步图片加载、缓存复用与视口预取
- 通过 `NanApplication::register_font_family()`（或 `styles.toml`）注册应用自定义字体族与回退链
- 使用 `tools/portable_stage.py` 生成可重定位发布目录，摆脱工作目录依赖

## 开始之前

- 建议先阅读：[主题、字体与资源入门](../getting_started/8_theme_and_resources.md)、[08 · 定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)
- 涉及组件：[`Image`](../components/image.md)、[`Label`](../components/label.md)、[`Skeleton`](../components/skeleton.md)
- 原理参考：[资源与字体](../references/resources_and_fonts.md)、[构建与工程接入](../references/build_and_integration.md)

## 第一步：区分开发期目录挂载与发布期 `nanres` 资源包

- 介绍 `NanApplicationConfig::for_process(app_id)` 与 `resource_package`（默认空，不自动开包；发布期可设为 `"resources.db"` 配合 `PlatformResourceLocator::resource_roots()` 自动定位）
- 介绍在窗口创建前调用 `NanApplication::mount_resource_backend()` 挂载后端及 `priority` 优先级规则：
  - 开发期：`resource::DirectoryBackend::open(DirectoryBackendOptions)`（快速迭代，免重新打包）
  - 内存/测试：`resource::MemoryBackend`
  - 发布期：`resource::SQLiteBackend::open(SQLiteBackendOptions)` 或由 `resource_package` 自动发现
- 说明 `ResourceUri` 常见协议（`res://`、`builtin://`、`file://`、`user://`、`cache://`）的适用边界

<!-- TODO: 补充开发/发布条件切换挂载后端的最小代码示例，并说明为何必须在创建 NanWindow 之前调用 mount_resource_backend()。 -->

## 第二步：用 `nanres` 扫描、打包与生成编译期键常量

- 演示 `nanres` 标准工作流命令：
  - `nanres init` / `nanres scan --root <dir>[:key-prefix] --lock <path>`
  - `nanres validate --lock <path>`（CI 校验清单与文件一致性）
  - `nanres pack --lock <path> --output <dir>`（输出 `resources.db` 与大文件 `external/`）
  - `nanres keys --lock <path> --header <path>`（生成类型安全的编译期资源键头文件，消除手写字符串拼写错误）
- 说明如何在 Meson 构建中集成 `nanres`（结合 `tools/nanres_build_helper.py` 或自定义 `custom_target`）

<!-- TODO: 补充一组可直接运行的 nanres CLI 命令示例与生成的 key 头文件使用片段。 -->

## 第三步：配置 `Image` 异步加载、`TextureCache` 复用与自定义字体

- 图片加载路径：
  - 使用 `ui.image("res://...")` 加载打包资源，区分 `ImageLoadMode::{automatic, synchronous, asynchronous}` 与 `ImageLoadState::{idle, loading, ready, failed}`
  - 配合 `set_placeholder_color()`、`set_scale_mode(ImageScale::{contain, cover, stretch})`、`set_prefetch_distance()` 避免列表滚动时瞬间解码过载
  - 简述窗口级 `render::TextureCache` 的驻留上限（`TextureCacheLimits`）与每帧上传预算（`TextureCacheAsyncServices::max_uploads_per_frame`）
- 自定义字体注册：
  - 区分 `DefaultFontPolicy::system`（应用默认）与 `DefaultFontPolicy::legacy_builtin`（确定性测试/截图）
  - 使用 `theme::FontFamilyDeclaration` / `theme::FontFaceDeclaration` + `NanApplication::register_font_family()`（或 `load_styles()` 导入 `styles.toml` 的 `[[fonts.family]]`）注册品牌字体与 CJK 回退链

<!-- TODO: 补充注册 FontFamilyDeclaration 与带异步占位符的 Image 代码示例。 -->

## 第四步：用 `portable_stage.py` 生成可重定位发布目录

- 展示 `python3 tools/portable_stage.py --executable <bin> --resources <pack_dir> --output <stage_dir>` 的用法
- 说明产出的标准目录结构（可执行文件、`resources/resources.db`、可选 `resources/external/`、`portable-stage.json`）以及 `PlatformResourceLocator` 的 `executable_relative` 定位顺序
- 提醒发布包内禁止软链接，Windows 下配合运行时 DLL 收集脚本打包

<!-- TODO: 补充产出目录树示意与发布前自检命令。 -->

## 完整示例

<!-- TODO: 串联「DirectoryBackend / SQLiteBackend 切换 + nanres keys 常量 + 自定义字体注册 + Image 展示」的精简可运行示例，或链接到 NandinaExample/resource_packaging。 -->

## 什么时候不要这样做

- **用相对当前工作目录（CWD）的路径加载应用资源**：从桌面快捷方式、文件管理器或不同目录启动会立刻找不到文件；改用 `res://` 配合 `PlatformResourceLocator` / `nanres`。
- **把数百 MB 视频或用户可编辑数据塞进 `resources.db`**：资源包面向只读应用资产；用户可写数据应存放在 `PlatformResourceLocator::data_root()` / `config_root()` / `cache_root()`。
- **在长列表或网格中对所有大图使用 `ImageLoadMode::synchronous`**：会在首帧阻塞 UI 线程造成掉帧；改用 `ImageLoadMode::asynchronous`（或默认 `automatic`）并设置合理的 `set_prefetch_distance()`。

## 常见问题

- **Q：设置 `NanApplicationConfig::resource_package = ""`（默认值）时，为什么不会自动读取同目录的 `resources.db`？**
  A：<!-- TODO: 说明 1.0 契约中空值代表“禁用自动开包”，需要显式设为 `"resources.db"` 或调用 `mount_resource_backend()`。 -->
- **Q：如何在本地开发免打包、发版切回 `resources.db` 而不改业务代码？**
  A：<!-- TODO: 说明业务代码统一只写 `res://` 键，启动入口按构建宏或命令行开关切换 `DirectoryBackend` 与 `resource_package`。 -->

## 延伸阅读

- 相关专题：[08 · 定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)、[11 · 性能诊断与常见排错清单](11_troubleshooting_and_performance.md)
- 组件参考：[`Image`](../components/image.md)、[`Label`](../components/label.md)、[`Avatar`](../components/avatar.md)
- 原理参考：[资源与字体](../references/resources_and_fonts.md)、[构建与工程接入](../references/build_and_integration.md)
