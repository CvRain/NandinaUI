# 主题、字体与资源入门

到此为止，应用已经具备完整的窗口结构、布局、响应式状态和多页面导航。要把它打磨成一个真正能交付使用的桌面程序，通常还差最后三件事：切换亮暗外观与主题风格、加载本地图片，以及在需要时使用自定义字体。

本章作为入门指南的最后一章，会介绍 NandinaUI 中最直接的主题切换与资源接入方式：不要求一开始就引入复杂的打包流程，先用本地目录后端把图片和字体跑通，再说明何时需要升级到 `nanres` 资源包进行分发。

## 本章目标

- 使用 `ThemeManager` 切换亮暗外观（跟随系统 / 强制亮色 / 强制暗色）以及内置主题族。
- 了解系统默认字体发现与多级回退机制，区分全局字体与单个控件/子树的字体覆盖。
- 通过 `resource::DirectoryBackend` + `NanApplication::mount_resource_backend()` 加载本地目录中的图片并在 `widget::Image` 中显示。
- 通过 `NanApplication::register_font_family()` 注册本地字体文件并在界面中使用。
- 了解 `DirectoryBackend` 与 `nanres` 资源包的适用边界以及相对路径打包分发时的注意事项。

## 建议覆盖的知识点

- `ThemeManager::set_appearance_preference()`、`ThemeManager::select_scheme()` 与内置主题族（`default` / `butter` / `fluent` / `material`）。
- 字体继承链：全局默认字体、容器级样式上下文继承与单个 `Label` / `Button` 的显式覆盖。
- `resource::DirectoryBackend` 挂载时机（必须在窗口打开前）与逻辑资源键（`ResourceKey`）映射规则。
- `widget::Image` 的资源引用与适配模式（`cover` / `contain` / `stretch`）。
- 本地开发（目录后端）到正式分发（`nanres` 资源打包与可搬运目录结构）的演进路径。

> 建议本章直接延续第 7 章的多页面应用：在侧边栏加上暗色/主题切换，并在其中一个页面展示一张本地图片与一段自定义字体文案；结尾引导读者按需前往 [主题指南](../guide/README.md) 与 [组件手册](../components/README.md)。
