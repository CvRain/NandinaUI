# Windows 人工验收清单（GUI / GPU 依赖项）

> 2026-10-21 建立。自动门禁（Linux 全量测试、Linux golden、设备级 `sdf-device`）覆盖不了
> **Windows 桌面会话里的 GPU swapchain 与真实窗口观感**。通过 SSH 运行的进程位于 session 0，
> `SDL_CreateGPURenderer` 拿不到 swapchain（`0x887A0022`），所以下列检查必须在
> **控制台登录 / RDP 的桌面会话里**打开终端执行（不是 SSH 会话）。
>
> 每项都写明「怎么跑、期望什么、怎么回报」。跑完把退出码、截图路径与现象发我，我通过 SSH
> 拉取产物并更新 manifest / 报告。

## 0. 准备

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cd D:\CLang\NandinaUI
git pull --ff-only
# SDK 打包夹具（nandina-subproject-fixture / sdk-vendored-consumer）会收录全部 wrap 源码；
# 默认构建关闭 physics2d 但 box2d 源码仍需先下载，否则夹具报 wrap dependency source missing。
meson subprojects download
ninja -C buildDir
```

> 每项之间清掉上一项留下的环境变量（尤其是 `NANDINA_SDL_SDF`）：
>
> ```powershell
> Remove-Item Env:NANDINA_SDL_SDF -ErrorAction SilentlyContinue
> Remove-Item Env:NANDINA_SHOWCASE_THEME -ErrorAction SilentlyContinue
> ```
>
> 忘了清 `NANDINA_SDL_SDF=off` 时，`sdf_device_test` 现在会直接报
> `NANDINA_SDL_SDF=off disables the SDF path` 并退出 1，而不是抛几十条像素断言失败。

`ninja` 结束后 `buildDir\tests\*.exe` 与 `buildDir\showcase\nandina_showcase.exe` 旁会自动
复制运行库 DLL；静态 SDL3 构建不会出现 `libSDL3_shared.dll`（若出现说明构建目录残留，
删除即可）。

## 1. 真实窗口回归（默认主题）

```powershell
.\buildDir\showcase\nandina_showcase.exe
```

- 依次浏览 `overview` / `actions` / `inputs` / `display` / `data_views` / `dialogs` / `layout` / `theme_motion` 页面，滚动、hover、按下按钮、打开/关闭 dialog 与 sheet、在 `inputs` 页聚焦输入框检查闪烁光标；
- **期望**：页面结构与 Linux 截图一致（字体栅格化/DPI 不同导致的字宽差异是预期的），
  没有空白页、错位、闪烁、崩溃；
- **回报**：正常/异常；异常时截图 + 控制台最后 20 行日志。

## 2. 主题族切换（Butter / Fluent / Material 与暗色模式）

```powershell
$env:NANDINA_SHOWCASE_THEME = 'butter'
.\buildDir\showcase\nandina_showcase.exe
```

- Butter 已在 2026-12-10 调整为 **2D 扁平暖纸风格**（亮/暗两套卡片均无软阴影，`shadow_spread = 0`）；
  验收 `theme_motion` 与侧栏左下角实时切换 `Default` / `Butter` / `Fluent` / `Material` 及暗色模式：
- **期望**：明暗切换与主题族切换立即可见，无残留色块或低对比度文本；
- 若需单独验证 SDF 软阴影退化行为，以第 4 节 `sdf_device_test.exe --require-gpu --expect-format dxil` 为准。

## 3. 涟漪圆角裁剪

在 `actions` 页点击不同圆角/尺寸按钮：

- **期望**：涟漪圆形被**圆角容器轮廓**裁掉，圆角处不应出现溢出的圆角块；
- 对照 `NANDINA_SDL_SDF=off`：圆角处退化为方角裁剪（这是文档化的能力差异）；
- **回报**：动画中间帧截图（SDF 开/关各一张）或文字描述。

## 4. GPU 设备级验收（DXIL）

```powershell
Remove-Item Env:NANDINA_SDL_SDF -ErrorAction SilentlyContinue
.\buildDir\tests\sdf_device_test.exe --require-gpu --expect-format dxil
```

- **期望**：输出 `SDF device pixels, viewport scales, fallback, frame restore and eviction passed`，
  退出码 0；其中包含新增的 `shadow soft band`、`rounded corner cuts circle`、
  `circle edge cuts fill` 断言；
- **回报**：退出码 + 末尾几行。若报 `Cannot create GPU renderer` / swapchain 错误，说明仍在
  SSH 会话，请在桌面终端重跑。

## 5. Windows 13 页组件实验室 golden（Stage 4 重拍）

```powershell
meson configure buildDir -Dsdl_page_probe=true
meson setup --reconfigure buildDir
ninja -C buildDir
$pages = 'overview,foundations,actions,inputs,display,feedback,data_views,navigation,overlays,dialogs,layout,interaction,theme_motion'
python3 tools/capture_backend_golden.py --probe buildDir\probe\cross_platform\desktop\nandina_sdl_page_probe.exe --platform windows --pages $pages --modes sdf,cpu
```

- **期望**：输出 26 行 `captured ...`，新增 26 张 `candidates\*-windows.png`，manifest 出现
  26 条 `platform = "windows"` 的 candidate（Stage 2 已清理历史 14 条旧页面基线，当前 Windows 为 0 条）；
- **回报**：命令输出 + 告诉我「采完了」，我拉取 manifest 与 PNG 做确定性复核、目检并批准；
  如果 sdf 模式报 GPU/swapchain 错误，把错误发我，我把 SDF 路径继续标为待办。

## 6. Windows 性能基线（Stage 4，可选）

> 历史参考基线（2026-10-22 旧页面）归档在 [性能预算](performance_budget.md) §9；
> Stage 4 若需基于新版 13 页重采 Windows 参考基线，使用下方命令：

```powershell
meson setup buildDir-release --buildtype=release -Dsdl_page_probe=true --wrap-mode=nodownload
meson compile -C buildDir-release
python3 tools/backend_performance.py --probe buildDir-release\probe\cross_platform\desktop\nandina_sdl_page_probe.exe --pages overview,actions,layout --modes sdf,cpu --interaction none --repeats 5 --output probe\cross_platform\results\backend-report-windows-release-none.json
python3 tools/backend_performance.py --probe buildDir-release\probe\cross_platform\desktop\nandina_sdl_page_probe.exe --pages overview --modes sdf --interaction cycle --repeats 5 --output probe\cross_platform\results\backend-report-windows-release-sdf-cycle.json
```

- **期望**：两份 JSON 报告 + CSV 目录；报告里的数字只用于 Windows 自身对照，**不跨平台比较**；
- **回报**：告诉我「报告已生成」，我通过 SSH 拉取并归档到 `probe/baselines/`，在
  `performance_budget.md` 记录 Windows 基线（标明 CPU/SDF 路径与采集环境）。

## 7. 已验证记录（2026-10-21，桌面会话）

| 项 | 结果 | 证据 |
| --- | --- | --- |
| 1. 真实窗口回归 | 通过 | 维护者桌面截图：home / label / anchors（含暗色）布局、滚动、hover、dialog 正常 |
| 2. 软阴影 | 通过 | butter 主题下卡片阴影为柔和渐变；`NANDINA_SDL_SDF=off` 对照出现硬边与锯齿 |
| 3. 涟漪圆角裁剪 | 通过 | butter 主题按钮点击无溢出；`NANDINA_SDL_SDF=off` 退化为方角（符合能力差异） |
| 4. DXIL 设备测试 | 通过 | `--require-gpu --expect-format dxil` 退出 0；末尾 `SDF device pixels, viewport scales, fallback, frame restore and eviction passed`。直线 AA 的 MAE 0.048/0.078/0.081 与 Linux 记录一致；圆面积参考 max ≤17；新增 shadow/clip 断言通过 |
| 5. Windows SDF 页面 golden | **已批准** | home/label/anchors 三条 SDF approved；第二次采集逐字节一致（上传文件与仓库候选 sha 相同）；home 的 sha 与 CPU 基线相同（该页无 SDF 图元） |
| 6. 性能基线 | **已完成（2026-10-22，参考）** | CPU 路径经 SSH（`--renderer sdl2d`）、SDF 路径在桌面会话（DXIL，能力行确认软阴影/圆角裁剪生效）；4 份原始报告 + 8 条参考基线已入库，见[性能预算](performance_budget.md) §9。只作 Windows 自身参考，不跨平台比较、不参与计时门禁 |

> 注意：第一次 DXIL 运行曾因终端残留 `NANDINA_SDL_SDF=off` 在 CPU 回退路径上失败；清掉环境变量后通过。测试现已对这种情况快速失败并给出可操作提示。

## 8. 已知边界

- SSH 会话（session 0）只能跑 CPU 路径（`--renderer sdl2d`）与单元测试；GPU/SDF 相关一律走
  桌面会话；
- 跨平台 golden 像素差异（字体栅格化/DPI）是预期，不参与门禁；
- **高 DPI 内容缩放（P4.5a 已实现 2026-11-09；P4.5b 混合 DPI 已验收 2026-11-10）**：窗口/
  布局/事件/IME 输入区统一为逻辑单位，平台按
  `content_scale = display_scale / pixel_density` 放大原生窗口，SDL 渲染器与字形栅格按
  display scale 到物理像素；本机 175% 实测 1200×800 逻辑 → 2100×1400 物理、文字清晰、指针
  命中正确。混合 DPI 在真实双屏（2880×1800@175% + 2560×1440@125%）验收：双向跳转、真实
  标题栏拖动跨屏、125% 下 resize 后回 175% 均保持逻辑尺寸并更新 framebuffer/render scale，
  两个缩放下物理坐标命中与可用区域钳制正确。真实 IME 候选窗、Linux Wayland 分数缩放、
  显示器热插拔与系统缩放在线变化仍未验收。契约见
  [高 DPI 与多显示器](high_dpi_and_multi_display.md)。测试/探针/golden 用
  `WindowConfig::high_dpi=false` 保持固定 1×。
- **人工视觉验收（2026-11-10，showcase 全页 @175%）**：5 个页面（首页 / 锚点 / Label / Image /
  输入与焦点）× 亮/暗共 10 张，加 6 个交互状态（导航 hover、输入框 hover / focus、按钮 pressed、
  对话框打开与 Esc 关闭焦点恢复），由维护者逐页审阅，结论全部通过。发现并处理两点：① Label 页
  Font style 标本（Regular / Medium / Bold / Italic）当前无视觉差异——内置默认字体族只注册
  Caskaydia Cove Regular 一个 face，请求按“最近 face”解析且无合成字重/斜体，已记录为 P4.7；
  **后续：P4.7 合成回退已于 2026-11-10 实施**（分级 synthetic bold + 约 12° oblique，HarfBuzz
  advance 同步；高视口重采确认 Medium/Bold/Italic 可见），默认 1200×800 页面 golden 仍保持
  0 差异，详见 [合成字重/斜体回退](font_synthesis.md)；
  ② 「可编辑字段」缺少 hover 反馈——已补 TextField 默认 hover 配方（accent 底 + ring 边框，
  focused 时复位），证据图中 hover / focus 已更新。采集时窗口移离屏幕边缘，避免系统通知污染截图；
  每张页面图都经脚本校验侧栏选中项与页面一致。逐页清单、逐图与结论：
  windows_visual_2026-11-10（已归档于 git 历史），
  页面/状态总览：contact-pages.png（已归档于 git 历史）、
  contact-states.png（已归档于 git 历史）。
- macOS/MSL 没有测试机，不在本清单内。

## 9. 全量套件与工具链 Windows 复验（2026-11-09）

> 本节是**自动化层面**的 Windows 复验记录；§1–§5 的真实窗口观感与软阴影/涟漪目检，以及
> P3.3b2b 的真实 IME/候选窗位置，仍由维护者在桌面会话人工验收，本节不替代那些项。

**环境**：Windows 11 专业版 10.0.26200（64 位）；AMD Ryzen 5 6600H + Radeon 660M（驱动
31.0.21024.2004）；MSYS2 UCRT64（GCC 16.2.0、Meson 1.12.1、Ninja 1.13.2；本机 Meson 与 CI
固定的 1.7.2 不同，只作本机复验证据）；`buildDir` debug 配置；集成测试由 Meson 调用的
MSYS2 Python 3.14 执行。

**结论**：修复 5 项 Windows 可移植性缺陷后，全量套件 **125 OK / 0 FAIL**（unit 104 +
integration 21；SDK 消费夹具按平台不注册，另新增 `header-flag-parsing` 回归）；`sdf-device`
在真实 D3D12 上通过，并包含 §16.1 的离屏 framebuffer 与**默认 window swapchain** 合成读回；
软件路径读回 1 用例 / 11 断言通过。

**复验前基线**：首轮 `--suite unit` 104/104 通过；首轮全量套件 117 OK / 8 FAIL。失败全部集中在
工具链与集成测试脚本，不涉及框架运行时代码。

| 失败项 | 根因 | 修复 | 红 → 绿证据 |
| --- | --- | --- | --- |
| `shader-artifacts` / `shader-artifacts-negative` | 产物头记录的是 shader 源文件 SHA-256；Windows `core.autocrlf` 检出为 CRLF，哈希与 LF 基线不符 | `tools/shader_artifacts.py` 哈希前把 CRLF/孤立 CR 归一化为 LF；`--emit` 时抑制 stdout 换行转写 | 修复前 negative 测试报 `shader source changed`；新增 `test_source_hash_ignores_checkout_line_endings` 先红后绿 |
| `header-surface` | `compile_commands.json` 的 Windows `command` 是带引号字符串且路径用反斜杠；原解析按空格拆分、按 `/nandina/` 过滤，收集到 0 个 `-I`，`nlohmann/json.hpp` 找不到 | `command_tokens` 优先 `arguments`、否则 `shlex.split`；匹配与包含路径归一化分隔符，相对 include 按编译目录解析为绝对路径；合成 TU 使用 POSIX 头路径 | 修复前 0 个编译 flag、`json.hpp` 失败；修复后 51 个 flag、当时 198 个分类（197 个独立编译 + 1 个 `physics2d` 特性跳过；当时 204 个头文件，189 experimental + 15 internal）通过；新增 `header-flag-parsing` 回归（4 用例）先红后绿 |
| `format-gate` | 假仓库根使用 POSIX `/repo`（Windows 上无盘符），路径 `relative_to` 抛错；失败清单输出 `\` 分隔路径 | 测试根改为可解析的绝对临时路径；`check_format.py` 失败清单改 `as_posix()` | 修复前 3 个用例失败；修复后 8/8 通过 |
| `tool-dependencies-fixture` | 夹具直接查找 `*.o`；Meson 在 Windows 上生成 `.obj` | 按平台接受 `*.o` / `*.obj` | 修复前 `StopIteration`；修复后通过 |
| `resource-equivalence` | 夹具资源被 `core.autocrlf` 转成 CRLF，字节大小/哈希与锁和期望值不符（6→7、24→25） | 新增 `.gitattributes`：字节契约夹具 `tests/fixtures/resource_equivalence/assets/**` 设 `-text`，禁用 EOL 转换（提交对象为 LF） | 修复前 `nanres validate` 报 lock 过期；修复后通过 |
| `nandina-subproject-fixture` / `sdk-vendored-consumer` | `subprojects/box2d` 未下载（默认构建关闭 physics2d，但 SDK 打包会收录全部 wrap 源码） | 环境侧执行 `meson subprojects download box2d` | 修复前报 `wrap dependency source missing`；下载后 fixture 通过 |
| `sdk-vendored-consumer` | 下游消费断言使用 Linux 加载器语义（`ldd`、共享 DSO rpath），且深层临时构建路径把 DLL 链接命令行推到 Windows CreateProcess 的 32K 上限 | 按平台条件只在 Linux 注册（`tests/meson.build`）；Windows SDK 消费交付保留为未验收边界 | 修复后 Windows 全量套件不再包含该平台不适用项 |

新增的 `header-flag-parsing` 回归固定两种 `compile_commands` 形状：把 `command_tokens`
退回旧的按空格拆分时，该测试只剩 `-std=c++26`、断言失败；恢复 `shlex` 后 4 用例通过。
`format-gate` 与 `shader-artifacts-negative` 的修复同样先在 Windows 上复现原失败再转绿。

**D3D12 读回证据**（桌面会话，非 SSH；默认 GPU renderer）：

```powershell
.\buildDir\tests\sdf_device_test.exe --require-gpu --expect-format dxil
.\buildDir\tests\sdl_visual_tests.exe "[compositor]"
```

前者退出 0，输出
`composite readback matches the shared compositor (encoded sRGB, tolerance 4)`、
`default swapchain readback matches the shared compositor (encoded sRGB, tolerance 4)` 与
`SDF device pixels, viewport scales, fallback, frame restore and eviction passed`；后者 1 用例 /
11 断言通过。对 [主题契约](theme_authoring_and_state.md) §16.1 的意义：Windows/D3D12 离屏
目标与**默认 window swapchain（8 位 SDR 目标）**都与共享编码 sRGB 合成器一致、线性空间
负向对照被拒绝；读回不可用或目标不是 8 位 sRGB 时测试打印 SKIP 原因、不伪装覆盖。默认目标
检查的故障注入（删掉第二层绘制）报 `actual=(45,83,157) expected=(123,101,108)` 并退出 1，
恢复后重新通过。Linux 默认 swapchain 与其他驱动仍未验证。

**建立复验的步骤**（当前签出 `D:\CLang\NandinaUI`）：

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cd D:\CLang\NandinaUI
git pull --ff-only
# 已有克隆首次拉取 .gitattributes 后需一次性重检出字节契约夹具，否则资源仍是旧 CRLF：
git checkout -- tests/fixtures/resource_equivalence/assets
meson subprojects download          # SDK 打包夹具需要全部 wrap 源码（含可选 box2d）
meson setup --reconfigure buildDir
ninja -C buildDir
meson test -C buildDir --print-errorlogs
# 全量套件通过后跑发布门禁；clang-format 必须固定 23.1.1（MSYS2 自带的 23.1.3 会被门禁拒绝）：
python -m venv buildDir\format-venv
buildDir\format-venv\Scripts\pip install clang-format==23.1.1
$env:PATH = (Resolve-Path buildDir\format-venv\Scripts).Path + ';' + $env:PATH
python tools\release_check.py --ci --build-dir buildDir
```

> 全量套件运行期间不要编辑工作区：`nandina-subproject-fixture` 会把源码树打包两次并逐字节
> 比较，编辑会制造假失败。

**仍未覆盖**：§1–§5 的人工视觉项（真实窗口观感、软阴影与涟漪目检）、P3.3b2b 的真实 IME 与
候选窗位置（含跨屏候选窗跟随）、Linux 默认 swapchain 与其他驱动的读回、高 DPI 的显示器
热插拔/系统缩放在线变化与 Linux Wayland 分数缩放（Windows 单屏与混合 DPI 内容缩放已验收，
见 §8 与 [高 DPI 与多显示器](high_dpi_and_multi_display.md)）、Windows 性能基线复采、
真实物理键鼠布局、SDK 在 Windows 上的下游消费交付。Windows 仍为实验性平台，无应用交付承诺。

## 10. OS 无障碍文字缩放的端到端验收（2026-11-13）

- 在 Windows 上临时将 `HKCU\Software\Microsoft\Accessibility\TextScaleFactor` 设为 150
  （验收前该值缺失，验收后已删除恢复），运行
  `NANDINA_EXPECT_TEXT_SCALE=1.5 buildDir\tests\system_text_scale_tests.exe`：真实注册表 →
  `WindowsSystemTextScaleSource` → `NanApplication` → `ThemeManager` 的
  `[app][windows][text-scale]` 用例全绿（39 断言 / 4 用例，其中断言有效缩放为 1.5）。
  恢复原值后再次运行通过（36 断言）。
- 说明：本轮用「环境变量指定期望值」代替 GUI 截图，因为当前会话无法可靠捕获窗口。证据覆盖
  OS → app → theme 链路，**不代替**“用户在系统设置里改文字大小后窗口文字重排”的人工目检；
  后者仍是 `typography_scale.md` §8/§10 记录的剩余验收项。

## 11. 双屏混合 DPI（100% ↔ 200%）与 D3D12 实机复验（2026-12-13）

- 在 Intel Arc B390 + 双屏（`2560×1440 @100%` 主屏 + 左侧负 X `3072×1920 @200%` 副屏）上
  完成实机复验并修复 Windows GPU 后端选择（优先 DXIL/D3D12）、跨屏瞬态 resize/边框漂移、
  最大化/还原逻辑尺寸保护、首帧指针缩放、caret 区域去重与 Windows `reduced_motion` 桥接，
  详见 [高 DPI 与多显示器](high_dpi_and_multi_display.md) §7。
- `sdf_device_test.exe --require-gpu --expect-format dxil` 通过；`nandina_sdl_page_probe.exe`
  在 `overview` 页的 DXIL SDF 与 CPU `sdl2d` 模式均通过；全量套件 136/136 通过。
- 仍待桌面人工验收：解锁桌面真实标题栏拖动、真实 IME 候选窗跨屏位置、热插拔/在线改缩放，以及
  §5 的 Windows 13 页 golden 重采。

## 12. 原生 MSVC（Visual Studio 2026 / 19.52）全量构建与套件验收（2026-12-14）

- **环境**：Windows NT 10.0.26300，Visual Studio Community 2026（`18.13.0`，MSVC `cl.exe 19.52.37032` x64），Meson `1.12.1`，Ninja `1.13.2`；使用零额外选项的 `meson setup buildDir-msvc --wrap-mode=nodownload --buildtype=release` 配置。
- **关键适配**：
  - `meson.build` 将标准选项改为 `cpp_std=c++26,c++latest`，MSVC 下注入 `/utf-8`、`-DNOMINMAX`、`-DWIN32_LEAN_AND_MEAN`，FreeType 启用 `zlib=internal` 并关闭 `png`/`bzip2`/`brotli` 以免混入 MSYS2 `pkg-config` 头文件；
  - `nanres` 在 Windows MSVC 下改用系统内置 CNG `bcrypt.lib`（`tools/sha256_hasher.hpp`），实现零 OpenSSL、零 MSYS2、零 vcpkg 外部系统依赖；Linux 与 MSYS2 路径保持 OpenSSL 不变；
  - `nandina/theme/contrast_diagnostics.cpp` 改用 `std::format("{}", value)` 替代 `std::to_string(float)`，修复 MSVC STL 6 位小数截断导致的相邻浮点阈值往返精度差异；
  - `tools/copy_runtime_dlls.py`、`tools/check_headers.py`、`tools/check_tool_dependencies.py`、`tests/nanres_keys_test.py`、`tests/tool_dependencies_test.py`、`tests/sdf_state_probe_test.py` 补齐 MSVC 标志/归档/UTF-8 解码兼容。
- **结果**：
  - 全量 **1,241 / 1,241** 目标 0 错误编译链接通过（`nandina/` 与 `showcase/` 本体 0 MSVC 警告）；
  - 全量套件 **133 OK / 2 SKIP / 1 FAIL**（唯一失败为 SSH Session 0 预期的 `sdf-state-probe`；全部 C++ 单测、`header-surface` 228 个头经 `cl.exe /Zs` 独立编译、`nandina-subproject-fixture`、`nanres-keys`、`tool-dependencies` 与 `tool-dependencies-fixture` 均通过）；
  - 同机 MSYS2 `buildDir-probe` 通过 `SDL_VIDEODRIVER=dummy` + `--renderer sdl2d` 完成 Stage 2 全部 13 页 CPU 路径双次采集，**13 / 13 `deterministic=True`**（0 字节差异）；
  - 维护者已在真实桌面运行 `buildDir-msvc\showcase\nandina_showcase.exe` 确认视觉观感正常。
- **仍待收口**：桌面会话采集并审批新版 13 页 SDF+CPU 共 26 条 Windows golden、桌面复跑 `sdf-state-probe` 与真实中文 IME 候选窗视觉验收，以及按需引入 Windows CI runner。

## 13. Windows DirectWrite 系统默认字体发现与 0 子模块实机验收（2026-12-20）

- **编译与头文件门禁**：
  - 原生 MSVC（VS 2026 / `cl.exe 19.52` `/std:c++latest /W4 /WX`）：`nandina/text/detail/windows_font_backend.cpp` 与 `nandina/text/system_fonts.cpp` 0 警告 0 错误通过（使用 Win32 `GetEnvironmentVariableW` 避免 `_wgetenv` C4996）。
  - MSYS2 UCRT64（Clang 23.1.3）：全量编译 120 目标通过，`header-surface` 229 个头文件通过（70.75 s）；`system_fonts_tests.exe` 现已取消 Linux-only 限制并在 Windows 注册进 `unit` 套件。
- **实机 DirectWrite 发现结果**：
  - 默认策略（简体中文 Windows 11）：`system_fonts_tests.exe` **10/10 用例、94 断言通过**，日志输出 `ui='Microsoft YaHei UI' (2 faces, 2 fallbacks, cjk=true, source=directwrite) mono='Cascadia Mono'`；
  - 环境变量覆盖（`NANDINA_FONT_FAMILY="Segoe UI"` + `NANDINA_MONO_FONT_FAMILY="Consolas"`）：`[policy][windows]` 通过，日志输出 `ui='Segoe UI' (5 faces, 2 fallbacks, cjk=true, source=env) mono='Consolas'`；
  - 仓库移除未使用的 `subprojects/caskaydia-cove` Git 子模块与 `.gitmodules` 后构建与运行无异常；全量 `unit` 套件中除 `window-lifecycle`（SSH Session 0 预期 SKIP）与 `foundation`（该机器 `%TEMP%` 日志文件权限拒绝，非字体改动引起）外其余 114 项全部通过。
- **桌面目检**：`buildDir\showcase\nandina_showcase.exe` 已编译就绪，可在真实桌面打开确认默认 `Microsoft YaHei UI` 的字体渲染效果。

## 14. RadioGroup 互斥、资源可重定位与默认按需重绘 / 低功耗 GPU 实机验收（2026-12-21）

- **编译与头文件门禁**：
  - 原生 MSVC（VS 2026 / `cl.exe 19.52` `/std:c++latest /W3 /WX`）：全部 20 个核心修改翻译单元（`radio_group`/`radio_button`/`ui_dispatcher`/`nan_window`/`nan_application`/`sdl_platform_window`/`scene_tree`/`node`/`node2d`/`texture_cache` 及全部定时/动效组件）**0 警告 0 错误**通过。
  - MSYS2 UCRT64（Clang 23.1.3）：全量 312 目标编译通过，`header-surface`（229 头文件）通过（69.14 s）。
- **测试套件与资源可重定位**：
  - Windows 全量 `unit` 套件：**115 OK / 0 FAIL / 1 SKIP**（唯一 SKIP 为 SSH Session 0 预期的 `window-lifecycle`）；含新增 `[radio][group][checked]`、`[app][resource][d2]`（相对 `"."` 与失效绝对路径回落）与 `[app][window][idle]`（`on_demand`/`continuous`/`GpuPowerPreference`）。
  - 集成测试：`nanres-build-workflow`、`portable-stage` 均通过；确认 `buildDir\showcase\resources\resource-location.json` 输出 `"package_root": "."`（无构建机绝对路径）。
- **桌面目检（已通过 2026-12-21）**：维护者在 Windows 真实桌面实测最新 `buildDir\showcase\nandina_showcase.exe`，确认静置 CPU 常驻 0%、风扇稳定静音，单选组首次点击切换无双选，且直接复制 `buildDir\showcase\` 到无关目录后图片加载正常。

## 15. 1.0.0 发布前综合实机验收（2026-12-28，基线 `91346a87`）

- **环境**：Windows 11 桌面主机 `DESKTOP-ANR3RJI`（活跃控制台会话 `console 1`，175% 显示缩放，Direct3D 12 GPU）；同机验证两套工具链：
  - **原生 MSVC**：Visual Studio Community 2026（`cl.exe 19.52.37032` x64，Meson 1.12.1，Ninja 1.13.2，`--buildtype=release -Ddoc_snapshots=true`）
  - **MSYS2 UCRT64**：Clang `23.1.3`（Meson 1.12.1，Ninja 1.13.2，`-Dsdl_page_probe=true -Ddoc_snapshots=true`）
- **构建、测试与头文件门禁**：
  - 原生 MSVC（`buildDir-msvc`）：全量构建通过（含 `nandina_doc_snapshots.exe`），`unit` 套件 **116 OK / 0 FAIL / 1 SKIP**（`window-lifecycle` 为 SSH Session 0 预期跳过；含新增 `scrollbar` 与扩展 `text-area` / `window-backend`），`check_headers.py` 经 `cl.exe /Zs` 独立包含校验 **230 / 230 通过**（178 public / 22 experimental / 30 internal）。
  - MSYS2 UCRT64 Clang（`buildDir`）：全量构建通过（含 `nandina_sdl_page_probe.exe` 与 `nandina_doc_snapshots.exe`），`unit` 套件 **116 OK / 0 FAIL / 1 SKIP**（其中 `foundation_tests.exe` 须使用可写 `TMP` 目录以避开该机 `%TEMP%` 目录权限拒绝，17 用例 / 10137 断言全部通过），`check_headers.py` **230 / 230 通过**，`release_metadata_test.py` 通过。
- **真实桌面会话（`console 1`）Direct3D 12 GPU 与窗口验收**：
  - `sdf_device_test.exe --require-gpu --expect-format dxil`：**PASS（退出码 0）**，离屏目标与默认 swapchain 编码 sRGB 合成读回（±4）与全部像素/缩放/回退/驱逐断言通过；
  - `sdl_visual_tests.exe "[compositor]"`：**PASS（退出码 0，11 断言）**；
  - `sdf_state_probe.exe`：**PASS（退出码 0）**，`scale=1 / 1.25 / 1.5`、`budget verified_bytes=4096` 与纹理复用断言通过；
  - `window_lifecycle_tests.exe`：**PASS（退出码 0，3 用例 / 26 断言）**，确认 `gpu_driver=direct3d12`、`content_scale=1.75`。
- **新版 13 页 Windows Golden 采集与双采确定性**：
  - 在真实桌面会话经 `capture_backend_golden.py --platform windows --modes sdf,cpu` 完成全部 13 页 ×（SDF + CPU）共 **26 张 `1200×800` 候选图**采集（CJK 回退字体 `C:\WINDOWS\Fonts\msyh.ttc`，`RC=0`）；
  - 经 `visual_golden_ci.py --platform windows --renderer gpu --backends sdf,cpu --report-only` 复跑双采校验：**26 / 26 `deterministic=True`，0 像素差异**；全部 26 条已同步至仓库 `tests/golden/backend/manifest.toml`（保持 `status = "candidate"` 待维护者目检后批准）。
  - 顺带修复 `tools/capture_backend_golden.py` 与 `tools/visual_golden_ci.py` 在中文 Windows GBK 环境下读取 UTF-8 子进程输出的 `UnicodeDecodeError`（显式指定 `encoding="utf-8", errors="replace"`）。
- **待维护者确认与残余人工目检**：
  - 审阅并批准上述 26 条 Windows golden 候选基线；
  - 在桌面窗口交互目检新增的右键编辑菜单、滚动条拖拽、真实中文 IME 候选窗位置及系统文字缩放实时重排。

## 16. 排版基线/亚像素字距与覆盖式滚动条 UX 升级后双端复验与 52 条基线核准（2026-12-29）

- **本批变更**：修复 HarfBuzz 显式行高缺失对称 half-leading 与回退字体拉低基线问题（消除中英文视觉下沉及 `g` 下伸部裁剪）；FreeType 切换 `FT_LOAD_TARGET_LIGHT` 纵向微调并接入 4 档 1/4 像素水平亚像素定位（消除 1× DPI 字母粘连与字距抖动）；覆盖式滚动条新增空闲自动隐藏/可配 `idle_opacity`、120 ms 悬停防误触计时器及可配帧率无关指数阻尼丝滑滚动（`scene::ScrollBehavior`，覆盖 `ScrollView`/`ListView`/`DataTable`/`TreeView`/`TextArea` 且遵守 `reduced_motion`）。
- **Windows 实体机复验（`DESKTOP-ANR3RJI` / Direct3D 12 / 175% DPI）**：
  - MSYS2 UCRT64 Clang（`buildDir`）：全量构建通过（含 `nandina_sdl_page_probe`、`nandina_showcase`），`unit` 套件 **116 OK / 0 FAIL / 1 SKIP**。
  - 原生 MSVC VS 2026（`buildDir-msvc`）：Release 全量构建通过，`unit` 套件 **116 OK / 0 FAIL / 1 SKIP**。
  - 桌面会话（`console 1`）：`window_lifecycle_tests.exe` **3/3 用例（26 断言）PASS**，`sdf_device_test.exe --require-gpu --expect-format dxil` **PASS**；重采 13 页 ×（SDF + CPU）共 **26 张 Windows 基线**，双采校验 **26 / 26 `deterministic=True`，0 像素差异**。
- **Linux 复验与维护者核准**：
  - Linux 本机 `unit` **118/118 OK**、ASan/UBSan/LSan 滚动与文字套件全绿、`release_check --ci` **8/8 PASSED**；重采 13 页 ×（SDF + CPU）共 **26 张 Linux 基线**，双采校验 **26 / 26 `deterministic=True`，0 像素差异**。
  - 维护者目检确认双端文字居中、字距均匀度及自动隐藏/丝滑滚动手感后，已通过 `tools/approve_backend_golden.py` 统一核准 **Linux 26 + Windows 26 = 52 条**黄金基线（`status = "approved"`）。
