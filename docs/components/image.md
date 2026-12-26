# Image

`Image` 是纹理图片展示控件，支持从文件系统路径或 `res://` 资源 URI 懒加载图片，并提供 `stretch` / `contain` / `cover` 三种适配模式、`contain` 对齐、`cover` 百分比裁剪锚点、源区域裁剪（`source_rect`）、着染（`tint`）、加载占位色、异步资源解码以及基于视口距离的预取控制。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/image_dark.png">
  <img alt="Image 组件外观预览" src="images/image_light.png" width="780">
</picture>

| 属性 | 说明 |
| --- | --- |
| 头文件 | `#include <nandina/widget/image.hpp>` |
| 命名空间 | `nandina::widget` |
| API 级别 | `public` |
| 继承链 | `scene::NanControl` |
| 声明式入口 | `ui.make<widget::Image>(source = {})`（自动注入 `ui.resource_manager()`） |
| 直接工厂 | `widget::Image::create(std::string source = {})` |
| 语义角色 | `semantics::Role::none`（未覆写默认语义；对信息类图片请使用 `set_semantics_override(...)` 补充语义标签） |
| 主题配方 | 无独立主题配方（外观由纹理内容、`tint`、`placeholder_color` 与容器布局控制） |

---

## 何时使用

当界面需要展示位图插画、封面图、缩略图、照片或精灵图切片时使用 `Image`：

| 场景 | 建议 |
| --- | --- |
| 展示 `res://` 打包图片或本地图片文件，控制适配、裁剪与懒加载 | **本组件**（`Image`） |
| 仅展示用户名首字母/双词缩写的圆形头像占位 | 改用 [`Avatar`](avatar.md) |
| 需要让图片或其他子控件严格保持固定宽高比（如 16∶9 卡片封面） | 配合 [`AspectRatio`](aspect_ratio.md) 包裹 `Image` |
| 需要为图片添加圆角边框、阴影或背景卡片外框 | 外层包裹 [`Card`](card.md) 或 [`Surface`](surface.md) |
| 图片加载前的脉动骨架占位块 | 改用 [`Skeleton`](skeleton.md)（或配置本组件的 `placeholder_color`） |

---

## 快速开始

### 声明式写法（推荐）

通过 `BuildContext`（`ui`）创建时，`ComponentTraits<Image>` 会自动注入 `ui.resource_manager()`，并在挂载到场景树后自动接入窗口的 `TextureCache`，可直接加载 `res://` 资源：

```cpp
#include <nandina/widget/image.hpp>

auto cover = ui.make<widget::Image>("res://images/hero.png")
                 .width(320.0F)
                 .height(180.0F)
                 .image_scale(widget::ImageScale::cover)
                 .build();
```

### 直接构造写法

脱离 `BuildContext` 使用 `Image::create(...)` 加载 `res://` URI 时，需要手动注入 `ResourceManager`（以及离线/测试场景下的 `TextureCache`）：

```cpp
auto img = widget::Image::create("res://images/logo.png");
img->set_resource_manager(&resource_manager);
img->set_scale_mode(widget::ImageScale::contain);
img->set_alignment(widget::ImageAlignment::center);
```

---

## 常见用法

### 三种缩放模式与 `contain` 对齐

- `ImageScale::stretch`（默认）：将源区域直接拉伸铺满目标布局盒（比例不一致时会变形）；
- `ImageScale::contain`：等比缩放并完整显示源图，空白区位置由 `alignment(...)` 控制（`center` / `start` / `end`）；
- `ImageScale::cover`：等比缩放并完全铺满目标布局盒，超出部分按 `cover_anchor(...)` 裁剪。

```cpp
auto contained = ui.make<widget::Image>("res://images/diagram.png")
                     .width(240.0F)
                     .height(160.0F)
                     .image_scale(widget::ImageScale::contain)
                     .alignment(widget::ImageAlignment::start)
                     .build();
```

### `cover` 裁剪锚点与 `AspectRatio` 组合

`cover_anchor(percent(x), percent(y))` 控制在源图**可裁剪余量**中的定位比例（默认 `50% / 50%` 居中）：
- 人像封面偏上构图：`.cover_anchor(widget::authoring::percent(50), widget::authoring::percent(15))` 优先保留顶部；
- 横幅左/右端取景：`.cover_anchor(widget::authoring::percent(0), widget::authoring::percent(50))` 对齐左缘。

```cpp
auto banner = ui.aspect_ratio(
    16.0F / 9.0F,
    ui.make<widget::Image>("res://images/portrait.png")
        .width(widget::authoring::fill)
        .height(widget::authoring::fill)
        .image_scale(widget::ImageScale::cover)
        .cover_anchor(
            widget::authoring::percent(50),
            widget::authoring::percent(20)
        )
);
```

### 精灵图源区域裁剪与着染（`source_rect` / `tint`）

`set_source_rect(...)` 按**纹理像素坐标**裁出子图，再套用 `scale_mode` 与 `cover_anchor`；`set_tint(...)` 对绘制像素做颜色乘法着染（同时与节点透明度相乘）：

```cpp
auto sprite = ui.make<widget::Image>("res://images/icons_sheet.png")
                  .width(32.0F)
                  .height(32.0F)
                  .image_scale(widget::ImageScale::contain)
                  .configure([](widget::Image& img) {
                      img.set_source_rect(
                          foundation::NanRect::from_xywh(64.0F, 0.0F, 32.0F, 32.0F)
                      );
                      img.set_tint(foundation::NanColor::from_hex(0x38BDF8));
                  })
                  .build();
```

### 占位色、异步加载与滚动视口预取

在长列表中展示大量 `res://` 图片时，可设置 `placeholder_color` 与 `prefetch_distance`，避免屏幕外远端图片过早触发解码与上传：

```cpp
auto thumb = ui.make<widget::Image>("res://gallery/photo_01.jpg")
                 .width(160.0F)
                 .height(120.0F)
                 .image_scale(widget::ImageScale::cover)
                 .configure([](widget::Image& img) {
                     img.set_load_mode(widget::ImageLoadMode::asynchronous);
                     img.set_placeholder_color(foundation::NanColor::from_hex(0xE2E8F0));
                     img.set_prefetch_distance(240.0F);
                 })
                 .build();
```

---

## 外观、变体与状态

`Image` 无主题变体枚举，其渲染适配与加载生命周期由以下枚举控制：

### 缩放模式（`widget::ImageScale`）

| 枚举值 | 默认 | 说明 |
| --- | --- | --- |
| `ImageScale::stretch` | 是 | 拉伸整张源区域填满目标矩形（可能改变宽高比） |
| `ImageScale::contain` | 否 | 等比缩放以完整放入目标矩形，剩余空间留白 |
| `ImageScale::cover` | 否 | 等比缩放以铺满目标矩形，裁剪源图多余部分 |

### `contain` 对齐（`widget::ImageAlignment`）

仅在 `ImageScale::contain` 时生效，对 `stretch` 和 `cover` 无影响：

| 枚举值 | 默认 | 说明 |
| --- | --- | --- |
| `ImageAlignment::center` | 是 | 在目标矩形中水平与垂直居中 |
| `ImageAlignment::start` | 否 | 贴齐目标矩形左上角 |
| `ImageAlignment::end` | 否 | 贴齐目标矩形右下角 |

### 加载模式（`widget::ImageLoadMode`）与加载状态（`widget::ImageLoadState`）

| 枚举 | 可选值与默认 | 说明 |
| --- | --- | --- |
| `ImageLoadMode` | `automatic`（默认） / `synchronous` / `asynchronous` | 对 `res://` 资源且 `TextureCache` 支持异步加载时，`automatic` 与 `asynchronous` 均提交后台解码；`synchronous` 强制同步加载 |
| `ImageLoadState` | `idle`（初始） / `loading` / `ready` / `failed` | 反映当前资源的加载阶段；更换路径、服务、加载选项或加载模式时重置回 `idle` |

---

## 结构与资源加载生命周期

`Image` 是**无子槽位的叶子控件**，其纹理加载遵循以下契约：

1. **首次绘制时懒加载**：构造 `Image` 不会立即读取磁盘或解码；直到 `on_draw()` 首次执行且 `load_state_ == idle`、`!source_.empty()` 时触发加载。
2. **视口门控与优先级**：当 `prefetch_distance_ > 0` 且当前裁剪视口有效时，只有图片世界矩形与“外扩 `prefetch_distance_` 后的裁剪视口”相交才会触发加载，否则保持 `idle` 并绘制占位色。提交异步任务时以世界矩形到视口的轴对齐距离作为优先级（可见图片优先级为 `0`，最先加载）。
3. **两条解码路径**：优先使用窗口注入的 `TextureCache` 解码并经设备 RGBA 上传；若未配置可解码的 `TextureCache`，则回退到设备直载能力（`supports_direct_image_loading()`）。两者均不可用时置为 `failed` 并仅告警一次。
4. **自然尺寸驱动测量**：纹理加载前 `natural_size()` 为 `{0, 0}`，`on_measure()` 返回 `constraints.constrain(size())`；加载成功后 `natural_size()` 更新为纹理像素尺寸并标脏布局，后续测量在约束内优先采用自然尺寸。
5. **异步代际防串味**：每次重置加载都会递增内部 `load_generation_`，旧请求的异步回调抵达若代际或 `source` 不一致会被静默丢弃；回调经 `weak_ptr<Image>` 派发，控件提前销毁安全无悬垂。

---

## 完整 API 参考

### 构造与声明式入口

| 入口 | 签名 | 说明 |
| --- | --- | --- |
| 声明式构造 | `ui.make<widget::Image>(std::string source = {})` | 返回 `NodeBuilder<Image>`，并自动调用 `set_resource_manager(ui.resource_manager())` |
| 静态工厂 | `Image::create(std::string source = {})` | 返回 `std::shared_ptr<Image>`（不自动注入 `ResourceManager`） |
| 构造函数 | `explicit Image(std::string source = {})` | 直接构造，默认 `stretch`、`center`、`cover_anchor = (50, 50)`、`tint = #FFFFFF` |

### 构建器链式方法（`NodeBuilder<Image>`）

> 所有 `scene::NanControl` 通用布局约束（`.width(...)`、`.height(...)`、`.min_width(...)`、`.max_width(...)`、`.aspect_ratio(...)`、`.anchor_to(...)` 等）、表现层方法（`.opacity(...)`、`.scale(...)`、`.translate(...)`）与 `.configure(...)` 均适用。
> 注意：`set_source(...)`、`set_tint(...)`、`set_source_rect(...)`、`set_load_options(...)`、`set_load_mode(...)`、`set_placeholder_color(...)`、`set_prefetch_distance(...)`、`set_resource_manager(...)` 与 `set_texture_cache(...)` 无独立链式简写，请通过 `.configure([](widget::Image& img) { ... })` 或实例指针调用。

| 构建器方法 | 参数类型 | 对应行为 |
| --- | --- | --- |
| `.image_scale(mode)` | `widget::ImageScale` | 调用 `set_scale_mode(mode)` |
| `.alignment(alignment)` | `widget::ImageAlignment` | 调用 `set_alignment(alignment)` |
| `.cover_anchor(horizontal, vertical)` | `scene::PercentLength, scene::PercentLength` | 调用 `set_cover_anchor(horizontal, vertical)` |

### 实例方法参考

#### 来源与服务注入

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_source(std::string path)` / `source() const` | `void` / `std::string_view` | 设置文件系统路径或 `res://` URI；路径变化时释放旧纹理、重置为 `idle` 并标布局脏（同值无操作） |
| `set_resource_manager(resource::ResourceManager* resources)` / `resource_manager() const noexcept` | `void` / `ResourceManager*` | 注入或查询用于解析 `res://` 的非 owning 服务；切换指针后重置加载 |
| `set_texture_cache(render::TextureCache* cache)` / `texture_cache() const noexcept` | `void` / `TextureCache*` | 注入或查询非 owning 纹理缓存；切换指针后重置加载（挂载场景树时由 `apply_texture_cache()` 自动调用） |
| `apply_texture_cache(render::TextureCache& cache)` | `void` | 场景树服务注入钩子，等价调用 `set_texture_cache(&cache)` |

#### 适配、裁剪与着染

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_scale_mode(ImageScale mode)` / `scale_mode() const` | `void` / `ImageScale` | 设置或查询缩放模式（默认 `stretch`）；仅标重绘 |
| `set_alignment(ImageAlignment alignment)` / `alignment() const` | `void` / `ImageAlignment` | 设置或查询 `contain` 对齐（默认 `center`）；仅标重绘 |
| `set_cover_anchor(scene::PercentLength horizontal, scene::PercentLength vertical)` / `cover_anchor() const noexcept` | `void` / `foundation::NanPoint` | 设置或查询 `cover` 模式裁剪锚点（默认 `{50.0F, 50.0F}`）。每轴须有限且位于 `[0, 100]`，越界或非有限抛 `std::invalid_argument`；变更仅标重绘，不影响纹理缓存键与自然尺寸 |
| `set_source_rect(foundation::NanRect rect)` / `clear_source_rect()` / `source_rect() const` | `void` / `void` / `const std::optional<NanRect>&` | 设置、清除或查询纹理像素空间裁剪区域；仅标重绘 |
| `set_tint(foundation::NanColor tint)` / `tint() const` | `void` / `foundation::NanColor` | 设置或查询绘制期乘法着染色（默认纯白 `#FFFFFF`）；仅标重绘 |

#### 加载选项、占位与状态查询

| 函数 | 返回值 | 说明 |
| --- | --- | --- |
| `set_load_options(render::ImageLoadOptions options)` / `load_options() const` | `void` / `const render::ImageLoadOptions&` | 设置或查询解码阶段 CPU 预处理选项；调用后重置加载并按新选项重新解码/上传 |
| `set_load_mode(ImageLoadMode mode)` / `load_mode() const noexcept` | `void` / `ImageLoadMode` | 设置或查询同步/异步加载策略（默认 `automatic`）；值变化时重置加载 |
| `load_state() const noexcept` | `ImageLoadState` | 查询当前加载状态（`idle` / `loading` / `ready` / `failed`） |
| `natural_size() const` | `foundation::NanSize` | 返回已加载纹理的自然像素尺寸；未加载或加载失败时返回 `{0, 0}` |
| `set_placeholder_color(foundation::NanColor color)` / `clear_placeholder_color()` / `placeholder_color() const` | `void` / `void` / `const std::optional<NanColor>&` | 设置、清除或查询纹理尚未就绪时绘制的纯色占位矩形（随节点 `opacity` 合成）；仅标重绘 |
| `set_prefetch_distance(float distance)` / `prefetch_distance() const noexcept` | `void` / `float` | 设置或查询视口外扩预取距离（逻辑/世界单位，负值夹取到 `0.0F`；`0.0F` 关闭视口门控）；仅标重绘 |

### 辅助类型：`render::ImageLoadOptions`

定义在 `<nandina/render/render_device.hpp>`，在解码后、上传 GPU 前按固定顺序执行 CPU 预处理：

| 字段 | 类型与默认 | 执行顺序与说明 |
| --- | --- | --- |
| `crop` | `std::optional<foundation::NanRect> = std::nullopt` | 第 1 步：按像素坐标裁剪源图 |
| `resize` | `std::optional<foundation::NanSize> = std::nullopt` | 第 2 步：缩放到目标像素尺寸 |
| `tint` | `std::optional<foundation::NanColor> = std::nullopt` | 第 3 步：在像素级着染（烘入缓存纹理） |

---

## 交互行为（键盘、指针与焦点）

| 输入 | 行为 |
| --- | --- |
| `Tab` / `Shift+Tab` | 纯展示控件，`is_focusable()` 为 `false`，不获取焦点 |
| 键盘与指针 | 不消费键鼠事件；若需让图片响应点击、悬停或拖拽，请在外部包裹 [`PointerArea`](pointer_and_gesture_areas.md) 或 [`GestureArea`](pointer_and_gesture_areas.md) |

---

## 无障碍语义

`Image` 继承 `scene::NanNode` 的默认实现，未覆写 `semantics_properties()`：

| 属性 | 默认值与说明 |
| --- | --- |
| `role` | `semantics::Role::none`（纯装饰图片可保持默认，不打扰读屏器） |
| `label` | 空 |
| `value` / `hint` | 空 |
| `state` | `focusable = false` |
| `actions` | `semantics::Action::none` |

若图片承载业务信息（如产品主图、状态示意图），请通过继承自 `NanNode` 的 `set_semantics_override(...)` 提供替代文本：

```cpp
auto chart = ui.make<widget::Image>("res://images/sales_q4.png")
                 .width(400.0F)
                 .height(240.0F)
                 .configure([](widget::Image& img) {
                     img.set_semantics_override(semantics::Properties {
                         .role = semantics::Role::generic,
                         .label = "第四季度营收增长趋势图",
                     });
                 })
                 .build();
```

---

## 主题、配方与实例级定制

`Image` 不依赖主题配方，但支持结合主题颜色设置占位底色或着染，并支持 `NanNode2D` 表现层属性（`opacity` / `scale` / `translate`）：

```cpp
const auto muted_bg = ui.theme().palette.muted;

auto card_img = ui.make<widget::Image>("res://images/cover.jpg")
                    .width(widget::authoring::fill)
                    .height(180.0F)
                    .image_scale(widget::ImageScale::cover)
                    .opacity(0.95F)
                    .configure([muted_bg](widget::Image& img) {
                        img.set_placeholder_color(muted_bg);
                    })
                    .build();
```

---

## 最佳实践与常见陷阱

- **明确给出容器或图片尺寸，避免加载完成后布局跳动**：图片首次绘制前 `natural_size()` 为 `{0, 0}`。在列表、网格或卡片封面中，请始终指定固定宽高、`.width(fill)` 或外层 [`AspectRatio`](aspect_ratio.md)，并配合 `placeholder_color` 占位。
- **不要把 `cover_anchor` 当成 `contain` 对齐或目标坐标**：`cover_anchor` 仅在 `ImageScale::cover` 下生效，表示在源图多余裁剪区间的百分比位置；`ImageScale::contain` 的摆放位置由 `set_alignment(...)` 控制。
- **区分 `set_source_rect()` 与 `ImageLoadOptions::crop`**：`set_source_rect()` 在绘制期切分采样坐标，多张切片共享同一份 GPU 纹理且零重复解码；`ImageLoadOptions::crop` / `resize` / `tint` 会在 CPU 解码阶段生成新的缓存纹理，适合大图降采样以节省显存，但频繁修改会触发重新解码与上传。
- **脱离 `BuildContext` 加载 `res://` 必须注入 `ResourceManager`**：直接调用 `Image::create("res://...")` 时不会自动绑定资源管理器，忘记 `set_resource_manager(...)` 会导致 `load_state()` 变为 `failed`。
- **文件路径目前走同步加载**：`ImageLoadMode::asynchronous` 仅对经 `ResourceManager` 与 `TextureCache` 托管的 `res://` 资源生效；本地文件系统路径直接经 `TextureCache::load_file()` 同步加载。

---

## 相关组件

- [`AspectRatio`](aspect_ratio.md) —— 锁定图片容器的固定宽高比
- [`Avatar`](avatar.md) —— 圆形首字母/双词缩写头像占位
- [`Card`](card.md) / [`Surface`](surface.md) —— 为图片提供圆角底板、边框与阴影
- [`Skeleton`](skeleton.md) —— 骨架屏加载占位块
- [`PointerArea` / `GestureArea`](pointer_and_gesture_areas.md) —— 为图片附加点击、双击或拖拽交互

---

## 已知边界

- `Image` 自身不提供圆角裁剪（`border_radius`）与描边属性；需要圆角/阴影外观时请结合外层视觉容器或预处理透明圆角位图。
- 异步后台加载路径目前仅覆盖 `res://` 资源 URI；直接文件系统路径仍同步解码上传。
- 未内置加载完成/失败事件回调（如 `on_load` / `on_error`），需通过 `load_state()` 查询。
