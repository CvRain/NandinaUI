# 开发故事

`docs/` 记录**项目现在是什么样**：契约、约束、API、路线图。
`stories/` 记录**它为什么变成这样**：哪条路走通过、哪条路撞了墙、当时在想什么、后来为什么改了主意。

这两件事需要分开写。契约文档必须简洁、确定、只描述当前事实；而决策过程里那些"我们原本以为 A，
结果发现 B"的部分如果塞进契约，会把它变成流水账。但它们又不该被丢掉——**下一个维护者最需要的
往往不是结论，而是"这个结论是怎么来的、当时排除了什么"**。

## 什么时候写一篇

- 一次方向性的调整（换了模型、删掉了某个 API、推翻了旧合约）；
- 一个查了很久才找到根因的问题；
- 一次"当时看起来对、后来证明是债"的取舍。

日常的加组件、修 bug 不需要写，提交信息就够。

## 怎么写

- **第一人称，允许写错**。故事的价值在于真实，不在于显得正确。把走过的弯路写出来，比
  只写结论有用得多。
- **具体**。带上文件、行号、提交号、当时的输出。可核对细节是故事和空谈的分界线。
- **写清楚"当时不知道什么"**。事后视角很容易把过程写成一帆风顺，那样就失去意义了。
- **不要复述 `docs/`**。结论请链接过去，故事只讲过程。

## 命名与索引

`NNN-短标题.md`，编号递增，不重编号。写完在下面加一行。

| # | 标题 | 主题 |
| --- | --- | --- |
| [001](001-the-router-detour.md) | 框架忘记了自己做过的决定 | Page / Router 合约的追查与重新收敛 |
| [002](002-the-glyph-atlas-upload.md) | 一次页面切换卡顿，和它顺带带出的两个洞 | 字形图集的全量上传、写满即崩，以及一次哨兵值改动捅出的越界写 |
| [003](003-the-grid-that-owned-the-viewport.md) | 一个 Grid 接管了整棵树的视口 | 外壳尺寸不收敛的追查：一个控件拿自己的尺寸当 viewport 重排了整棵树 |
| [004](004-the-key-that-was-not-an-identity.md) | 那个不承担身份的 key | 路由 API 加固：类型键分标签、失败带原因，以及一次被 grep 藏起来的编译失败 |
| [005](005-the-animation-system-that-was-never-plugged-in.md) | 造好了却没接出去的动画系统 | 侧边栏动效带出的动画系统普查：循环、state layer、Group、Keyframes、主题版本信号五个缺口 |
| [006](006-the-animation-that-could-not-fire.md) | 那个不可能触发的动画 | 失效功能掩盖的悬垂捕获、"测了原语没测接线"的盲区，以及一处硬编码颜色如何验证了 005 的预言 |
| [007](007-two-designs-corrected-by-the-user-view.md) | 两次被"用户视角"纠正的设计 | 七条使用反馈引出的属性代价分级，以及我把 anchors 当装饰、把 static_assert 当解法这两次错判 |
| [008](008-spring-hitches-and-leak-evidence.md) | 卡顿帧不能靠透明度钳制修复 | 解析弹簧、缓存重算观测与两种不同结论的泄漏报告 |
| [009](009-focus-ring-and-the-missing-input-modality.md) | 焦点环：从"很丑"追到缺失的输入模态 | 方框焦点环的绘制错误、测试设备对形状是瞎的，以及焦点与选中的混淆 |
| [010](010-the-theme-signal-that-cannot-be-subscribed.md) | 主题变化发不出去：一个只能写的开关 | `ThemeManager` 缺少面向应用的外观信号，外壳无法响应外观变化 |
| [011](011-the-route-type-that-is-a-string.md) | 分组的类型是一个字符串：拼错就多一段 | 有序分组、`unordered_map` 的顺序陷阱，以及 `type` 的类型安全 |
| [012](012-from-focus-rings-to-input-sessions.md) | 从一个焦点环，讨论到输入会话的边界 | 无历史默认显示的取舍、两种 roving 模型、paint-only 失效，以及注入服务不能照搬同步生命周期 |
| [013](013-resource-scope-before-identity.md) | 资源自动构建之前，先找回查询丢掉的作用域 | 解耦不等待身份、纯内容 ID 的记录冲突、管理器八入口、发布代次，以及流和弱令牌的证据边界 |
| [014](014-the-dsl-that-kept-sending-authors-to-configure.md) | DSL 一边提供链式 API，一边把作者送回 configure | Label 作者能力、Slint/QML 的取舍、有限宽度文本测量，以及先测量后抽象 Section 的顺序 |
| [015](015-the-probe-that-was-not-in-version-control.md) | 探针在版本控制之外待了两周，然后我们决定换掉生产后端 | SDL3 探测入库、`spirv-val` 进构建图、真实页面在 SDL 上渲染，以及一次像素格式错位；D4 方向定案 |
| [016](016-swapping-the-production-backend-to-sdl3.md) | 把生产后端换成 SDL3：三条宿主契约，两个自己写出来的 bug | `IPlatformWindow` 拆分、SDL 宿主与设备、默认后端切换，以及只在真实宿主里才暴露的关闭语义与动画阶段 |
| [017](017-dsl-ergonomics-and-crtp-builder-mixins.md) | 一次写计数器示例暴露出的四处 DSL 摩擦，与把 `NodeBuilder` 拆成 CRTP 能力 Mixin 的决定 | 枚举沿 DAG 单一归属收口、非独断方法命名、CRTP 条件继承根治 IDE 补全污染、静态/响应式重载统一与人机协同 API 设计经验 |
