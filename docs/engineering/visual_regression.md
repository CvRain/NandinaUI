# 视觉回归：golden、容差与更新流程

> **状态：Stage 2 13 页官方组件实验室已切换完成，Linux 26 条 approved 基线已交付（13 页 × CPU/SDF，2026-12-10 S2-E；平台隔离；Windows 0 条待 Stage 4 真机重拍）。**
> 设备/页面 golden 的候选图、
> manifest、比较器与审批工具在 [路径契约](render_device_path_contract.md#12-页面-golden-候选层2026-10-19) §12；
> 谁能改 golden"。第一批落地对象是 D7（已归档于 git 历史） 的
> 混合修复：按钮按下、涟漪中间态、Dialog 遮罩。
> 2026-11-12 起 Linux 的 **CPU 路径**由 CI 的 `visual-golden` workflow 自动采集并比较（§7）。

## 0. 五分钟理解：golden 和 page_probe 到底在做什么

> 这一节写给第一次接触视觉回归的人，用大白话解释概念；要动手请直接看 §2（采集）、§4（更新流程）
> 和 §7（跨平台策略）。

**一句话**：`page_probe` 负责把真实页面渲染出来"拍一张照"，`golden` 是那张照片经过人工
批准后留下的"底片"；以后改了代码就重新拍一张，跟底片对比，像素变化超过容差就提醒人来看。

### 0.1 `page_probe`：会拍照的探针

`page_probe`（可执行文件 `nandina_sdl_page_probe`，源码 `probe/cross_platform/desktop/page_probe.cpp`）
**不是测试，而是一个独立的小程序**：

1. 创建一个隐藏的 1200×800 窗口（可见窗口会被合成器缩放，像素不可复现）；
2. 起真实的 `NanApplication` → `NanRouter` → 场景树 → 字体管线 → `IRenderDevice`；
3. 按 `NANDINA_PROBE_PAGE` 加载 Stage 2 showcase 的 13 个官方实验室页面之一（`overview`/
   `foundations`/`actions`/`inputs`/`display`/`feedback`/`data_views`/`navigation`/`overlays`/
   `dialogs`/`layout`/`interaction`/`theme_motion`，由 `showcase/pages.toml` 与 `page_registry`
   单一注册表驱动，并按需接入 `TextureCache` + `showcase/assets` 快照 `MemoryBackend` 解析 `res://` 图片）；
4. 跑固定 30 帧（dt = 1/60），在 `SDL_RenderPresent` **之前**读回像素（present 之后读到过空帧）；
5. 按需把像素写成 BMP（`NANDINA_PROBE_CAPTURE`），或输出逐图元 trace、交互注入、性能采样。

两条渲染路径：默认 GPU（生产 SDF 路径），`NANDINA_PROBE_RENDERER=sdl2d` 走 CPU 几何路径
（无 swapchain 的 SSH 会话只能走这条）。它默认**不构建**，需要
`meson setup buildDir-probe -Dsdl_page_probe=true`。人工视觉验收可以设
`NANDINA_PROBE_WIDTH/HEIGHT` 渲染更高的隐藏视口（例如 1200×1400）查看首屏以下内容；
候选采集、基线比较和 CI 共用 `probe_environment()`。该入口移除手动宽高覆盖并设置
`NANDINA_PROBE_GOLDEN=1`，此时隐藏窗口使用固定的 1200×800 像素。直接运行探针仍请求
高像素密度窗口，在 2× Wayland 桌面上，手动指定 700×550 时可读回 1400×1100 的画面。
比较前保留原始像素和尺寸检查，不对截图做缩放。

### 0.2 `golden`：被批准过的页面截图

`golden` 就是 `tests/golden/backend/candidates/` 里那些**被人工批准**的页面图。
`tests/golden/backend/manifest.toml` 用 `(page, backend, platform)` 做键，记录图片哈希、
尺寸、状态（`candidate` / `approved`）和审阅人/日期。比较器只把 `approved` 当基线；
`candidate` 只是"候选"，不判失败。

**为什么不能随便截一张就当预期？** 那会把当时的 bug 一起批准成"正确"。所以仓库把预期分两层：

| 层 | 怎么判断 | 谁在跑 |
| --- | --- | --- |
| 基础正确性 | 数学解析值（如半透明合成色、裁剪边界），不取自任何后端当前输出 | `tests/sdl_visual_tests.cpp`（unit 套件，软件渲染，无窗口） |
| 页面观感 | 与审核过的 golden 比"有没有异常变化" | `page_probe` + 本节的工具链（手动） |

一句话：unit 测试证明"算得对"，golden 只证明"和上次一样"。

### 0.3 三个工具串起来的流程

```text
capture_backend_golden.py  跑 probe → 候选图 + manifest 条目（status = candidate）
        ↓  人看候选图 / 差异图，确认变化是想要的
approve_backend_golden.py  校验哈希 → status = approved，写入 reviewed_by / reviewed_on
        ↓  之后每次本地检查
compare_backend_golden.py  重新渲染 → 逐像素比较；approved 超阈值退出 1 并输出差异图
```

默认容差是逐通道 ±3、变化像素比例 ≤ 0.1%（比较器参数）；超限才判失败。

### 0.4 最容易误解的几点

- **CI 只跑得动 CPU 路径**：`visual-golden` workflow 用 `SDL_VIDEODRIVER=dummy` +
  `NANDINA_PROBE_RENDERER=sdl2d`（软件渲染，不需要窗口/GPU/swapchain）采集 Linux 的
  全部 13 条 Stage 2 CPU 页面基线，先断言两次
  采集逐字节一致，再与 approved 基线比较（§7）；该 job 自 2026-11-14 起阻断合并。SDF/GPU
  像素比较仍需要真实桌面/GPU，是本地或发布机的手动命令；CI 另跑与显示器无关的
  `golden-manifest` 清单校验（文件、哈希、状态、approved 必须有审阅元数据，且与 `showcase/pages.toml` / `page_registry.cpp` 逐项一致）。
- **它不能跨平台复用**：字体栅格化、AA、DPI、像素格式都不同，Linux 基线不能当 Windows 预期；
  `platform` 是清单键的一部分，跨平台差异只记录、不参与门禁。
- **它不会自动变绿或自动更新**：`capture` 默认拒绝覆盖 approved 条目（要 `--force`）；
  批准必须带审阅字段；改容差与改 golden 同等审批，不能当作让检查通过的手段。
- **加页面不会自动获得基线**：还要在探针里注册路由、按平台/渲染路径各采一次、人工审阅、
  写清容差理由并批准。例如 showcase 的 `image` 与 `input_focus` 页已于 2026-11-28 接入探针
  （`image` 走无需 `nanres`/`sqlite` 的 `showcase/assets` 快照 `MemoryBackend` + 同步
  `TextureCache`），并于 2026-11-29 经维护者审阅批准 Linux CPU+SDF 4 条基线（Windows 待对应机器采集）。
- **它不负责性能**：帧成本用 `tools/backend_performance.py` + `tools/check_backend_budget.py`
  的另一套采样协议，两者数字不能混用。

### 0.5 最常用的三条命令

```bash
# 采集候选（先构建 buildDir-probe；approved 默认拒绝被覆盖）
# Linux CPU 基线须走 --modes cpu --renderer sdl2d（与 CI visual-golden 的软件渲染路径一致，
# 尤其含缩放纹理的 image 页不可用 GPU+SDF off 冒充软件路径）；SDF 基线走 --modes sdf --renderer gpu
python3 tools/capture_backend_golden.py --modes cpu --renderer sdl2d
python3 tools/capture_backend_golden.py --modes sdf --renderer gpu

# 与 approved 基线比较（CPU 比较同样传 --renderer sdl2d；首轮与自己的候选比应为 0 差异）
python3 tools/compare_backend_golden.py --page overview --backend cpu --renderer sdl2d \
  --diff /tmp/diff-cpu.png --json /tmp/stats-cpu.json
python3 tools/compare_backend_golden.py --page overview --backend sdf --renderer gpu \
  --diff /tmp/diff.png --json /tmp/stats.json

# 人工审阅候选后批准（--revoke 可撤销）
python3 tools/approve_backend_golden.py --entries all --reviewer <name> --note "..."

# CI 同款 headless CPU 门禁（两次采集确定性 + 与当前平台 approved CPU 基线比较；只读 manifest）
SDL_VIDEODRIVER=dummy python3 tools/visual_golden_ci.py --renderer sdl2d
```

## 1. 为什么不能"每个后端存一张自己画出来的图"

那会把后端现存缺陷固化成预期：SDL 此前缺几何混合，如果 golden 直接取当时输出，"白底白字"就变成
"通过"。所以预期分两层：

| 验证层 | 预期来源 | 用途 | 典型对象 |
| --- | --- | --- | --- |
| 基础正确性 | **数学预期或独立参考值**（不取自任何后端） | 判断结果**是否对** | 半透明图元在已知背景上的合成色、平坦内部填充、裁剪边界 |
| 页面与固定交互帧 | **审核过的 golden** | 判断视觉**是否出现非预期变化** | 整页、按下态、涟漪中间态、Dialog 遮罩 |

第一层优先、且必须存在；没有第一层，"golden 通过"只能证明"和上次一样"。

## 2. 目录与清单

目标组织（不要求第一批就建全，先建实际用到的）：

```text
tests/golden/backend/
    manifest.toml        # 每个场景的采样条件、比较规则与特殊容差原因
    shared/              # 两条渲染路径都适用的场景
    sdl-basic/           # SDL CPU 几何路径
    sdl-sdf/             # SDL 生产 SDF 路径（批次 3 之后）
    raylib/              # 对照路径，仅用于已接受的可解释差异
```

- 放在 `tests/` 是因为 golden 是**可执行测试的预期结果**；`docs/images/` 是展示与历史证据，
  `playground/` 不承担正式回归依赖。
- **共享优先**；只有两条路径存在已接受、可解释的差异时才按路径分存。
- **不按 GPU 型号新增 golden**——那掩盖可移植性问题；驱动差异用容差与允许超限像素比例表达。

## 3. manifest 记录什么

比较器**只执行规则**，规则写在同目录的 `manifest.toml`：

| 类别 | 字段（示意） |
| --- | --- |
| 采样条件 | 场景名、视口尺寸、缩放、主题/外观、固定字体、动画采样时刻（帧号 + 固定 dt） |
| 渲染路径 | 后端、设备实现（CPU 几何 / SDF）、必要的生成环境信息 |
| 比较规则 | 比较区域（可多个矩形）、逐通道误差上限、允许超限像素比例 |
| 特殊容差 | 为什么这条场景比默认宽（例如字体栅格化、AA 边界），必须写原因 |

**禁止只看全图平均误差**：Dialog 遮罩、按钮边缘这类局部错误很容易被大面积背景稀释。混合测试的
平坦内部区域用独立预期 + 很小的舍入容差；字体与 AA 边界另设规则，不能共用一组数字。

具体数值在正常样本上定形，然后用**故障注入**验证它确实会失败（例如删掉混合设置那行、把状态层
alpha 改成 1）。

## 4. 更新流程

| 步骤 | 谁 | 规则 |
| --- | --- | --- |
| 比较 | CI / 测试 | **只比较，绝不自动接受新图**；失败时产出差异图与指标 |
| 再生 | 开发者或 AI | 执行显式再生命令，产出**候选图 + 差异图 + 指标**，不直接覆盖 |
| 批准 | 维护者 | 明确认可视觉变化后才替换受版本控制的 golden |
| 改容差 | 维护者 | 与改 golden 同等审批：写清原因，不能作为"让 CI 变绿"的手段 |
| 纯基础设施改动 | 维护者 | 原则上**不改** golden；确需改时必须解释预期视觉为何变化 |

当前由作者主导视觉体验，"作者审核候选结果、工具负责再生与比较"已经足够，不需要先做权限系统。

## 5. 第一批（D7 混合修复）：已落地

**测试**：`tests/sdl_visual_tests.cpp`，4 个用例 / 150 条断言（2026-10-17 覆盖补强后实跑），注册为 `unit` 套件里的
`sdl-visual` 目标（C++ 测试按仓库既有约定归 `unit`；`integration` 保留给 Python 与构建工作流）。

**为什么能确定性**：用 `SDL_CreateSoftwareRenderer(surface)` —— 不需要窗口、显示器或 GPU 驱动，
像素只由绘制调用与合成决定；期望值是**解析合成色**（8 位逐通道 `src*a + dst*(1-a)`，容差 ±2），
不取任何后端当前输出，因此没有 golden、也不受驱动差异影响。

| 用例 | 断言 |
| --- | --- |
| 半透明圆角矩形压在已知背景上 | 中心、四角扇形内部及矩形/扇形拼接线两侧 == `over(bg, color@128)`；圆角外部仍等于背景；且中心不同于"原色不透明"；避开圆弧栅格边界 |
| 按下态 filled 按钮 | 中心 == `over(over(bg, fill), pressed_state_layer)`；前提断言状态层 alpha ∈ (0,255)；且不等于"状态层不透明" |
| 涟漪中间态（固定 dt 推进到 progress≈0.5） | 中心 == `over(over(over(bg, fill), state), ripple@alpha*(1-p))` |
| 对话框遮罩 | 实际 OverlayHost + Dialog 打开、布局、固定 8×0.1s 推进状态机和动画、树绘制；确认 (10,10) 在实际面板外，打开后 == `over(bg, scrim)`，打开前和关闭后 == 背景；前提断言 scrim alpha ∈ (0,255) 及预期确实不同于背景 |

**历史故障注入**：删掉设备构造里的 `SDL_SetRenderDrawBlendMode(BLEND)` → 原 4 个用例全部变红；
还原后全绿。原 Dialog 用例仅直接绘制配方色，不证明实际 Dialog 消费链路。

**本次覆盖补强的故障注入**：在 `Dialog::scrim_style` 将 fill alpha 设为 0（模拟漏画），
实际 Dialog 用例红通道得到 32 而预期 16；设为 1（丢失半透明）得到 0 而预期 16，均失败。
`SdlRenderDevice::draw_fan` 提前返回时，圆角内部 (46,36) 得到 32 而预期 116，失败，
此前中心断言仍通过。所有注入均已恢复源码，重新编译后 4 用例 / 150 断言通过。
定稿后的主全量、ASan/UBSan unit、no-RTTI unit 验证结果以本轮交付报告和各构建目录日志为准。

**历史 GPU 路径的同一修复证据**（探针，真实窗口 + GPU renderer；本次未重跑，软件测试结果不覆盖或重新确认这些历史 GPU 数字）：

| 场景 | 修复前 | 修复后 |
| --- | --- | --- |
| Dialog 遮罩下的整页亮度（mean） | 5.9（近黑，看不到背后内容） | 125.0（可透视） |
| 侧边栏选中项最暗行均值 / 行带标准差 | 156.9 / 32.1（白块，文字不可见） | 74.7 / 88.0（深色填充 + 白字） |

（历史截图「遮罩修复前后」已移出主仓，见 git 历史）

（历史截图「选中项修复前后」已移出主仓，见 git 历史）

**仍未做的部分**：页面级"审核过的 golden"这一层。当前基础正确性层已经把"对错"钉住，页面级 golden
要等 §3 的 manifest 与 §4 的审批流程真正建起来；在那之前不提交 golden，避免把当前输出固化成预期。

**harness 规则已同步到探针**：`page_probe` 的读回移到了 `SDL_RenderPresent` 之前（超过 300 行前的
实践是 present 之后再读，曾经读到空帧）。

## 6. 与其它文档的关系

- 采样协议与性能阈值见[性能预算](performance_budget.md)（测量口径不同，不要混用同一份数字）；
- 后端能力差异与降级路径见[平台与后端契约](platform_backend_contract.md) §3；
- 逐图元 trace 只证明调用序列一致，**不证明像素正确**；trace 与像素各自证明自己的边界。

## 7. 跨平台 golden 策略（2026-10-20）

**基线按平台隔离**：manifest 每条 entry 带 `platform`（`linux` / `windows` / `macos`），键为
`(page, backend, platform)`；比较器默认选择**当前平台**的条目，`--platform` 仅用于显式分析。
`golden-manifest` 校验字段合法、无重复、approved 必须有审阅元数据。

**不跨平台比较像素**。字体栅格化（hinting/抗锯齿）、AA、DPI、像素格式与合成顺序都可能不同；
Linux 图不能当 Windows/macOS 的预期。跨平台只比较**结构性**结果（页面结构、元素存在、
逐图元 trace 调用序列），像素基线各平台独立维护，容差也各自设定（Linux 当前为逐通道 ±3、
变更像素比例 ≤0.1%）。

**当前状态（2026-12-14 同步 `manifest.toml`）**：

| 平台 | 状态 | 说明 |
| --- | --- | --- |
| Linux | **26 条 approved（2026-12-10 S2-E 切至 13 页；2026-12-14 Butter `theme_motion` 重批）** | 1200×800、30 帧、SDF+CPU：覆盖 Stage 2 官方组件实验室全部 13 页（`overview`/`foundations`/`actions`/`inputs`/`display`/`feedback`/`data_views`/`navigation`/`overlays`/`dialogs`/`layout`/`interaction`/`theme_motion`；两次采集全部逐字节一致；CI `visual-golden` 阻断其中全部 13 条 CPU 基线） |
| Windows | **0 条 approved（待 Stage 4 真机重拍）** | Stage 2 S2-E 已清除旧 9 页时期的历史 14 条 Windows 基线；新版 13 页 CPU+SDF 共 26 条待按 [Windows 验收清单](windows_acceptance.md#5-windows-13-页组件实验室-goldenstage-4-重拍) 在桌面会话采集、审阅并批准 |
| macOS | **不支持** | 没有硬件与测试环境，不提供构建/运行承诺；不复制 Linux 基线充数 |

> 以下三段保留 Stage 2 切页前的旧页面（`home`/`anchors`/`label`/`typography`/`table`/`collapsible`/`surface`）历史审批记录供回查：

**2026-11-12 B1 重批记录**：默认组件配方消费 role leading/weight/slant 后，双平台各 8 条按
原始采集协议重采（CPU = GPU 设备 + SDF off；SDF = GPU 设备），候选图与 manifest 由维护者
审阅并批准。重采前后 label/typography 共 8 条 **0 像素差异**；home/anchors 的差异只来自按钮
标签的 500 合成字重与随之的 1–2 px 宽度调整（home CPU/SDF 在 Windows 1601/1834 px、Linux
2222/2463 px；anchors Linux 1036/1106 px；anchors Windows 691/761 px，阈值 960 px）。

**2026-11-13 B2a 新增记录**：新增 `table` 与 `collapsible` 两个 showcase 页面（Table 的宽/窄
列轨道、空表、自然行高；Collapsible 的收起/展开/嵌套/Signal/禁用），双平台各按 CPU（GPU 设备
+ SDF off）与 SDF 采集 4 条，合计 8 条新基线由维护者审阅并批准；每页的 CPU/SDF 渲染在
1200×800 内一致，Linux 两次采集 sha256 相同。CI CPU 门禁因此从 4 条扩到 6 条页面基线。

**2026-11-13 B2b 新增记录**：新增 `surface` 页面（Card 内容边距 配方默认/8/24、Surface 填充
与描边两种盒样式、嵌套圆角边界如实展示），双平台各按 CPU（GPU 设备 + SDF off）与 SDF 采集
2 条，合计 4 条新基线由维护者审阅并批准；Linux 两次采集 sha256 相同。至此每平台 14 条
（7 页 × SDF/CPU），CI CPU 门禁覆盖其中 7 条 CPU 页面基线。

**新平台落地步骤**（Windows 可用时）：

1. 按 README 构建 `nandina_sdl_page_probe`；
2. 采集（`PAGES="overview,foundations,actions,inputs,display,feedback,data_views,navigation,overlays,dialogs,layout,interaction,theme_motion"`）：有交互式 GPU 会话时用
   `python3 tools/capture_backend_golden.py --platform windows --pages "$PAGES" --modes sdf,cpu`；
   只能通过 SSH（无桌面、无 swapchain）时只采 CPU 路径：
   `python3 tools/capture_backend_golden.py --platform windows --pages "$PAGES" --modes cpu --renderer sdl2d`；
   候选文件名带平台标签（`<page>-<backend>-<platform>.png`），不会覆盖其它平台的候选图；
3. `python3 tools/compare_backend_golden.py --platform windows --page overview --backend sdf`
   （首轮与自己的候选比较应为 0 差异，确认采集确定性）；
4. 人工审阅候选（可另存缩略图/差异图）后
   `python3 tools/approve_backend_golden.py --entries all --reviewer <name> --note ...`；
5. 提交候选图与 manifest；**不要**复制 Linux 图或修改 `platform` 来“复用”基线。

Windows CPU 基线与 Linux 的跨平台像素差（home 11.9%、label 24.9%、anchors 1.3% 像素）只作信息记录、**从不参与门禁**：差异来自字体栅格化与 DPI，页面结构与内容一致；同一平台内仍按各平台自己的容差判失败。

**CI（2026-11-12 起，CPU 路径）**：`.github/workflows/visual-golden.yml` 在 ubuntu 容器里
构建 `nandina_sdl_page_probe`，用 `SDL_VIDEODRIVER=dummy` + `--renderer sdl2d`（软件渲染）
对 Linux 全部 13 条 Stage 2 CPU 基线（`overview` / `foundations` / `actions` / `inputs` / `display` / `feedback` / `data_views` / `navigation` / `overlays` / `dialogs` / `layout` / `interaction` / `theme_motion`）先做两遍
采集并断言逐字节一致，再交给
`tools/visual_golden_ci.py` 与 approved 基线逐像素比较；候选图、差异图、统计 JSON 作为
artifact 上传（保留 14 天）。规则：

- **只比当前平台**：harness 拒绝与检测平台不同的 `--platform`；不复制、不比较跨平台像素。
- **不自动 approve**：CI 只读 manifest 与基线图，永不修改状态；视觉变化须由维护者审阅
  artifact 后显式运行 `approve_backend_golden.py` 批准。
- **失败非零退出（阻断）**：两次采集不一致、probe 失败、manifest 缺条目、approved 超阈值都会让
  job 失败并阻断合并。2026-11-14 前用 `continue-on-error` 非阻断收集证据；连续 5 次真实
  Actions 运行绿后已删除该行，升级为阻断门禁（升级依据见 workflow 头部注释）。
- **采集环境要钉住**：中文回退字体由 `nandina/text/system_fonts.cpp` 从系统字体目录发现，
  所以 workflow 下载固定 sha256 的 NotoSansCJK-Black（与批准基线所用字体字节相同）到
  `$HOME/.fonts`，并用 `--expect-cjk-font-sha256` 核验实际发现结果；不要改成 apt 安装
  `fonts-noto-cjk`（包版本随 runner 镜像漂移，基线会静默失配）。
- **成本**：独立 job 要构建 vendored SDL3 + 库 + 探针，约 15–20 分钟，与主 `build` job 的
  完整构建同量级；它是独立 workflow，不改变现有 `CI` 作业的行为。

**2026-11-13 CI 修复记录**：`CI` 与 `visual-golden` 从 2026-10-11 起在 configure 阶段失败。
根因有两个，都与 golden 内容无关：

1. 容器镜像里的 SDL3 CMake `CheckX11` 现在需要 XScrnSaver / XTest 头；`gcc:16` 与
   `clang:21-trixie` 镜像不再自带。所有配置 SDL 的 job（含 `visual-golden`）补装
   `libxss-dev libxtst-dev`。
2. SDL-disabled 的 `headless library and tools` job 在 `header-surface` 里把
   `nandina/render/backends/sdl_device.hpp` 当独立 experimental 头编译，找不到 `SDL3/SDL.h`。
   该头是后端实现细节，已改为 internal（只在 SDL 后端启用时编译）。

定位方式：GitHub 的 job 日志下载 API 需要仓库 admin，公开页面也无法匿名读取完整日志；
诊断分支在 configure/cmake/test 失败时把日志尾部作为 workflow `::error` annotation 输出，
annotation 是公开 API 可读的（本次即靠它拿到 `Couldn't find dependency package for
XSCRNSAVER/XTEST` 与 headless 的 `SDL3/SDL.h` 行）。诊断分支只用于定位，最终 main 保留依赖安装、头文件分类修复，以及在
`sdl_device.cpp` 中发现的一处 Clang 移植性修复（`std::string + std::string_view` 是 GCC
扩展，Clang 拒绝；改为显式转换）。main 的 configure/build/test 步骤保留失败尾部的
`::error` annotation，后续 CI 失败无需 admin 日志即可定位。

GPU/SDF 基线仍由真实 Linux 机器（GNOME/Wayland + RADV）人工采集审批；`golden-manifest`
（含 `platform` 校验）仍在 CI。设备级测试（坐标矩阵、真实字形、AA 面积积分、产物格式）是
跨平台契约；页面 golden 是平台相关观感基线——两者分开维护，互不替代。
