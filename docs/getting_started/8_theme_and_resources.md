# 主题、字体与资源入门

前面几章我们已经搭起了一个结构完整的多页面账号中心应用；现在，是时候给它加上最后一层“视觉表现力”了——自由切换亮暗外观与内置主题风格、按用户展示本地图片头像，以及在需要时为界面换上自定义字体。

本章作为入门指南的最后一章，直接延续第 7 章的多文件工程，介绍 NandinaUI 中最直接的主题切换与资源接入路径：先用开发期本地目录把图片和字体跑通，再说明何时需要升级到 `nanres` 资源包进行发布分发。

---

## 1. 切换亮暗外观与内置主题族

NandinaUI 默认会**跟随操作系统的亮暗外观设置**，且在系统切换深浅模式时自动响应。但在桌面应用中，给用户留一个手动覆盖开关和主题风格选择器同样非常常见。下面我们在第 7 章的侧边栏底部加入「主题族选择」与「暗色模式」开关。

### 1.1 先把开关放进侧边栏

打开 `main_window.cpp`，找到构建侧边栏底部区域（`sidebar_footer`）的代码，在「退出登录」上方加入一个 `widget::Switch`：

```cpp
auto light_dark_switch = ui.make<widget::Switch>("暗色模式");

auto sidebar_footer = ui.column(
        ui.make<widget::Divider>().width(scene::fill),
        ui.make<widget::Label>()
            .text(session_label)
            .width(scene::fill)
            .typography_role(theme::TypographyRole::caption),
        light_dark_switch,
        // ... 其余底部按钮（如退出登录）
    )
    .width(scene::fill)
    .gap(8);
```

编译运行后，侧边栏左下角已经多出一个开关，不过现在它还没有连上主题状态：

![在侧边栏底部加入暗色模式开关](images/8_theme_and_resources_1.png)

### 1.2 响应式读取当前亮暗状态

要让开关真正工作，需要分清两件事：**读取当前外观（读）** 与 **修改主题偏好（写）**。

NandinaUI 刻意把主题的“观察”和“修改”拆成两条通道。先看“读”——通过 `ui.theme_state()` 获取当前作用域的只读主题投影，再派生出一个 `Computed<bool>` 表示当前是否处于暗色外观：

```cpp
auto& theme_state = ui.theme_state();
auto& dark_now = ui.computed([&theme_state] {
    return theme_state.is_dark();
});

auto light_dark_switch = ui.make<widget::Switch>("暗色模式")
    .checked(dark_now);
```

这里有两点值得注意：
- `ui.theme_state()` 返回当前页面/外壳作用域持有的**只读主题投影**（同一作用域内共享一个实例，离开作用域自动注销观察者），它类似数据库里的“视图”，专门用来安全地响应外观、减弱动效与当前生效主题族的变化（提供 `is_dark()`、`appearance()`、`reduced_motion()`、`active_family()`、`active_scheme()` 等带依赖追踪的便捷读取器），不能通过它直接写回主题状态。
- 开关状态推荐用 **`.checked(dark_now)`** 绑定信号本身，而不是在构造参数里传 `dark_now.get()`：回想第 6 章讲过的原则，传 `.get()` 只会读一次构建期快照；而用 `.checked(dark_now)` 后，哪怕程序运行期间你直接去操作系统设置里切换深色/浅色模式，这个开关也会自动跟着拨动（且 `Switch::set_checked()` 不会反过来触发 `on_change`，不会产生循环回调）。

![开关自动同步当前系统的暗色外观状态](images/8_theme_and_resources_2.png)

### 1.3 通过 `ThemeManager` 写入亮暗偏好与切换主题族

要真正修改全局主题，只需通过 `ui.theme_manager()` 拿到 `theme::ThemeManager&`，在开关的 `.on_change(...)` 回调里调用 `set_appearance_preference(...)`（和 `set_motion_preference(...)` 完全对称，对应 `system` / `light` / `dark` 三态偏好）：

```cpp
auto& theme_state = ui.theme_state();
auto& dark_now = ui.computed([&theme_state] {
    return theme_state.is_dark();
});

auto& themes = ui.theme_manager();
auto light_dark_switch = ui.make<widget::Switch>("暗色模式")
    .checked(dark_now)
    .on_change([&themes](const bool dark) {
        (void)themes.set_appearance_preference(
            dark ? theme::ThemePreference::dark : theme::ThemePreference::light
        );
    });
```

运行后拨动开关，整个窗口（侧边栏、顶栏、卡片、文字与所有页面）会立即在亮色和暗色外观之间切换，无需重建任何控件：

![点击暗色模式开关实时切换亮暗外观](images/8_theme_and_resources_3.gif)

`NanApplication` 启动时默认已经注册好全部 4 套内置亮暗成对主题族（`default_theme` / `butter` / `fluent` / `material`，可通过 `NanApplicationConfig::register_builtin_themes` 控制）。想在侧边栏加上主题风格下拉框，只需枚举 `themes.catalog().paired_families()`，选中时调用 `themes.select_family(...)`——切风格时会自动保留当前的亮/暗/跟随系统偏好：

```cpp
// 直接切到指定内置主题族（强类型枚举，避免手写字符串）
(void)themes.select_family(theme::BuiltInFamily::butter);

// 或者动态枚举目录中所有已配齐亮/暗方案的主题族，交给 Select 下拉框展示
const auto families = themes.catalog().paired_families();
std::vector<std::string> family_labels;
for (const auto& family : families) {
    family_labels.push_back(family.display_name);
}

auto& active_family_index = ui.computed([&theme_state, families]() -> int {
    const auto active = theme_state.active_family();
    if (!active) {
        return -1;
    }
    for (std::size_t i = 0; i < families.size(); ++i) {
        if (families[i].id == *active) {
            return static_cast<int>(i);
        }
    }
    return -1;
});

auto family_select = ui.make<widget::Select>(family_labels)
    .width(scene::fill)
    .configure([&themes, families](widget::Select& select) {
        select.set_on_change([&themes, families](const int idx) {
            if (idx >= 0 && idx < static_cast<int>(families.size())) {
                (void)themes.select_family(families[idx].id);
            }
        });
    })
    .build();
ui.bind(family_select, &widget::Select::set_selected_index, active_family_index);
```

- 如果只需要一个按钮一键翻转亮/暗，也可以直接调 `themes.toggle_appearance()`；
- 如果要恢复“跟随操作系统亮暗设置”，传入 `theme::ThemePreference::system` 即可；
- 需要高级自定义场景（例如锁死单一固定方案 `FixedThemeSelection`、或传入未注册匿名快照）时，底层的 `themes.select(theme::ThemeSelection)` 依然完整可用。

![通过侧边栏下拉框实时切换内置主题族（Default / Butter / Fluent / Material）](images/8_theme_and_resources_4.gif)

---

## 2. 挂载本地图片并按用户动态展示

在第 7 章里，个人信息页的头像用的是 `widget::Avatar` 生成的首字母圆圈。现在我们往工程里放入真实图片，让 `alice` 和 `bob` 登录后各自展示不同的头像。

在示例工程目录下建立 `assets/` 目录：

```text
08_theme_and_resources/
├── assets/
│   ├── avator.jpg                        # alice 的演示头像
│   ├── avator2.png                       # bob 的演示头像
│   └── fonts/
│       └── jetbrains-mono-regular.ttf    # 第 3 节要用的演示字体
├── app_store.hpp
├── main.cpp
├── main_window.cpp
├── routes.cpp
└── pages/
```

### 2.1 在窗口打开前挂载本地目录

NandinaUI 不鼓励在界面代码里到处硬编码相对磁盘路径（例如 `"../../assets/avator.jpg"`），而是通过**逻辑资源键（`ResourceKey`）与 `res://` URI**把“界面引用什么资源”和“资源实际存在哪”解耦。

开发阶段，不需要手写资源清单，只需在 `main.cpp` 创建窗口**之前**调用一行 `app.mount_directory(...)`：

```cpp
// assets_dir 指向本地 assets/ 目录；第二个参数 "assets" 是逻辑键前缀。
// 挂载后：
//   assets/avator.jpg                        -> res://assets/avator.jpg
//   assets/avator2.png                       -> res://assets/avator2.png
//   assets/fonts/jetbrains-mono-regular.ttf  -> assets/fonts/jetbrains-mono-regular.ttf
if (const auto mounted = app.mount_directory(assets_dir, "assets"); !mounted) {
    log::warn("failed to mount assets: {}", mounted.error().message);
}
```

这里有两条务必记住的规则：
1. **挂载时机必须在窗口创建与首次消费图片/字体之前**：这样窗口启动后 `TextureCache` 和 `FontLoader` 才能第一时间查到资源。
2. **目录里的文件名必须符合 `ResourceKey` 规范**：只允许 **ASCII 小写字母 `a-z`、数字 `0-9`、`.`、`_`、`-`**（子目录用 `/` 分隔），不允许大写字母、空格或中文字符。之所以在开发期就严格检查，是因为后续升级到 `nanres` 资源包时沿用同一套键规范，避免跨平台大小写敏感差异。

为了让你无论在构建目录、工程根目录还是 IDE 里点击运行都能找到 `assets/`，示例的 `main.cpp` 用一个小函数按「可执行文件同级 `assets/` → 当前工作目录 `assets/` → 构建期注入的源码目录 `NANDINA_EXAMPLE_ASSETS_DIR`」的顺序查找目录，既方便开发期直接运行，也兼容把 `assets/` 拷到可执行文件旁边独立运行。

### 2.2 在 `AppStore` 中按用户映射头像 URI

在 `app_store.hpp` 里增加一个映射函数和响应式的 `current_avatar` 信号：

```cpp
[[nodiscard]] inline auto avatar_uri_for(std::string_view username) -> std::string {
    if (username == "bob") {
        return "res://assets/avator2.png";
    }
    return "res://assets/avator.jpg";
}
```

当 `AppStore::sign_in()` 校验通过时，把 `avatar_uri_for(username)` 一并写入 `current_avatar`（在 `reactive::batch(...)` 内原子更新）；退出登录时重置为空字符串。

### 2.3 用 `widget::Image` 展示并响应式切换头像

在 `ProfilePage` 中，用 `ui.make<widget::Image>()` 配合声明式链式配置直接绑定 `store.current_avatar`：

```cpp
auto avatar_frame =
    ui.surface()
        .width(72)
        .height(72)
        .configure([](widget::Surface& box) {
            box.set_padding(foundation::NanInsets::all(0.0F));
            box.set_box_style(theme::BoxStyle{
                .fill = theme::ThemeColor::token(theme::ColorToken::muted),
                .border = theme::ThemeColor::token(theme::ColorToken::border),
                .border_width = theme::ThemeScalar::token(theme::ScalarToken::border_thin),
                .radius = theme::ThemeScalar::token(theme::ScalarToken::radius_md),
            });
        })
        .child(
            ui.make<widget::Image>()
                .source(store.current_avatar)
                .image_scale(widget::ImageScale::cover)
                .width(scene::fill)
                .height(scene::fill)
        );
```

同时，我们在侧边栏底部的会话状态行里也通过 `ui.when(store_.logged_in, ...)` 放了一张 `28×28` 的响应式缩略头像——无需重启或重建侧边栏，切换账号登录时，侧边栏缩略图和个人信息页大图都会自动更新为对应用户的头像：

![分别登录 alice 与 bob，侧边栏缩略图与个人信息页头像实时切换为对应的本地图片](images/8_theme_and_resources_5.gif)

关于 `widget::Image` 常用的适配模式（`widget::ImageScale`）：
- `ImageScale::cover`：等比缩放铺满容器，超出部分按中心（或 `set_cover_anchor`）裁剪，最适合头像与封面图；
- `ImageScale::contain`：完整保留整张图片，在容器内留白，可配合 `.alignment(widget::ImageAlignment::center)` 调整放置位置；
- `ImageScale::stretch`：拉伸填满整个布局盒，长宽比不一致时会变形。

此外，`widget::Image` 还支持 `.tint(...)`（支持固定颜色或信号）、`.placeholder_color(...)` 与 `.load_mode(...)`（默认 `automatic`，优先走后台线程解码 + UI 线程按帧上传纹理，避免大图卡顿主线程）。

---

## 3. 注册并使用本地自定义字体

### 3.1 默认情况已经发生的事

即使你一行字体代码都不写，NandinaUI 在应用启动时也会自动完成跨平台系统字体发现（Linux 上依次探查 `gsettings` / GTK / KDE / Fontconfig，Windows 上使用 DirectWrite），并自动补全 CJK 回退链；在无系统字体的最小环境里，还会安全回退到框架内置的 `families/default-ui`。

因此，绝大多数应用根本不需要为常规中文/英文正文手动找字体；只有在需要**品牌展示字、等宽代码字、数字标尺字**或**跨平台完全一致的排版视觉**时，才需要注册自定义字体。

### 3.2 注册本地字体文件

前一步 `app.mount_directory(assets_dir, "assets")` 已经把 `assets/fonts/jetbrains-mono-regular.ttf` 挂载成了逻辑键 `assets/fonts/jetbrains-mono-regular.ttf`。接着在 `main.cpp` 中调用 `app.register_font_family(...)` 把它注册成一个命名字体族：

```cpp
const auto font_registered = app.register_font_family(theme::FontFamilyDeclaration{
    .family = resource::ResourceKey("families/demo-mono"),
    .faces = {
        theme::FontFaceDeclaration{
            .resource = resource::ResourceKey("assets/fonts/jetbrains-mono-regular.ttf"),
            .weight = 400,
            .slant = theme::FontSlant::normal,
        },
    },
});
```

注意这里有三个非常实用的细节：
- **不需要手动拼接 CJK 回退链**：NandinaUI 的字体解析链顺序是 `请求的 family → 它的显式 fallbacks → 注册表默认族（如 families/system-ui） → 默认回退链（含 CJK 与内置安全网）`。因此即使 `jetbrains-mono-regular.ttf` 只包含拉丁字符和数字，当同一行文本里混排中文（例如 `• profile:read — 查看个人档案与登录会话`）时，英文字母与冒号走 JetBrains Mono，中文部分会自动无缝回退到系统 UI 字体，不会出现豆腐块。
- **单字重也能正常加粗/斜体**：当某个自定义字体族只提供了 Regular（400）字面时，如果控件请求了粗体或斜体，排版管线会自动应用合成粗体/斜体回退；如果你把 Bold（700）或 Italic 的 `.ttf` 一并放进 `faces` 列表，则会优先使用真实字面。
- **局部生效 vs 全局替换**：默认 `is_default = false`，不影响整个应用的默认字体；如果把 `is_default = true` 传给 `FontFamilyDeclaration`，则会把它设为应用级全局默认字体族。

### 3.3 在界面上应用自定义字体

在 `ProfilePage` 和 `UserDetailPage` 中，只需给需要等宽排版的 `Label` 链式调用 `.font_family(...)`：

```cpp
const auto mono_font = resource::ResourceKey("families/demo-mono");

ui.make<widget::Label>("@" + profile.username + "  ·  " + profile.email)
    .typography_role(theme::TypographyRole::caption)
    .font_family(mono_font)
```

在 `UserDetailPage` 的权限清单里，每一条都形如 `• profile:read — 查看个人档案与登录会话`：你可以直观看到前半段权限标识呈现清晰的等宽风格，后半段中文依然保持系统正文字体。需要撤销单控件字体覆盖、恢复主题继承时，可以调用 `label->clear_font_family()`。

![登录后静态效果：bob 的本地头像（res://assets/avator2.png）与自定义等宽字体（@bob · bob@nandina.dev）同步生效](images/8_theme_and_resources_6.png)

---

## 4. 从开发期目录升级到 `nanres` 资源包

看到这里你可能会问：`app.mount_directory()` 这么方便，为什么还需要 `nanres`？

核心区别在**开发体验**与**发布分发**的权衡：

| 维度 | `app.mount_directory()` / `DirectoryBackend` | `nanres` + `SQLiteBackend` |
| --- | --- | --- |
| **适用阶段** | 日常开发、教学示例、快速迭代素材 | 正式打包发布、跨机器分发 |
| **磁盘形态** | 散落的 `assets/` 文件夹 | 单个 `resources.db`（超大媒体可选外置 `external/`） |
| **缓存一致性** | 标记为 `non_snapshot`：磁盘文件可能随时被外部编辑器热改，因此不写入跨节点共享快照索引 | 内嵌 Blob 标记为 `package_snapshot`：内容不可变，可安全进入 `TextureCache` / `FontLoader` 共享缓存与 LRU 复用 |
| **完整性与防拼错** | 运行期扫描目录 | 打包期校验清单与 SHA-256，支持生成编译期 C++ 资源键常量头 |

最重要的是：**界面代码里所有的 `res://assets/...` 与 `ResourceKey` 一行都不用改**。

当你准备正式分发应用时，只需三步平滑切换：
1. 在资源根目录写一份 `resources.toml` 声明打包目录与前缀（例如 `key_prefix = "assets"`）；
2. 用 `nanres pack` 工具把素材打成 `resources.db` 放到可执行文件旁边的发布目录；
3. 在创建 `NanApplication` 时开启自动包发现：
   ```cpp
   app::NanApplication app{app::NanApplicationConfig{
       .application_id = "com.example.account-portal",
       .resource_package = "resources.db",
   }};
   ```
   框架会通过 `PlatformResourceLocator` 按「环境变量覆盖 → 可执行文件同级目录 → 平台安装数据目录」的顺序自动定位并挂载资源包，不依赖当前工作目录。

关于 `resources.toml` 完整字段、`nanres` 命令行参数、`TextureCache` 异步预算与可重定位部署细节，请参阅 [资源系统、字体与纹理缓存参考](../references/resources_and_fonts.md)。

---

## 5. 动手小练习

到这里，入门指南的 8 章内容就全部完成了。在合上教程之前，推荐亲手改两处小地方来检验一下是否真的掌握了资源与字体链路：

1. **导入一张你自己的图片，给第三位用户换上专属头像**：
   - 准备一张自己的 `.jpg` 或 `.png` 图片（记得压缩到合适尺寸，比如 `512×512` 以内，且文件名**全小写**，例如 `carol.png`），放进 `08_theme_and_resources/assets/`；
   - 打开 `app_store.hpp`，在 `avatar_uri_for()` 里增加一个分支：当 `username == "carol"` 时返回 `"res://assets/carol.png"`（顺手也可以在 `sign_in()` 里给 `carol` 填一份个人简介）；
   - 打开 `pages/login_page.cpp`，照着 `填充 alice` / `填充 bob` 再加一个 `填充 carol` 按钮，重新编译运行并登录 `carol`，确认侧边栏缩略图和个人信息页头像都正确显示出了你的图片。
2. **用你电脑里的一款本地字体替换示例字体**：
   - 从你自己的电脑里挑一款喜欢的 `.ttf` 字体文件（例如 Linux 下的 `/usr/share/fonts/`，或 Windows 下的 `C:\Windows\Fonts\`），复制一份到 `08_theme_and_resources/assets/fonts/`，并将文件名改成符合 `ResourceKey` 规范的全小写名称（如 `my-font.ttf`）；
   - 修改 `main.cpp` 中 `FontFaceDeclaration::resource` 指向 `"assets/fonts/my-font.ttf"`，重新编译运行，观察个人信息页和权限清单的字体变化；
   - 进阶挑战：试着在 `FontFamilyDeclaration` 中加上 `.is_default = true`，看看把自定义字体设为应用全局默认字体后的效果，再体会一下改回 `false` 仅局部应用的区别。

---

## 6. 完整参考代码与运行体验

完整工程已收录在配套仓库 `NandinaExample` 中，可直接编译运行：

- 工程目录：[`getting_started/08_theme_and_resources/`](https://github.com/CvRain/NandinaExample/tree/main/getting_started/08_theme_and_resources)
  - 入口与资源/字体挂载：[`main.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/08_theme_and_resources/main.cpp) · [`meson.build`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/08_theme_and_resources/meson.build)
  - 状态与头像映射：[`app_store.hpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/08_theme_and_resources/app_store.hpp)
  - 常驻外壳与主题切换：[`main_window.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/08_theme_and_resources/main_window.cpp)
  - 头像与自定义字体页面：[`pages/profile_page.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/08_theme_and_resources/pages/profile_page.cpp) · [`pages/user_detail_page.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/08_theme_and_resources/pages/user_detail_page.cpp) · [`pages/login_page.cpp`](https://github.com/CvRain/NandinaExample/blob/main/getting_started/08_theme_and_resources/pages/login_page.cpp)

在 `NandinaExample` 根目录编译并运行：

```bash
meson compile -C buildDir 08_theme_and_resources
./buildDir/getting_started/08_theme_and_resources/08_theme_and_resources
```

推荐按下面的顺序完整体验一遍：
1. 在左侧边栏底部的下拉框里依次切换 `Nandina Default` / `Butter` / `Fluent` / `Material` 四套内置主题族，并拨动「暗色模式」开关观察整窗即时换肤；
2. 点击左侧「账号登录」，先点「填充 alice」→「立即登录」，查看个人信息页的 `avator.jpg` 头像、侧边栏底部缩略图以及 `@alice · alice@nandina.dev` 的等宽演示字体；
3. 点击「查看权限详情（带参路由）」，观察权限列表中英文走 `jetbrains-mono-regular.ttf`、中文自动回退系统字体的混排效果；
4. 退出登录后再点「填充 bob」→「立即登录」，确认个人信息页与侧边栏同步切换成 `avator2.png` 头像。

---

## 7. 主题与资源常见坑速查

1. **在窗口创建之后才调用 `mount_directory()` 或 `register_font_family()`**：窗口初始化时已经开始解析默认字体和首屏资源，晚于此时挂载会导致首次渲染找不到图片或字体；请始终在 `main()` 中创建窗口之前完成挂载与注册。
2. **往 `assets/` 里放了含大写字母或空格的文件名**：`mount_directory()` 与 `nanres` 都遵循严格的 `ResourceKey` 规范（仅小写字母、数字、`.`、`_`、`-`）；遇到大写文件名（如 `JetBrainsMono-Regular.ttf` 或 `Avatar.PNG`）会直接返回 `invalid_configuration` 错误，改名成全小写即可。
3. **直接把数兆的超高分辨率原图塞进小头像框**：虽然 `widget::Image` 支持等比缩放与异步解码，但将 `2400×2400`、6 MB 的原图用于 `72×72` 头像会徒增仓库体积与解码耗时；建议把静态 UI 素材提前缩放到目标展示尺寸的 `2×` 左右（如 `512×512`）后再放入仓库。
4. **混淆 `ui.theme_state()` 与 `ui.theme_manager()`**：读取当前是否暗色、当前主题族用 `ui.theme_state()`（只读响应式投影），修改外观偏好或切换主题族用 `ui.theme_manager()`；且不要在主题变更回调内部再次写入 `ThemeManager`（禁止重入）。

---

## 最后

恭喜你完成了全部 8 章入门指南！你现在已经掌握了用 NandinaUI 构建一个真实桌面应用所需的全部主干能力：窗口生命周期、布局约束、响应式信号、多页路由与常驻外壳、共享状态、主题切换以及图片与字体资源接入。

接下来可以按你的需要进入进阶文档继续探索：

- 深入理解设计令牌、`styles.toml` 外部换肤、自定义主题派生与对比度校验：[主题、设计系统与样式覆盖参考](../references/theme_and_styling.md)
- 深入学习 `nanres` 资源打包、异步纹理管线与可重定位发布：[资源系统、字体与纹理缓存参考](../references/resources_and_fonts.md)
- 查阅全部 46 个内置控件的用法、变体与键盘语义：[组件手册](../components/README.md)
- 按实际场景查找完整解决方案：[场景实战指南](../guide/README.md)

## 本章涉及的核心 API

- 主题读写与内置主题族：`ui.theme_state()`（`ThemePresentation::is_dark()` / `active_family()` / `reduced_motion()`）、`ui.theme_manager()`、`ThemeManager::set_appearance_preference()`、`ThemeManager::toggle_appearance()`、`ThemeManager::select_family()`、`ThemeSchemeCatalog::paired_families()`、`theme::BuiltInFamily`、`NanApplicationConfig::register_builtin_themes`。
- 本地目录与资源解析：`NanApplication::mount_directory()`、`resource::DirectoryBackend::open_directory()`、`resource::ResourceKey`、`res://` URI。
- 图片展示：`widget::Image`、`.source()`、`.image_scale()`（`ImageScale::cover` / `contain` / `stretch`）、`.alignment()`、`.tint()`、`.load_mode()`。
- 自定义字体：`NanApplication::register_font_family()`、`theme::FontFamilyDeclaration`、`theme::FontFaceDeclaration`、`.font_family()`、`Label::clear_font_family()`。
