# 构建与工程接入

本文面向使用 NandinaUI 1.0 构建桌面应用的 C++26 开发者，系统说明支持平台、工具链要求、工程接入方式、第三方依赖管理、全部构建选项、头文件稳定度分层以及常见构建排错方法。

---

## 1. 分发定位与当前边界

NandinaUI 1.0 以 **Meson 源码集成 + 静态库** 为唯一主线分发方式：

- **源码可控、无系统运行时惊喜**：核心第三方依赖通过 Meson wrap 或入库源码固定版本并默认静态编入，无需向用户机器预装额外运行时库。
- **零 Git 子模块**：仓库不包含 `.gitmodules`，克隆主仓即可通过 Meson 自动拉取并构建全部代码依赖。
- **不承诺跨编译器预编译 ABI**：由于公开头广泛使用 C++26 特性与模板构建器，1.0 不分发跨编译器/跨配置的预编译动态库（`.so` / `.dll`）。
- **CMake 与 C++20 Modules 边界**：NandinaUI 内部会调用 CMake 构建部分第三方子项目（如 SDL3、spdlog），但 **1.0 暂不提供可被外部 `find_package()` 或 `add_subdirectory()` 消费的 CMake 包**（规划于后续 1.1 周期），也暂不以 C++20 Modules 形态导出接口。

---

## 2. 支持平台与工具链要求

### 2.1 平台支持矩阵

| 平台 | 支持等级 | 窗口系统 / 渲染后端 | 说明 |
| --- | --- | --- | --- |
| **Linux 桌面** | **正式支持** | Wayland / X11（SDL3 + Vulkan/SPIR-V 或软件回退） | 1.0 完整验证与回归覆盖平台 |
| **Windows（MSVC / MSYS2 UCRT64）** | **实验性 / 预览** | Win32（SDL3 + D3D12/DXIL 优先） | 实测可完整构建与运行；原生 MSVC 零外部系统库依赖 |
| **macOS** | **不支持** | — | 暂未纳入验证与支持范围 |

### 2.2 编译器与构建工具

NandinaUI 项目默认以 `cpp_std=c++26,c++latest` 编译，同时要求可用的 C 编译器（仅用于编译随源码分发的 SQLite amalgamation）：

| 工具 | 最低版本要求 | 备注 |
| --- | --- | --- |
| **GCC** | ≥ 16 | Linux / MSYS2 UCRT64 |
| **Clang** | ≥ 21 | Linux 推荐（Debian 13 / Ubuntu 24.04 可通过 `apt.llvm.org` 安装） |
| **MSVC** | ≥ 19.50（Visual Studio 2026） | 启用 `/std:c++latest`，工程自动附加 `/utf-8`、`-DNOMINMAX`、`-DWIN32_LEAN_AND_MEAN` |
| **Meson** | 建议 ≥ 1.7 | 若发行版仓库版本偏旧，建议使用 `pipx install meson` 或 `pip install meson` |
| **Ninja** | 任意现代版本 | Meson 默认后端 |
| **CMake** | 任意现代版本（≥ 3.20） | 供 Meson `cmake.subproject()` 配置 SDL3、spdlog 等上游 CMake 依赖 |
| **Python 3** | ≥ 3.11 | 驱动内嵌资源脚本与 `nanres` 构建辅助器 |

### 2.3 系统级开发依赖

- **Linux（Debian / Ubuntu / Fedora）**：需要 `pkg-config`、OpenSSL ≥ 3.0（仅 `resource_tools=true` 时用于资源哈希）、zlib、OpenGL/EGL 与窗口系统开发头（X11：`libx11` / `libxrandr` / `libxinerama` / `libxcursor` / `libxi`；Wayland：`libwayland` / `libxkbcommon` / `wayland-protocols` / `libdecor`）。
- **Windows（原生 MSVC，推荐）**：**零外部系统包依赖**。资源 SHA-256 直接使用 Windows 内置 CNG `bcrypt`，系统偏好与字体发现直接使用系统库（`advapi32`、`user32`、`dwrite.dll` 动态加载），无需安装 OpenSSL、vcpkg 或 MSYS2。
- **Windows（MSYS2 UCRT64，备选）**：安装 `mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,openssl,git,zlib,python}` 即可。

---

## 3. 两种工程接入方式

### 3.1 方式一：Meson Subproject / Wrap 接入（推荐）

这是最标准的集成方式。你可以将 NandinaUI 放入应用的 `subprojects/` 目录（直接克隆或使用 `.wrap` 文件声明）。

#### 目录布局

```text
my_app/
├── meson.build
├── src/
│   └── main.cpp
└── subprojects/
    └── NandinaUI.wrap      # 或直接将 NandinaUI 源码放入 subprojects/NandinaUI/
```

如果使用 `.wrap` 文件自动拉取固定版本，可在 `subprojects/NandinaUI.wrap` 中写入：

```ini
[wrap-git]
url = https://github.com/CvRain/NandinaUI.git
revision = <指定的版本 tag 或完整 commit>
depth = 1
```

#### 在应用的 `meson.build` 中消费

```meson
project(
    'my_desktop_app',
    'cpp',
    version: '0.1.0',
    meson_version: '>= 1.3.0',
    default_options: ['warning_level=3', 'cpp_std=c++26,c++latest'],
)

nandina = subproject(
    'NandinaUI',
    default_options: [
        'build_tests=false',
        'showcase=false',
        'physics2d=disabled',
    ],
)
nandina_dep = nandina.get_variable('nandina_dep')

executable(
    'my_desktop_app',
    ['src/main.cpp'],
    dependencies: [nandina_dep],
)
```

> **提示**：作为子项目引入时，NandinaUI 内部会自动跳过主仓库的 `showcase` 与单元测试目标，但显式传入 `build_tests=false` 与 `showcase=false` 可进一步明确构建意图并避免拉取 Catch2。

#### 导出的 Meson 依赖变量

通过 `nandina.get_variable(...)` 可按需获取以下目标：

| 变量名 | 可用条件 | 用途 |
| --- | --- | --- |
| `nandina_dep` | `build_ui=true` | 完整 UI 框架依赖（静态库、头文件目录与传递依赖，绝大多数应用只需此项） |
| `resource_core_dep` | 始终可用 | 资源标识、流与管理器协议核心（不含具体存储后端） |
| `resource_runtime_dep` | 始终可用 | 资源运行时（内存/目录/内置后端；开启 `resource_sqlite` 时包含 SQLite 后端） |
| `resource_build_dep` | `resource_tools=true` | 资源扫描、清单解析与打包算法库（供自定义构建工具使用） |
| `nandina_resource_toolchain` | `resource_tools=true` 或配置了 `external_nanres` | 字典对象，包含 `nanres`、`build_helper`、`stage_helper` 与构建模板 `template` |

如果应用使用 `resources.toml` 在构建期打包 `resources.db`，可直接复用 `nandina_resource_toolchain`：

```meson
res_tc = nandina.get_variable('nandina_resource_toolchain')

app_resources = custom_target(
    'my_app_resources',
    input: files('assets/resources.toml'),
    output: 'resources',
    command: [
        res_tc['build_helper'],
        'build',
        res_tc['nanres'],
        '@INPUT@',
        '@OUTPUT@',
    ],
    build_by_default: true,
    build_always_stale: true,
)
```

### 3.2 方式二：源码树直接集成与离线构建

在企业内网、离线构建机或需要把依赖归档随源码一同审计的场景下，推荐按以下步骤预热并离线构建：

```bash
# 1. 在联网环境预热所有 Meson wrap 源码到 subprojects/
meson subprojects download

# 2. 在无网环境执行完全离线配置与编译
meson setup buildDir --wrap-mode=nodownload --buildtype=release
meson compile -C buildDir
```

> **注意**：`meson subprojects download` 会把 `wrap-git` 依赖检出到 `subprojects/<name>/` 目录。做离线缓存或源码归档时，需要保留这些已检出的子目录（不仅仅是 `subprojects/packagecache/`）。

#### 检查实际解析结果：`deps.json`

每次 `meson setup` 都会在构建目录根目录生成一份机器可读的 `deps.json`（同时在配置日志中打印 `[deps] sdl3 -> <source> <version>`），清晰记录 SDL3 是否启用、实际来源（`vendored` / `system` / `disabled` / `unavailable`）、版本号、链接方式以及固定 commit：

```json
{
  "schema": 1,
  "deps": [
    {
      "name": "sdl3",
      "enabled": true,
      "source": "vendored",
      "version": "3.4.18",
      "min": "3.4.0",
      "pin": "829a65d769d935c4852f8159e964312c0957260a",
      "pin_version": "3.4.18",
      "revision": "829a65d769d935c4852f8159e964312c0957260a",
      "path": "subprojects/SDL3",
      "resolved_by": "cmake.subproject",
      "method": "cmake",
      "linkage": "static",
      "license": "zlib"
    }
  ]
}
```

当 `sdl3_source=system` 时，`pin` / `pin_version` / `revision` 为 `null`，`linkage` 报告为 `"unknown"`（由发行版 `pkg-config` 决定），方便 CI 审计与故障排查。

---

## 4. 第三方依赖清单

NandinaUI 将所有核心第三方库分为**按固定 commit 拉取的 wrap 源码**与**直接入库的单文件源码**两类，默认全部静态编译进应用，避免目标机缺少共享库或版本漂移。

### 4.1 随代码拉取与入库的依赖

| 依赖库 | 用途 | 获取机制 | 构建方式 | 参与条件 |
| --- | --- | --- | --- | --- |
| **SDL3**（≥ 3.4.0，固定 3.4.18） | 窗口、输入事件、系统外观、2D/GPU 渲染 | `wrap-git`（默认 vendored） | CMake 子项目 | `build_ui=true` 且 `sdl_backend!=disabled` |
| **FreeType** | 字体解析与字形栅格化 | `wrap-git` | 原生 Meson | `build_ui=true` |
| **HarfBuzz** | 复杂文字整形（连字、变音、多语种） | `wrap-git` | 原生 Meson | `build_ui=true` |
| **FriBidi** | Unicode 双向文本（RTL/LTR）重排 | `wrap-git` | 原生 Meson | `build_ui=true` |
| **utf8proc** | Unicode 规范化、字素簇与属性查询 | `wrap-git` | CMake 子项目 | `build_ui=true` |
| **spdlog** | 结构化分级日志 | `wrap-git` | CMake 子项目 | `build_ui=true` |
| **toml++** | 样式文档（`styles.toml`）与资源清单解析 | `wrap-git` | CMake 子项目 | `build_ui=true` 或 `resource_tools=true` |
| **nlohmann/json** | JSON 解析与元数据读写 | `wrap-git` | 原生 Meson | `build_ui=true` |
| **Box2D** | 可选 2D 刚体物理引擎 | `wrap-git` | CMake 子项目 | `build_ui=true` 且 `physics2d=enabled` |
| **Catch2** | 单元测试框架 | `wrap-git` | 原生 Meson | 仅主项目且 `build_tests=true` |
| **SQLite**（amalgamation） | `resources.db` 资源包读写 | 直接入库 `third_party/sqlite3` | 内置静态库（C） | `resource_sqlite!=disabled` 或 `resource_tools=true` |
| **stb**（`stb_image` / `stb_image_resize2`） | 后端无关 CPU 图片解码与重采样 | 直接入库 `third_party/stb` | 仅头文件 | `build_ui=true` |
| **内嵌兜底字体**（250 KB） | 系统字体不可用或确定性模式下的基础字形 | 直接入库 `nandina/assets/default_font/` | 构建期二进制内嵌 | 始终内置 |

> **SQLite 安全编译选项**：内置 SQLite 固定启用 `-DSQLITE_THREADSAFE=1`（匹配运行时多线程安全模式）与 `-DSQLITE_OMIT_LOAD_EXTENSION`（禁止资源包加载任意本地扩展）。

### 4.2 平台系统库

- **Linux**：`libdl`（按需动态加载 Fontconfig，无编译期硬依赖）、OpenSSL ≥ 3.0（仅 `resource_tools=true` 构建 `nanres` 时需要）、窗口系统与图形驱动运行库。
- **Windows**：`advapi32`、`user32`（用于读取辅助功能文字缩放与系统指标）；MSVC 构建 `nanres` 时链接系统 `bcrypt`。

---

## 5. 完整构建选项参考表

配置项目时通过 `-D<选项名>=<值>` 传入（或作为子项目的 `default_options`）。

| 选项 | 类型 | 默认值 | 可选值 | 作用说明 |
| --- | --- | --- | --- | --- |
| `build_ui` | boolean | `true` | `true` / `false` | 是否构建完整 UI 框架及图形/文本依赖。设为 `false` 时仅构建资源核心与 `nanres` 工具链，不拉取 SDL3/字体库 |
| `sdl_backend` | feature | `enabled` | `enabled` / `auto` / `disabled` | 是否构建内置 SDL3 渲染设备与平台窗口。`enabled` 下找不到 SDL3 直接报错；`disabled` 完全不查找也不下载 SDL3 |
| `sdl3_source` | combo | `vendored` | `vendored` / `system` / `auto` | 控制 SDL3 来源：`vendored` 强制使用固定源码；`system` 仅通过 `pkg-config` 查找系统 SDL3（≥ 3.4.0）；`auto` 先查系统再回退 vendored |
| `sdl3_linkage` | combo | `static` | `static` / `shared` | 仅对 `vendored` SDL3 生效，选择静态编入或生成共享库 `libSDL3_shared.so`；`system` 来源由系统 `pkg-config` 决定 |
| `linux_window_system` | combo | `auto` | `auto` / `wayland` / `x11` | 仅在 Linux + `vendored` SDL3 下生效，限定编译进 SDL3 的窗口系统驱动（`auto` 由 SDL 自动探测环境可用驱动） |
| `resource_sqlite` | feature | `enabled` | `enabled` / `auto` / `disabled` | 是否构建运行时 `SQLiteBackend`（用于读取 `.db` 资源包）。仅在显式 `disabled` 时关闭；开启后自动定义宏 `NANDINA_HAS_RESOURCE_SQLITE=1` |
| `resource_tools` | boolean | `true` | `true` / `false` | 是否构建本机 `nanres` 打包工具与 `resource_build_dep`。交叉编译时必须设为 `false` |
| `external_nanres` | string | `''` | 可执行文件路径或命令名 | 当 `resource_tools=false` 时指定外部预构建的 `nanres` 工具；配置期自动校验 `nanres schema` 为 `1` 且 `--version` 可用 |
| `physics2d` | feature | `disabled` | `disabled` / `auto` / `enabled` | 是否启用可选的 Box2D 3.x 2D 物理桥接模块；开启后自动定义宏 `NANDINA_HAS_PHYSICS2D=1` |
| `showcase` | boolean | `true` | `true` / `false` | 是否构建官方组件实验室 `nandina_showcase`。仅在 NandinaUI 作为主项目时生效（子项目自动跳过） |
| `build_tests` | boolean | `true` | `true` / `false` | 是否构建并注册自动化测试（拉取 Catch2）。仅在 NandinaUI 作为主项目时生效 |
| `doc_snapshots` | boolean | `false` | `true` / `false` | 是否构建组件文档交互查看器与批量离屏截图工具（仅主项目维护文档时使用） |
| `cpp_rtti` | builtin boolean | `true` | `true` / `false` | Meson 内置编译器选项。NandinaUI 不依赖 C++ RTTI，支持以 `-Dcpp_rtti=false` 完整编译并运行 |

> **主仓库辅助开发选项**：`window_tests`（feature，默认 `auto`）控制是否执行需要真显示器的窗口生命周期测试；`sdl_page_probe`（默认 `false`）与 `playground`（默认 `false`）仅用于框架自身验收与本地实验，应用工程无需设置。

### 5.1 条件编译宏

在应用代码中如需根据构建选项条件编译可选模块，可检查框架通过 `nandina_dep` 传递的编译宏：

| 宏 | 生效条件 |
| --- | --- |
| `NANDINA_HAS_SDL_BACKEND` | SDL3 后端已成功解析并编入 |
| `NANDINA_HAS_RESOURCE_SQLITE` | `resource_sqlite` 未被禁用 |
| `NANDINA_HAS_PHYSICS2D` | `physics2d` 已启用且 Box2D 已编入 |

---

## 6. 常见配置组合真值表

以下列出典型使用场景对应的推荐构建选项组合及注意事项：

| 场景 | 关键选项组合 | 产物与行为说明 |
| --- | --- | --- |
| **标准桌面应用（默认）** | `-Dbuild_ui=true -Dsdl_backend=enabled -Dsdl3_source=vendored -Dsdl3_linkage=static` | 静态链接固定版 SDL3 与字体栈，单个可执行文件无 SDL3 外部 DSO 依赖 |
| **发行版系统包构建** | `-Dsdl3_source=system` | 通过 `pkg-config` 链接系统 SDL3（须 ≥ 3.4.0）；缺失或版本不足时配置期直接报错 |
| **便携目录分发（共享 SDL3）** | `-Dsdl3_source=vendored -Dsdl3_linkage=shared` | 生成 `libSDL3_shared.so`（无 `.so.0` 后缀）；打包分发时须随应用一起放入 `lib/` 并配置 `$ORIGIN/../lib` RUNPATH |
| **纯资源工具链（CI / 资产管线）** | `-Dbuild_ui=false -Dresource_tools=true` | 仅编译 `resource_core`、`resource_build` 与 `nanres` 可执行文件，零图形/字体/窗口依赖 |
| **无 SQLite 轻量运行时** | `-Dresource_sqlite=disabled -Dresource_tools=false` | 移除 SQLite 源码编译；应用改用内置/目录/内存资源后端（此时若配置 `resource_package` 启动会报错） |
| **无头 / 自定义平台后端** | `-Dsdl_backend=disabled -Dshowcase=false` | 不查找也不下载 SDL3；打开窗口前须通过 `NanWindow::set_platform_window()` 注入自定义 `IPlatformWindow` |
| **交叉编译 + 外部 `nanres`** | `-Dresource_tools=false -Dexternal_nanres=/path/to/host/nanres` | 跳过宿主机工具编译，使用预构建的 `nanres`（须通过 schema `1` 握手）参与目标平台资源打包 |
| **无 RTTI 构建** | `-Dcpp_rtti=false` | 关闭 C++ RTTI 减小二进制体积；路由类型键、Store 键与节点向下转换均完全可用 |
| **启用 2D 物理** | `-Dphysics2d=enabled` | 编入 Box2D 桥接；`<box2d/box2d.h>` 被完全隔离在实现文件内，不污染应用包含路径 |

---

## 7. 头文件稳定度分层与包含建议

NandinaUI 将源码树中所有头文件（共 229 个）划分为三个明确的稳定度层级，并通过自动化检查保证 **所有 `public` 头文件不依赖 `experimental` 或 `internal` 头文件，也不泄露底层引擎（FreeType、HarfBuzz、SDL3、Box2D 等）类型**：

| 层级 | 数量 | 含义与稳定性承诺 | 推荐包含对象 |
| --- | --- | --- | --- |
| **`public`** | 178 | 1.0 正式对外契约，独立可包含，语义与签名受稳定承诺保护 | **所有应用代码**、自定义组件与平台宿主适配器 |
| **`experimental`** | 22 | 允许外部使用的高级/底层或可选扩展接口，未来可能随架构演进调整 | 物理扩展（`physics2d/physics_world2d.hpp`）、SQLite 资源包读取器、底层字体/整形引擎或低层绘制辅助 |
| **`internal`** | 29 | 仅为源码构建闭包携带的内部实现（位于 `detail/`、`widget/internal/`、`render/backends/` 等），无任何兼容承诺 | **严禁应用代码包含** |

### 7.1 推荐的头文件包含方式

公共头文件统一以 `nandina/` 为根目录前缀，使用尖括号包含：

```cpp
// 应用、窗口、页面与路由
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_window.hpp>
#include <nandina/app/nan_page.hpp>
#include <nandina/app/nan_router.hpp>

// 常用内置组件与声明式 DSL（汇总头）
#include <nandina/widget/controls.hpp>

// 响应式状态（Signal / Computed / Effect / Batch / Scope）
#include <nandina/reactive/reactive.hpp>

// 主题与样式文档
#include <nandina/theme/builtin_themes.hpp>
#include <nandina/theme/style_document.hpp>
```

> **性能小贴士**：`<nandina/widget/controls.hpp>` 是便捷汇总头，适合快速原型或小型页面；大型工程在单个翻译单元中只用到少量组件时，直接包含具体组件头（如 `<nandina/widget/button.hpp>`、`<nandina/widget/label.hpp>`、`<nandina/widget/layout.hpp>`）能显著缩短增量编译时间。

---

## 8. 常见构建排错

### 8.1 编译器报 C++26 语法或标准库缺失

- **现象**：编译期提示未知选项 `-std=c++26`、缺少 `std::expected` / `std::move_only_function` 等。
- **排查**：确认 GCC ≥ 16、Clang ≥ 21 或 MSVC ≥ 19.50。Linux 上如果系统默认 `g++` 版本较老，在首次 `meson setup` 时显式指定编译器环境变量：
  ```bash
  CC=clang-21 CXX=clang++-21 meson setup buildDir
  ```

### 8.2 升级框架后复用旧构建目录链接报错

- **现象**：`ar` 或链接器报 `No such file or directory`，指向已删除或重命名的 `.o` 文件。
- **原因**：GNU thin archive 在源文件增删后可能残留旧对象路径索引。
- **解决**：清空并重新创建构建目录（`rm -rf buildDir && meson setup buildDir`）。

### 8.3 `-Dsdl3_source=system` 提示未找到 SDL3

- **现象**：配置失败，提示 `sdl_backend=enabled 但 sdl3_source=system 未解析到 SDL3 >= 3.4.0`。
- **排查**：运行 `pkg-config --modversion sdl3` 检查系统是否已安装 ≥ 3.4.0 的 SDL3 开发包；如果系统未提供或版本偏低，保持默认 `-Dsdl3_source=vendored` 即可，框架不会在 `system` 模式下静默回退。

### 8.4 离线构建提示无法访问网络

- **现象**：在带 `--wrap-mode=nodownload` 的环境中提示缺少 `subprojects/SDL3` 等目录。
- **解决**：先在联网机器执行 `meson subprojects download` 完整检出所有 wrap 目录，再将整个工作树（包含 `subprojects/*`）拷贝至离线环境构建。

### 8.5 Windows MSVC 构建混入 MinGW 头文件

- **现象**：在同时安装了 Visual Studio 与 MSYS2 的 Windows 机器上，FreeType 或 CMake 子项目报 MinGW 头文件冲突。
- **解决**：从干净的 **x64 Native Tools Command Prompt for VS** 启动终端，确保 `PATH` 中不包含 MSYS2 的 `bin` 目录后再执行 `meson setup`。

### 8.6 交叉编译报 `Local nanres currently requires a native build`

- **现象**：配置交叉编译时报错退出。
- **原因**：资源打包工具 `nanres` 需在构建机本机运行。
- **解决**：先在宿主机以 `-Dbuild_ui=false -Dresource_tools=true` 编出本机 `nanres`，交叉编译目标平台时传入 `-Dresource_tools=false -Dexternal_nanres=/path/to/host/nanres`。

### 8.7 共享链接 SDL3 后独立拷贝可执行文件无法启动

- **现象**：使用 `-Dsdl3_linkage=shared` 编译后，把可执行文件拷贝到其他目录运行报 `cannot open shared object file: libSDL3_shared.so`。
- **解决**：一般桌面发布建议保持默认的静态链接（`-Dsdl3_linkage=static`）。若确需共享链接，请以 `app/bin/<exe>` + `app/lib/libSDL3_shared.so` 的目录结构分发，并为可执行文件配置 `$ORIGIN/../lib` RUNPATH。

---

## 延伸阅读

- [窗口与应用生命周期](application_and_window.md)：了解应用入口层级、每帧管线、高 DPI 与异步调度。
- [认识 NandinaUI](../getting_started/1_overview.md) 与 [第一个窗口](../getting_started/2_first_window.md)：循序渐进跑通第一个完整程序。
- [参考手册总览](README.md)：查阅其余核心概念与机制手册。
- 面向维护者的底层策略记录：[构建系统范围](../engineering/build_system_scope.md)、[第三方依赖策略](../engineering/dependency_policy.md)、[公共头文件表面](../engineering/sdk_surface.md)。
