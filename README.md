![nandina_cover](docs/images/nandina_cover_1.jpg)

<div align="center">

# NandinaUI · 南天竹

**一个面向 Linux 桌面的 C++26 原生 GUI 框架 —— 让用 C++ 写桌面应用变得顺手。**

[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Version](https://img.shields.io/badge/version-1.0.0--rc.1-blue.svg)](release-metadata.toml)
[![C++](https://img.shields.io/badge/C%2B%2B-26-00599C.svg)]()
[![CI](https://github.com/CvRain/NandinaUI/actions/workflows/ci.yml/badge.svg)](https://github.com/CvRain/NandinaUI/actions/workflows/ci.yml)

</div>

## 简介

NandinaUI（南天竹）是一个使用 **C++26** 编写、基于 **Meson** 构建的原生桌面 GUI 框架。它基于场景树和控件对象构建界面，提供声明式界面写法、响应式状态、主题系统、动画、资源管理与页面导航。你可以用流畅的链式 DSL 组织界面，也能随时直接拿到控件对象进行精细控制。

设计上吸取了多个成熟生态的优点：类似 Angular 的页面与响应式思路、Shadcn 风格的语义配色与组件配方、Slint 的脏区局部更新机制，以及 Qt 风格的信号交互体验。

> **当前阶段**：项目已进入 **`1.0.0-rc.1`** 发布候选阶段（1.0 核心公开 API 已冻结，新版 13 页 `showcase` 与双端 52 项视觉回归金标准已完成，当前聚焦缺陷修复、阶段 3 人类可读文档/示例完善与阶段 4 残余实机验收）。正式支持 **Linux 桌面（Wayland / X11）**源码集成；**Windows（原生 MSVC 与 MSYS2 UCRT64）**已通过实体机验证并接入实验性 MSYS2 CI（暂列实验性/预览支持）；暂不支持 macOS。

## 核心特性

- **强类型声明式 DSL（零补全污染）**：基于 CRTP 能力 Mixin 的 `NodeBuilder<Node>`，按控件真实能力精准暴露链式接口，常用属性统一支持静态值与响应式源重载（如 `.text(value_or_signal)`、`ui.row()` / `ui.column()` / `ui.make<T>()`），并开放 `BuilderExtension` 供自定义组件扩展，同时随时可直接取出具体控件对象进行精细控制。
- **真依赖图响应式状态**：内置自动依赖追踪的 `Signal`、`Computed`、`Effect` 与批处理事务（`batch`），配合局部脏区更新与按需重绘（`FrameMode::on_demand`），数据变化无中间态抖动且静止时零无谓渲染。
- **统一跨平台文本排版管线**：完整集成 FreeType + HarfBuzz + FriBidi + utf8proc，结合系统默认字体自动发现、对称 half-leading 垂直居中与 4 档四分之一像素横向亚像素图集，保障复杂文字整形、双向文本（BiDi）与多端一致的排版清晰度。
- **丰富的桌面组件与完整无障碍**：内置 46 个常用组件，涵盖表单输入、窗口化虚拟数据视图（`DataTable` / `ListView` / `TreeView`）、覆盖式自动隐藏与阻尼平滑滚动条、浮层菜单、抽屉与弹窗；全部 33 个无障碍语义角色、键盘导航与 `on_semantics_action` 均已完成接线。
- **灵活的布局体系**：提供排列容器（`Column`、`Row`、`Flex`、`Wrap`、`Grid`、`ScrollView`、`Resizable`、`AspectRatio`）以及支持父子/兄弟相对定位的锚点画布（`AnchorCanvas`）。
- **可验证的主题系统**：支持亮暗外观与减弱动效自动跟随系统，内置 4 套 OKLCH 配色主题族（`default` / `butter` / `fluent` / `material`）、多方案目录与原子提交的 `styles.toml` 样式定制，并提供 WCAG 对比度诊断门禁。
- **清晰的架构分层与工程门禁**：11 模块单向无环分层（机械门禁守卫循环依赖与第三方头文件隔离）、实例级状态归属无全局单例、SDL3 + Vulkan/D3D12 生产 SDF 矢量渲染、独立资源打包工具 `nanres`、可选 Box2D 2D 物理桥接，以及覆盖 Linux 与 Windows 的全量测试、ASan/UBSan/LSan、no-RTTI 与双端 52 项视觉回归金标准。

## 生态与仓库划分

为了让主仓库保持轻量、易于集成，NandinaUI 的代码按职责拆分在四个仓库中：

- **NandinaUI（本仓库）**：核心 UI 框架、`showcase` 官方组件视觉参考程序、自动化测试与文档。
- **[NandinaExample](https://github.com/CvRain/NandinaExample)**：独立的完整示例应用仓库，已收录与入门指南和主题指南对应的可编译运行工程，并与主仓文档互相链接。
- **[NandinaExtension](https://github.com/CvRain/NandinaExtension)**：可选扩展仓库，用于承载系统信息、硬件查询、桌面环境便捷接口等附加功能。
- **[NandinaCLI](https://github.com/CvRain/NandinaCLI)**：NandinaUI 的独立项目工作流及 SDK 获取工具（起步阶段，尚未正式启动开发工作）。

## 模块结构

| 模块 | 职责 |
| --- | --- |
| `foundation` | 颜色、几何、布局约束、基础动画值、UTF-8、JSON 与日志 |
| `reactive` | 响应式信号图、`Computed` / `Effect` 与属性绑定 |
| `resource` | 资源清单、内置/目录/内存/SQLite 后端与运行时管理 |
| `theme` | 设计令牌、亮暗主题、组件配方与样式文档 |
| `render` | SDL3 渲染设备、图片解码、纹理缓存与 SDF 图元 |
| `text` | 字体加载、字形图集、系统字体发现与复杂文本整形 |
| `scene` | 场景树、控件基类、锚点布局、动画调度与浮层托管 |
| `semantics` | 无障碍语义树与交互动作 |
| `widget` | 声明式 DSL、布局原语与 46 个内置组件 |
| `physics2d` | 可选 Box2D 2D 物理桥接（默认关闭） |
| `app` | 应用入口、窗口循环、页面路由与异步任务调度 |

## 内置组件一览

| 类别 | 组件 |
| --- | --- |
| 内容与展示 | `Label`、`Image`、`Avatar`、`Badge`、`Chip`、`Divider`、`ProgressBar`、`Spinner`、`Skeleton`、`EmptyState`、`Card`、`Collapsible`、`Accordion`、`AspectRatio`、`Resizable`、`Table`、`DataTable`、`ListView`、`TreeView` |
| 输入与选择 | `Button`、`Checkbox`、`Switch`、`RadioButton` / `RadioGroup`、`Slider`、`TextField`、`TextArea`、`Select`、`Combobox`、`Tabs`、`Toggle`、`ToggleGroup`、`ButtonGroup`、`Breadcrumb`、`Pagination` |
| 浮层与反馈 | `Dialog`、`AlertDialog`、`Sheet`、`Popover`、`DropdownMenu`、`ContextMenu`、`CommandPalette`、`HoverCard`、`Tooltip`、`Alert` |
| 交互扩展 | `PointerArea`、`GestureArea` |
| 布局与滚动 | `Column`、`Row`、`Flex`、`FlexItem`、`Wrap`、`Stack`、`Padding`、`Center`、`Expanded`、`Grid`、`ScrollView`、`AnchorCanvas` |

更多用法与编写进度见[组件手册](docs/components/README.md)与[文档覆盖率看板](docs/components/coverage.md)。

## 快速开始

### 环境要求

- **操作系统**：Linux 桌面（Wayland 或 X11，正式支持）；Windows（原生 MSVC / MSYS2 UCRT64，已实测可用、暂列实验性支持）；暂不支持 macOS。
- **编译器**：GCC ≥ 16、Clang ≥ 21，或 **MSVC ≥ 19.50（Visual Studio 2026，`/std:c++latest`）**。
- **构建工具**：Meson（建议 ≥ 1.7）、Ninja、CMake、Python 3（Linux 与 MSYS2 另需 `pkg-config`）。
- **系统依赖**：Linux 需要 OpenSSL ≥ 3.0 与桌面窗口系统（X11 / Wayland）开发库；**Windows MSVC 构建零外部系统库依赖**（资源哈希直接使用 Windows 内置 CNG `bcrypt`）。

其余第三方库（SDL3、FreeType、HarfBuzz、FriBidi、utf8proc、spdlog、toml++、nlohmann/json、Catch2、Box2D 等）由 Meson 自动拉取并默认内置编译；默认字体在 Linux（桌面设置 + Fontconfig）与 Windows（系统消息字体 + DirectWrite）上自动发现系统默认字体，并仅随源码内嵌一份 250 KB 兜底字体，仓库不含任何 Git Submodule，直接克隆即可。

> **离线构建**：先执行 `meson subprojects download` 预热依赖，之后构建时加 `--wrap-mode=nodownload` 即可完全离线编译。

### 在 Linux 上安装依赖

<details>
<summary><strong>Debian / Ubuntu</strong></summary>

1. 安装系统库：

```bash
sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  git ca-certificates curl python3 python3-pip ninja-build pkg-config cmake \
  zlib1g-dev libssl-dev \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
  libgl1-mesa-dev libglu1-mesa-dev
```

如需 Wayland 开发支持，额外安装 `libwayland-dev libxkbcommon-dev wayland-protocols libdecor-0-dev`。

2. 安装支持 C++26 的编译器（GCC ≥ 16 或 Clang ≥ 21）：

| 发行版 | 建议做法 |
| --- | --- |
| Debian 13 / Ubuntu 24.04 | 通过 `https://apt.llvm.org/llvm.sh` 安装 `clang-21` |
| Ubuntu 25.10 | `sudo apt-get install -y clang-21` |
| Debian sid / Ubuntu 26.04 | `sudo apt-get install -y g++-16`（或 `clang-21`） |

3. 安装新版 Meson（Ubuntu 24.04 自带版本偏旧，建议用 `pipx install meson`）。

4. 配置并编译（首次配置时指定 `CC` 和 `CXX`）：

```bash
CC=clang-21 CXX=clang++-21 meson setup buildDir
meson compile -C buildDir
```

</details>

<details>
<summary><strong>Fedora</strong></summary>

1. 安装系统库：

```bash
sudo dnf install -y \
  git python3 ninja-build cmake pkgconf-pkg-config \
  zlib-ng-compat-devel openssl-devel \
  libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel \
  mesa-libGL-devel mesa-libGLU-devel
```

如需 Wayland 开发支持，额外安装 `wayland-devel libxkbcommon-devel wayland-protocols-devel libdecor-devel mesa-libEGL-devel`。

2. 安装编译器与 Meson：
   - Fedora 44+：`sudo dnf install -y gcc gcc-c++ meson`
   - Fedora 43：`sudo dnf install -y clang meson`（配置时加 `CC=clang CXX=clang++`）

3. 配置并编译：

```bash
meson setup buildDir
meson compile -C buildDir
```

</details>

<details>
<summary><strong>Windows（推荐 Visual Studio / MSVC，亦支持 MSYS2 UCRT64）</strong></summary>

#### 方式一：Visual Studio / MSVC（推荐，零外部系统库依赖）

需要 **Visual Studio 2026（MSVC ≥ 19.50，安装“使用 C++ 的桌面开发”与 CMake/Ninja 组件）** 与 Python 3，无需安装 MSYS2、OpenSSL 或 vcpkg：

1. 安装 Meson（若未使用 VS 自带 Ninja，可一并安装）：

```powershell
python -m pip install meson ninja
```

2. 打开 **x64 Native Tools Command Prompt for VS**（或导入 `vcvars64.bat`），在仓库根目录执行：

```bat
meson setup buildDir --buildtype=release
ninja -C buildDir
meson test -C buildDir --suite unit
```

编译完成后可直接运行 `.\buildDir\showcase\nandina_showcase.exe`（无需额外复制运行库 DLL）。若机器同时安装了 MSYS2，建议在干净的 VS 开发者终端中执行（不把 MSYS2 的 `bin` 放在 `PATH` 最前），避免 `pkg-config` 混入 MinGW 头文件。

#### 方式二：MSYS2 UCRT64（GCC ≥ 16，备选）

在 **MSYS2 UCRT64** 终端中运行：

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,openssl,git,zlib,python}
python -m pip install meson
meson setup buildDir --buildtype=release
meson compile -C buildDir
meson test -C buildDir --suite unit
```

编译后会自动将所需的 MinGW 运行时 DLL 复制到可执行文件旁，可直接运行 `./buildDir/showcase/nandina_showcase.exe`。

</details>

### 创建你的第一个 NandinaUI 应用

1. 初始化一个 Meson C++ 项目，并把 NandinaUI 放进 `subprojects/`：

```bash
mkdir hello_nandina && cd hello_nandina
meson init --name hello_nandina --language cpp
mkdir subprojects
git clone https://github.com/CvRain/NandinaUI.git subprojects/NandinaUI
```

2. 编辑 `meson.build`：

```meson
project(
  'hello_nandina',
  'cpp',
  version : '0.1',
  meson_version : '>= 1.3.0',
  default_options : ['warning_level=3', 'cpp_std=c++26,c++latest'],
)

nandina = subproject(
  'NandinaUI',
  default_options: ['build_tests=false', 'showcase=false', 'physics2d=disabled'],
)
nandina_dep = nandina.get_variable('nandina_dep')

executable(
  'hello_nandina',
  ['hello_nandina.cpp'],
  dependencies : [nandina_dep],
)
```

3. 编辑 `hello_nandina.cpp`：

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
        [](const widget::BuildContext& ui) {
            return ui.center()
                .child(ui.make<widget::Label>("Hello, NandinaUI!"))
                .build();
        }
    );
}
```

4. 编译并运行：

```bash
meson setup buildDir
meson compile -C buildDir
./buildDir/hello_nandina
```

![运行效果](docs/images/z_hello_nandina.png)

### 常用构建选项

- `-Dsdl3_source=vendored|system|auto`：控制 SDL3 来源（默认 `vendored` 静态编译）。
- `-Dlinux_window_system=auto|x11|wayland`：选择 Linux 窗口系统驱动。
- `-Dbuild_ui=false`：仅构建独立的资源打包工具 `nanres`（不依赖图形库与字体库）。
- `-Dresource_tools=false`：跳过本地 `nanres` 构建（也可配合 `-Dexternal_nanres=/path/to/nanres` 使用外部工具）。
- `-Dphysics2d=enabled`：开启可选的 Box2D 2D 物理模块。

## 文档导航

- **[文档总览](docs/README.md)**：了解所有文档目录的定位与分工。
- **[入门指南](docs/getting_started/README.md)**：从零创建窗口、按钮、布局、响应式状态、路由到主题与资源（8/8 已完成）。
- **[主题指南](docs/guide/README.md)**：高频操作速查（可直接复制）、11 篇场景实战专题与 4 个综合案例（16/16 已完成）。
- **[组件手册](docs/components/README.md)**：全部 46 个内置组件与布局容器的 API、交互规则与无障碍行为（47/47 已完成）。
- **[参考手册](docs/references/README.md)**：面向应用开发者的 8 篇核心概念与机制参考手册（8/8 已完成）。
- **[工程文档](docs/engineering/README.md)**：面向框架维护者的架构契约、开发流程与 1.0 路线图。
- **[变更日志](CHANGELOG.md)**：版本演进、1.0 冻结能力摘要与已知边界。
- **[开发故事](stories/README.md)**：项目开发过程中的踩坑复盘与设计演进记录。

## 迈向 1.0 的开发计划

框架的核心能力（布局、文本、主题、浮层、输入焦点、46 个内置组件、资源工具链与视觉回归门禁）已基本就绪。迈向 **1.0.0** 的四个阶段进展如下：

1. **1.0 API 冻结前收口（已完成）**：修复密码语义明文、消除公开头中的内部类型泄露、清理历史兼容别名；补齐 `Select` 与菜单族的长列表滚动、三态 `Checkbox` 等高频交互短板；拍板剩余 DSL 命名并冻结 1.0 公开头文件清单（178 `public`）。
2. **重写 `showcase` 与重建基线（已完成）**：基于冻结后的 1.0 API 完成 13 页官方组件实验室并覆盖全部 46 个公开组件，完成 26 条 Linux CPU/SDF 视觉基线与 Release 性能基线。
3. **完善文档与外部生态（主体已完成）**：已完成全部面向应用开发者的四套主文档（入门指南 8/8、主题指南与速查 16/16、组件手册 47/47、参考手册 8/8）与 `NandinaExample` 配套可运行工程；后续按需推进 `NandinaExtension` 与发版辅助速查。
4. **多环境验收与发版（进行中）**：已完成 Windows 11 实机双工具链（MSVC / MSYS2）与新版 13 页 26 项视觉基线审批（全双端共 52 项）并切入 `1.0.0-rc.1`；当前收尾平台输入法（IME）与高 DPI 残余细节验收，随后执行完整发布检查并正式发布 `1.0.0`。

详细批次排期与验收标准见[开发路线](docs/engineering/development_roadmap.md)与[工程待办清单](docs/engineering/todo.md)。

## 主要外部依赖

| 领域 | 依赖库 |
| --- | --- |
| 窗口与渲染 | SDL3（≥ 3.4.0）、内置 stb 图片解码 |
| 文本排版 | FreeType、HarfBuzz、FriBidi、utf8proc |
| 配置与数据 | nlohmann/json、toml++、SQLite |
| 工具与测试 | spdlog、OpenSSL（Linux/MSYS2 资源哈希；Windows MSVC 使用系统内置 CNG `bcrypt`）、Box2D（可选物理）、Catch2（测试） |

## 致谢与灵感来源

NandinaUI 的设计与演进离不开开源社区的诸多前辈与同行项目，在此向以下生态、项目与基础库致以诚挚谢意：

- **设计理念参考**：[Angular](https://angular.dev/)（页面组织与响应式思路）、[shadcn/ui](https://ui.shadcn.com/)（语义设计令牌与组件配方体系）、[Slint](https://slint.dev/)（声明式界面与局部脏区更新理念）以及 [Qt](https://www.qt.io/)（信号交互体验与桌面控件工程实践）。
- **同行开源 C++ UI 项目交流与启发**：
  - **[KerneTile](https://github.com/Laster-dev/KerneTile)**：在高质量矢量与圆角裁剪工艺、Debug 期可视化诊断工具（UI Inspector / 帧遥测）、组件选型文档表达与 CMake 可重定位分发实践上带来了很多有益启发。
  - **[EUI-NEO](https://github.com/sudoevolve/EUI-NEO)**：在零第三方头外部 GPU 纹理借用契约、组件边界拾取与调试体验、轻量空间索引与坦诚明晰的工程边界文档范式上提供了极有价值的参考。
- **底层开源基础设施**：感谢 SDL3、FreeType、HarfBuzz、FriBidi、utf8proc、SQLite、stb、toml++、nlohmann/json、spdlog、Box2D、Catch2 与 Meson 等优秀开源项目，让一个易用的现代 C++ 桌面框架得以建立在可靠基石之上。
- 最后再次感谢各位前辈与开源项目的指导与帮助，这让笨拙的我在笨拙地探索与编码中找到了方向，也让一点点写、一点点测、先定边界再实现的策略得到印证。

## 许可证

本项目以 [MIT License](LICENSE) 开源。
