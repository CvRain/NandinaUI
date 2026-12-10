# NandinaUI Showcase — 官方组件实验室

`showcase` 是 NandinaUI v1.0 的官方组件视觉验收与交互回归基准应用，采用单一注册表（`showcase/pages.toml` ↔ `showcase/page_registry.{hpp,cpp}`）驱动 `LabShell` 侧栏、`page_probe` 离线拍图与 CI golden 校验，完整覆盖全部 **46 个公开组件**。

## 运行方式

```bash
./buildDir/showcase/nandina_showcase                      # 默认打开总览页（Overview）
./buildDir/showcase/nandina_showcase --page actions       # 直接打开指定专题页
NANDINA_SHOWCASE_THEME=butter ./buildDir/showcase/nandina_showcase
```

左侧 `LabShell` 底部提供实时设计系统控制坞，可在任意页面即时切换内置主题族（`Default` / `Butter` / `Fluent` / `Material`）、亮/暗色模式与减弱动效（`Reduced Motion`）。

## 13 个专题页面（46/46 公开组件覆盖）

| 分组 | 页面 | Key | 覆盖组件 / 主题 |
| --- | --- | --- | --- |
| 总览 | 总览（Overview） | `overview` | 架构支柱与 12 专题筛选目录 |
| 基础 | 令牌与排版（Foundations） | `foundations` | `Label`、`Divider`、语义 `ColorToken`、`TypographyRole`、4px 标量 |
| 组件 | 动作与切换（Actions） | `actions` | `Button`、`ButtonGroup`、`Toggle`、`ToggleGroup`、`Chip` |
| 组件 | 输入与表单（Inputs） | `inputs` | `TextField`、`TextArea`、`Select`、`Combobox`、`Checkbox`、`RadioButton`、`Switch`、`Slider` |
| 组件 | 展示与媒体（Display） | `display` | `Image`、`Avatar`、`Badge`、`Divider`、`Label` |
| 组件 | 反馈与状态（Feedback） | `feedback` | `Alert`、`ProgressBar`、`Spinner`、`Skeleton`、`EmptyState` |
| 组件 | 数据视图（Data Views） | `data_views` | `Table`、`DataTable`、`ListView`、`TreeView` |
| 组件 | 导航与折叠（Navigation） | `navigation` | `Tabs`、`Breadcrumb`、`Pagination`、`Collapsible`、`Accordion` |
| 浮层 | 弹层与菜单（Overlays） | `overlays` | `Tooltip`、`Popover`、`HoverCard`、`DropdownMenu`、`ContextMenu` |
| 浮层 | 对话框与面板（Dialogs & Sheets） | `dialogs` | `Dialog`、`AlertDialog`、`Sheet`、`CommandPalette` |
| 布局 | 布局与容器（Layout & Composition） | `layout` | `Card`、`AspectRatio`、`Resizable`、`AnchorCanvas`、`Wrap` |
| 系统 | 交互与焦点（Interaction & Focus） | `interaction` | `PointerArea`、`GestureArea`、键盘 Tab 焦点顺序、语义树实时抽样 |
| 系统 | 主题与动效（Theme & Motion） | `theme_motion` | 4 套内置主题族 Token/Palette 预览、全局亮暗切换、`Reduced Motion` 边界 |

## 图片资源包

`Display` 页演示 `res://` 资源图片（封面适配、缩放模式与 `TextureCache` 单次上传复用）：

- 策略文件为 `showcase/resources/resources.toml`，扫描根为 `showcase/assets`。
- 构建期生成 `buildDir/showcase/resources` 与 `resource-location.json`，不向源码树写生成文件；`application.cpp` 通过 `resource_package` 自动挂载。
- 资源包依赖资源工具链（`-Dresource_tools=true` 或 `-Dexternal_nanres=<nanres>`）；无工具链构建使用 `-Dshowcase=false`。

## 设计与文案约定

- 全语义 token（`ThemeColor::token` / `ThemeScalar::token` / `TypographyRole`），页面不写硬编码颜色。
- 居中弹性阅读列（`max_width = 1040px`），兼顾 `1200×800` 默认视口与全屏宽屏体验。
- 静态首屏矩阵仅展示真实可编程态，绝不伪造假 hover/focused；所有页面在 30 帧确定性拍图下保持 0 布局抖动与逐字节确定性。
