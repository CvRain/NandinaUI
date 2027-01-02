# 管理图片/字体资源与 `nanres` 发布打包

开发阶段直接挂载本地 `assets/` 目录最省心，但发版时总不能要求用户“必须从源码根目录启动”。NandinaUI 通过统一的 **`res://` 逻辑资源键**把业务代码和存储介质解耦：开发期挂目录、发布期切 `nanres` 包 + `portable_stage.py`，界面里的 `res://...` 一行不用改。

## 你会学到

- 在开发期本地目录（`mount_directory`）与发布期 `nanres` 资源包（`resources.db`）之间无感切换。
- 用 `nanres` CLI 扫描资源、打包 `resources.db`，并用 `nanres keys` 生成编译期键常量头文件。
- 用 `widget::Image` 的异步解码与预取参数高效加载图片，用 `register_font_family()` 注册自定义字体族。
- 用 `tools/portable_stage.py` 生成不依赖当前工作目录（CWD）的可重定位发布目录。

## 开始之前

- 建议先阅读：[主题、字体与资源入门](../getting_started/8_theme_and_resources.md)、[08 · 定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)
- 涉及组件：[`Image`](../components/image.md)、[`Label`](../components/label.md)、[`Skeleton`](../components/skeleton.md)
- 原理延伸：[资源系统、字体与纹理缓存](../references/resources_and_fonts.md)、[构建与工程接入](../references/build_and_integration.md)

---

## 第一步：开发期挂目录、发布期切 `resources.db`

界面代码统一写 `res://assets/...`。启动入口按编译宏或环境变量决定资源来源，**务必在创建窗口之前完成挂载**：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/foundation/nan_logger.hpp>

using namespace nandina;

auto main() -> int {
    auto config = app::NanApplicationConfig::for_process("com.example.myapp");

#if defined(NDEBUG)
    // 发布版：自动从可执行文件同级 resources/resources.db 等标准位置发现资源包
    config.resource_package = "resources.db";
#endif

    app::NanApplication application{config};

#if !defined(NDEBUG)
    // 开发版：直接扫描本地目录，改图换字体免重新打包
    if (const auto mounted = application.mount_directory("./assets", "assets"); !mounted) {
        log::warn("mount assets failed: {}", mounted.error().message);
    }
#endif

    // 继续注册字体、创建窗口...
}
```

> **ResourceKey 命名规则**：目录内文件名仅允许 **ASCII 小写字母 `a-z`、数字 `0-9`、`.`、`_`、`-`**（子目录用 `/` 分隔），不允许大写字母、空格或中文字符。

---

## 第二步：用 `nanres` 扫描、打包与生成编译期键常量

构建框架时会一并产出自包含的 `nanres` 命令行工具（仅需工具时也可 `-Dbuild_ui=false` 单独编译）。先在资源根目录准备一份 `resources.toml`（可用 `nanres init` 生成模板，声明 `package = "com.example.myapp"` 与 `[[roots]]`），再依次执行 manifest 模式四条命令：

```bash
# 1. 按 resources.toml 扫描并生成 TOML 锁文件（默认 resources.lock.toml）
nanres scan --lock resources.lock.toml

# 2. CI 校验：确认磁盘文件与锁文件哈希一致、无非法键名
nanres validate --lock resources.lock.toml

# 3. 打包成 resources.db（大文件自动分流到 external/）
nanres pack --lock resources.lock.toml --output ./dist_res

# 4. 可选：生成编译期常量头文件（直接读取 resources.toml，仅接受 --header）
nanres keys --header ./generated/res_keys.hpp
```

使用生成的常量头（命名空间为 `nandina::resource_keys::pkg_<escaped_package_id>`，常量类型为不含 `res://` 前缀的 `std::string_view`，传给 `widget::Image::source()` 时补上 `"res://"`）：

```cpp
#include "generated/res_keys.hpp"

namespace res_keys = nandina::resource_keys::pkg_comDOTexampleDOTmyapp;

auto banner = ui.make<widget::Image>()
    .source(std::string("res://") + std::string(res_keys::RESOURCE_ASSETS_BANNER_PNG))
    .image_scale(widget::ImageScale::cover)
    .width(scene::fill)
    .height(200.0F);
```

---

## 第三步：配置 `Image` 异步加载与自定义字体族

### 图片展示与异步预取

```cpp
auto photo = ui.make<widget::Image>()
    .source("res://assets/hero.jpg") // 支持静态字符串或 Signal<std::string>
    .image_scale(widget::ImageScale::cover)
    .load_mode(widget::ImageLoadMode::asynchronous)
    .placeholder_color(foundation::NanColor::from_rgb(0.92F, 0.92F, 0.94F))
    .width(scene::fill)
    .height(220.0F)
    .configure([](widget::Image& img) {
        img.set_prefetch_distance(160.0F); // 滚动接近视口 160px 内提前后台解码
    });
```

### 注册应用自定义字体族

在窗口创建前调用 `application.register_font_family(...)`。不需要手动配 CJK 回退——框架会自动把系统默认字体和内置兜底字体接在回退链后：

```cpp
#include <nandina/theme/font_request.hpp>

const auto ok = application.register_font_family(theme::FontFamilyDeclaration{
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

// 局部应用到某个 Label：
auto code = ui.make<widget::Label>("res://assets/banner.png")
    .font_family(resource::ResourceKey("families/app-mono"));
```

完整演示 `mount_directory` + 响应式 `Image` + `register_font_family` 的可运行工程见 [`getting_started/08_theme_and_resources/`](https://github.com/CvRain/NandinaExample/tree/main/getting_started/08_theme_and_resources)。

---

## 第四步：用 `portable_stage.py` 生成可重定位发布目录

把可执行文件与 `nanres pack` 产物组装成一套任意拷贝到别台机器都能直接运行的便携目录：

```bash
python3 tools/portable_stage.py \
    --executable ./buildDir/myapp \
    --resources ./dist_res \
    --output ./stage/myapp-1.0
```

产出目录结构：

```text
stage/myapp-1.0/
├── myapp                     # 可执行文件（从任意工作目录或桌面图标启动均可）
├── portable-stage.json       # 发布元数据
└── resources/
    ├── resources.db          # SQLite 资源包（PlatformResourceLocator 自动定位）
    └── external/             # 大体积外部资源（如有）
```

> 发布包内严禁包含软链接（`portable_stage.py` 会自动拦截）；Windows MinGW 发布时需一并携带运行时 DLL。

---

## 什么时候不要这样做

- **用相对当前工作目录（CWD）的 `./assets/foo.png` 裸读文件**：从文件管理器双击或创建桌面快捷方式启动后工作目录不在项目根目录，会立刻找不到文件；统一走 `res://` 与 `PlatformResourceLocator` / `nanres`。
- **把几百 MB 视频或用户可写配置文件塞进 `resources.db`**：资源包只面向**只读应用资产**；用户可写数据应写入 `PlatformResourceLocator::data_root()` / `config_root()` / `cache_root()`。
- **在长列表或网格中给所有大图强行设 `ImageLoadMode::synchronous`**：会在首帧同步解码阻塞 UI 线程造成明显卡顿；长列表大图应使用 `asynchronous`（或默认 `automatic`）。

## 常见问题

- **Q：为什么默认构造的 `NanApplicationConfig` 不会自动读取同目录的 `resources.db`？**
  A：1.0 契约中 `resource_package` 默认为空字符串，代表“不自动开包”（方便纯代码或无资源程序免报错启动）；发版时显式设为 `"resources.db"` 即可触发自动定位。
- **Q：如何做到本地开发免打包、发版切 `resources.db` 而业务代码零改动？**
  A：业务代码只认 `res://assets/...` 键；仅在 `main()` 启动入口用宏或命令行开关在 `mount_directory(...)` 与 `config.resource_package = "resources.db"` 间切换即可。

## 延伸阅读

- 入门配套工程：[`getting_started/08_theme_and_resources/`](https://github.com/CvRain/NandinaExample/tree/main/getting_started/08_theme_and_resources)
- 相关专题：[08 · 定制品牌主题、明暗切换与 `styles.toml`](08_theming_and_branding.md)、[11 · 性能诊断与常见排错清单](11_troubleshooting_and_performance.md)
- 组件参考：[`Image`](../components/image.md)、[`Label`](../components/label.md)、[`Avatar`](../components/avatar.md)
- 原理参考：[资源系统、字体与纹理缓存](../references/resources_and_fonts.md)、[构建与工程接入](../references/build_and_integration.md)
