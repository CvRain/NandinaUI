# 资源系统、字体与纹理缓存

本手册面向使用 NandinaUI 1.0 开发桌面应用的 C++26 开发者，系统说明框架的资源身份与后端挂载模型、`nanres` 构建打包与可重定位部署、跨平台字体发现与自定义注册、文本排版协议，以及 `TextureCache` 的同步/异步纹理加载与生命周期管理。

> 若想通过入门示例快速上手加载图片与字体，可先阅读 [主题、字体与资源入门](../getting_started/8_theme_and_resources.md)；单个组件的属性与配图请查阅 [Image](../components/image.md) 与 [Label](../components/label.md)。

---

## 1. 整体心智模型

NandinaUI 将**逻辑资源引用**、**物理存储后端**、**构建期打包部署**与**运行期解码缓存**分成四层，各层通过稳定的公共契约衔接：

```text
+-----------------------------------------------------------------------+
| 界面组件层（Label / TextField / Image / 自定义控件）                     |
|   只使用逻辑键（ResourceKey / res://）或字体族名，不感知磁盘与部署路径   |
+-----------------------------------+-----------------------------------+
                                    |
          +-------------------------+-------------------------+
          v                                                   v
+-----------------------------+               +-----------------------------+
| 字体与排版服务               |               | 窗口纹理缓存                 |
| FontFamilyRegistry /        |               | TextureCache                |
| FontLoader / HarfBuzz+FriBidi|              | (同步 + 两阶段异步 + LRU)   |
+--------------+--------------+               +--------------+--------------+
               |                                             |
               +----------------------+----------------------+
                                      v
+-----------------------------------------------------------------------+
| 资源域与路由层（ResourceManager）                                       |
|   多后端优先级挂载 · 弱域令牌 · 作用域解析（ResolvedResource / Stream）  |
+----+--------------------+---------------------+-------------------+---+
     |                    |                     |                   |
     v                    v                     v                   v
 MemoryBackend     DirectoryBackend       SQLiteBackend       BuiltinBackend
 (内存/热生成)     (开发期本地目录)       (发布期单包+外置)    (内置安全网字体)
```

这套分层保证了三个核心工程特性：

1. **引用与部署解耦**：无论是开发期直读本地目录、单测使用内存资源，还是发布期使用 `nanres` 打包的 SQLite 资源包，应用代码里的 `ResourceKey` 与 `res://` 引用都无需改动。
2. **作用域安全缓存**：缓存键绑定「资源管理器域 + 挂载 ID + 发布代次 + 记录 ID」，不会跨挂载或跨重载错误复用陈旧数据；同时严格区分快照与非快照来源。
3. **无后台阻塞主线程**：纹理缓存内置两阶段异步管线，在后台线程完成资源解析与 CPU 图像解码，在 UI 线程按帧预算执行 GPU 纹理上传。

---

## 2. 资源身份体系：`ResourceKey`、`ResourceId` 与 `res://` URI

相关头文件：`nandina/resource/resource.hpp`、`nandina/resource/resource_uri.hpp`、`nandina/resource/resource_stream.hpp`（命名空间 `nandina::resource`）。

### 2.1 `ResourceKey`：面向开发者的逻辑身份

`ResourceKey` 是应用代码中持久引用资源的唯一推荐方式，采用类似 POSIX 相对路径的规范格式：

- **长度限制**：`1` 至 `255` 字节，不能为空。
- **允许字符**：仅允许 ASCII 小写字母 `a-z`、数字 `0-9`、`.`、`_`、`-`，以及分段分隔符 `/`。
- **路径段约束**：禁止以 `/` 开头或结尾；禁止空分段（`//`）；禁止 `.` 与 `..` 路径段。
- **构造与校验**：
  - `ResourceKey::parse(std::string_view)`：安全解析，非法时返回 `std::nullopt`。
  - `explicit ResourceKey(std::string)`：构造时校验，非法则抛出 `std::invalid_argument`。

```cpp
using nandina::resource::ResourceKey;

if (auto key = ResourceKey::parse("images/banners/welcome.png")) {
    // key->value() == "images/banners/welcome.png"
}
```

### 2.2 `ResourceId`：包内 16 字节记录主键

`ResourceId` 是一个 16 字节（UUID 格式字符串 `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`）记录标识：

- 常用接口：`ResourceId::parse(text)`、`ResourceId::random()`、`to_string()`、`bytes()`、`is_nil()`。
- 非空约束：构造 `Resource` 时 `id.is_nil()` 会抛出 `std::invalid_argument`。
- **定位边界**：`ResourceId` 用于后端内部索引、记录唯一性与缓存作用域标识；**不要将其作为跨版本业务存档或配置文件的持久引用**。在 `nanres` 打包工作流中，每个资源的 `ResourceId` 由 `package_id + key` 经 SHA-256 截断 128 位确定性派生（`derive_resource_id`），因此两个不同 `key` 即使内容字节完全相同，也会各自拥有独立记录 ID，互不冲突。

### 2.3 `ResourceUri` 与 `res://` 规范

`ResourceUri::parse(std::string_view)` 解析统一资源 URI，返回 `std::expected<ResourceUri, ResourceUriError>`，支持五种协议（`ResourceUriScheme`）：

| Scheme | 枚举值 | 路径部分约束 | 典型用途 |
| --- | --- | --- | --- |
| `res://` | `ResourceUriScheme::res` | 必须是合法 `ResourceKey` | 引用挂载在 `ResourceManager` 中的应用资源（如 `res://images/logo.png`） |
| `builtin://` | `ResourceUriScheme::builtin` | 必须是合法 `ResourceKey` | 引用框架内置资源（如内置默认字体与许可文本） |
| `user://` | `ResourceUriScheme::user` | 必须是合法 `ResourceKey` | 标识用户数据目录命名空间下的逻辑资源 |
| `cache://` | `ResourceUriScheme::cache` | 必须是合法 `ResourceKey` | 标识缓存目录命名空间下的逻辑资源 |
| `file://` | `ResourceUriScheme::file` | 必须是以 `/` 开头的绝对路径 | 显式本地文件系统路径（如 `file:///abs/path/photo.png`） |

通用限制：所有 URI 均禁止包含 `?`、`#`、`\` 与 `\0`；`res://`、`builtin://`、`user://`、`cache://` 的路径部分不得以 `/` 开头。解析成功后可通过 `uri.resource_key()` 取出 `ResourceKey`（`file://` 返回 `std::nullopt`），或通过 `uri.file_path()` 取出绝对路径。

### 2.4 `Resource` 与 `ResourceStream`

资源读取分「全量物化」与「流式读取」两种消费接口：

- **`ResourceHandle`（`std::shared_ptr<const Resource>`）**：持有完整不可变字节数组（`bytes()`、`size()`、`media_type()`、`storage()`、`id()`、`key()`），适合字体、图标、中小尺寸图片与配置文本。
- **`ResourceStreamHandle`（`std::shared_ptr<ResourceStream>`）**：提供 `read(span)`、`seek(pos)`、`tell()`、`size()`、`seekable()`，返回 `std::expected<..., ResourceStreamError>`，适合超大音频、视频或流式二进制资产。
- **`ResourceStorage`**：标识物理来源，取值为 `memory`、`embedded_blob`、`external_file`。

---

## 3. `ResourceManager` 多挂载、后端类型与快照一致性

相关头文件：`nandina/resource/resource_manager.hpp`、`nandina/resource/resource_backend.hpp`、`nandina/resource/backends/{memory,directory,sqlite,builtin}_backend.hpp`。

### 3.1 四种内置资源后端对比

| 后端类型 | 头文件 | 典型场景 | 默认大小上限 | `ResourceConsistency` | 说明 |
| --- | --- | --- | --- | --- | --- |
| `MemoryBackend` | `backends/memory_backend.hpp` | 运行时生成数据、内嵌字节数组、单元测试 | 无硬限制（受内存约束） | `immutable_snapshot` | 支持 `insert`（`fail_if_present` / `replace`）、`add_alias`、`erase`；每次成功变更递增 `PublishGeneration` |
| `DirectoryBackend` | `backends/directory_backend.hpp` | 开发期本地目录加载、热改磁盘素材 | 物化 `64 MiB` / 流 `4 GiB` | `non_snapshot` | 支持 `open()` 显式清单与 `open_directory()` 递归自动扫描（亦可通过 `NanApplication::mount_directory()` 一行挂载）；默认跳过隐藏项与符号链接；不进入共享内容缓存 |
| `SQLiteBackend` | `backends/sqlite_backend.hpp` | 发布期 `nanres` 资源包（`resources.db` + 可选 `external/`） | 物化 `64 MiB` / 流 `4 GiB` | 内嵌 Blob：`package_snapshot`<br>外置文件：`non_snapshot` | 只读打开；校验 `application_id` 与 `schema_version`；外置路径禁止绝对路径与 `..` 逃逸 |
| `BuiltinBackend` | `backends/builtin_backend.hpp` | 框架内置安全网默认字体与许可文本 | 内置固定 | `immutable_snapshot` | 提供 `fonts/default` 与 `licenses/fonts/caskaydia-cove`；由 `NanApplication` 自动挂载在优先级 `-1000` |

> **可选构建提示**：如果应用不使用 SQLite 资源包，构建时可通过 Meson 选项 `-Dresource_sqlite=disabled` 关闭 `SQLiteBackend`，`ResourceManager` 与 `MemoryBackend` / `DirectoryBackend` / `BuiltinBackend` 仍完全可用。

### 3.2 多挂载优先级与启动挂载规则

`ResourceManager` 支持挂载任意数量的 `IResourceBackend`：

```cpp
auto mount_id = manager.mount(backend, /*priority=*/100);
manager.unmount(mount_id);
```

- **按 `ResourceKey` 查找**：按 `priority` **从高到低**短路搜索，第一个命中的后端获胜；当多个挂载拥有相同 `priority` 时，**先挂载者优先**（稳定排序）。别名沿同一后端的查找路径解析。
- **按 `ResourceId` 查找**：**`priority` 不参与平手裁决**。无命中返回空；仅一个挂载命中返回结果；多个挂载（含同一后端重复挂载两次）同时命中同一 `ResourceId` 时，返回 `ResourceErrorCode::ambiguous_resource_id` 并在错误信息中列出冲突的挂载 ID 与后端名。
- **应用启动挂载时机**：在 `NanApplication` 中调用 `app.mount_resource_backend(backend, priority)` 挂载自定义后端时，**必须在窗口创建与首次消费字体、图片或主题资源之前调用**。框架自动将 `BuiltinBackend` 挂载在优先级 `-1000`，默认 `priority = 0` 的应用后端会自然覆盖内置资源。
- **自动资源包发现**：`NanApplicationConfig::resource_package` **默认为空字符串**（启动时不自动搜索磁盘上的资源包）。需要自动定位并挂载 `nanres` 包时，将其显式设置为 `"resources.db"`；框架会按 `PlatformResourceLocator::resource_roots()` 顺序（优先级从 `1000` 递减）挂载发现的 SQLite 包，同时不排斥额外调用 `mount_resource_backend()` 挂载更高优先级的覆盖层（例如 `priority = 2000` 的主题扩展包）。

### 3.3 八个公开解析入口与作用域解析结果

`ResourceManager` 的全部查询都返回带完整作用域信息的 `ResolvedResource` 或 `ResolvedStream`（均包裹在 `ResourceResult<T>` 即 `std::expected<T, ResourceError>` 中）：

| 入口 | 返回类型 | 查找语义 |
| --- | --- | --- |
| `find(key)` | `ResourceResult<std::optional<ResolvedResource>>` | 按优先级短路；未找到返回 `std::nullopt`；后端 I/O 错误返回 `unexpected` |
| `find(id)` | `ResourceResult<std::optional<ResolvedResource>>` | 单一命中返回结果；多挂载命中返回 `ambiguous_resource_id` |
| `require(key)` | `ResourceResult<ResolvedResource>` | 同 `find(key)`，未找到转为 `ResourceErrorCode::not_found` |
| `require(id)` | `ResourceResult<ResolvedResource>` | 同 `find(id)`，未找到转为 `not_found`，保留 `ambiguous_resource_id` |
| `open_stream(key)` | `ResourceResult<std::optional<ResolvedStream>>` | 按优先级短路打开流 |
| `open_stream(id)` | `ResourceResult<std::optional<ResolvedStream>>` | 单一命中打开流；多挂载命中返回 `ambiguous_resource_id` |
| `require_stream(key)` | `ResourceResult<ResolvedStream>` | 同 `open_stream(key)`，未找到转为 `not_found` |
| `require_stream(id)` | `ResourceResult<ResolvedStream>` | 同 `open_stream(id)`，保留 `ambiguous_resource_id` |

`ResolvedResource` 与 `ResolvedStream` 携带四个核心作用域字段，并可通过 `scope_identity(resolved)` 提取为可比较的 `ResourceScopeIdentity` 缓存键：

- **`domain`（`ResourceDomainToken`）**：指向所属 `ResourceManager` 内部域的弱引用令牌。它不保活管理器；即使原管理器已销毁，两个不同已销毁域的控制块所有权依然可区分（基于 `std::owner_less`），不会误判相等。管理器移动（move）时域令牌保持不变。
- **`mount_id`（`ResourceMountId`）**：该挂载在当前管理器内的单调递增 ID，卸载后重挂会获得新 ID，永不复用。
- **`generation`（`PublishGeneration`）**：后端在返回本次快照时**原子配对**的发布代次（从 `0` 开始单调递增，达到上限则拒绝发布，绝不回绕）。
- **`id`（`ResourceId`）**：该资源在后端中的记录主键。

**定向重解析与生命周期保证**：

- 调用 `manager.resolve(reference)` 只在原 `domain` + `mount_id` + `generation` + `id` 作用域内重查，**绝不回退到全树搜索**；域已销毁、挂载已卸载或代次已变化时，返回 `ResourceErrorCode::expired_scope`。
- 已经取得的 `ResourceHandle` 持有不可变字节，卸载后端或销毁管理器不会使其失效；已打开的内存流同样可继续读完，已打开的文件流持有操作系统文件句柄，卸载本身不会中断读取（但不能阻止进程外对磁盘文件的改写）。

### 3.4 `ResourceConsistency`：为何目录与外置文件不进入共享缓存

```cpp
enum class ResourceConsistency {
    immutable_snapshot, // 字节对已交付句柄永不变化（MemoryBackend / BuiltinBackend）
    package_snapshot,   // 同一包发布代次内字节不可变（SQLiteBackend 内嵌 Blob）
    non_snapshot,       // 来源可能在后端之外被改写（DirectoryBackend / SQLite 外置文件）
};
```

缓存消费者通过 `is_snapshot(resolved.consistency)` 判断是否允许缓存：

- `immutable_snapshot` 与 `package_snapshot` 保证「只要 `(domain, mount_id, generation, id)` 相同，字节内容必然一致」，因此 `TextureCache` 等共享缓存可以安全地将其写入索引和 LRU 保留列表。
- **`DirectoryBackend` 与 `SQLiteBackend` 的 `external_file` 一律标记为 `non_snapshot`**。原因在于操作系统磁盘上的松散文件随时可能被外部编辑器或脚本原地修改（甚至保持相同文件大小），而只读后端的 `PublishGeneration` 不会感知进程外写入。如果这类资源仅凭 `(domain, mount_id, generation, id)` 进入共享内容缓存，用户热改图片或资源后就会命中旧缓存、看到过期画面。因此框架在契约层明确规定：**`non_snapshot` 结果可以直接加载并使用，但绝不写入共享内容缓存的索引与保留列表**。

### 3.5 C++26 示例：挂载多后端与安全解析

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/resource/backends/directory_backend.hpp>
#include <nandina/resource/backends/memory_backend.hpp>

#include <iostream>
#include <memory>
#include <vector>

namespace res = nandina::resource;

void mount_app_resources(nandina::app::NanApplication& app) {
    // 1. 开发期便捷挂载本地目录（低优先级：0；底层委托 DirectoryBackend::open_directory）
    //    目录下文件按相对路径映射为 "assets/<rel>"，并自动推断常见图片/字体/文本 MIME 类型。
    //    若需显式白名单、自定义别名或 expected_size 校验，可直接调用 DirectoryBackend::open()。
    if (auto mounted = app.mount_directory("./assets", "assets", /*priority=*/0); !mounted) {
        std::cerr << "mount directory failed: " << mounted.error().message << '\n';
        return;
    }

    // 2. 挂载内存覆盖层（更高优先级：100，优先于目录与内置资源）
    auto mem = std::make_shared<res::MemoryBackend>("runtime-override");
    std::vector<std::uint8_t> config_bytes = {'o', 'k'};
    if (auto inserted = mem->insert(
            res::ResourceId::random(),
            res::ResourceKey("config/banner.txt"),
            "text/plain",
            std::move(config_bytes),
            res::InsertMode::replace
        );
        !inserted)
    {
        std::cerr << "insert failed: " << inserted.error().message << '\n';
        return;
    }
    app.mount_resource_backend(mem, /*priority=*/100);

    // 3. 解析资源并检查快照一致性
    if (auto resolved = app.resources().require(res::ResourceKey("config/banner.txt"))) {
        const bool can_cache = res::is_snapshot(resolved->consistency);
        std::cout << "loaded " << resolved->resource->size()
                  << " bytes, cacheable=" << can_cache << '\n';
    }
}
```

---

## 4. `nanres` 打包、编译期常量头与可重定位部署

应用进入集成与分发阶段后，推荐使用 `nanres` 工具链将松散素材打包为带完整性校验的 SQLite 资源包，并可选生成编译期常量头，避免手写字符串拼错。

### 4.1 `resources.toml` 清单规范

`resources.toml` 是资源声明的唯一事实来源，放在资源目录根部（`nanres` 以该文件所在目录为基准解析相对路径）：

```toml
# 规范单段包标识（不含 '/'，仅小写字母、数字、'.'、'_'、'-'）
package = "com.example.studio"

# 单个源目录快捷写法（默认 "assets"），或使用 [[roots]] 声明多个扫描根
# source = "assets"
[[roots]]
path = "assets/images"
key_prefix = "images"

[[roots]]
path = "assets/fonts"
key_prefix = "fonts"

# 排除通配符
excludes = ["**/*.xcf", "**/*.psd", "**/.DS_Store"]

# 打包输出目录与自动内嵌阈值（默认 package_directory = "package"，embed_threshold = 1048576 即 1 MiB）
package_directory = "package"
embed_threshold = 1048576
include_hidden = false
allow_symlinks = false

# 按 glob 批量指定媒体类型、存储策略（auto / embedded / external）或流式标记
[[rules]]
glob = "images/*"
storage = "embedded"

[[rules]]
glob = "videos/*"
storage = "external"
streaming = true

# 针对单个逻辑 key 的显式映射与覆盖（优先级高于 [[rules]]）
# 即使底层源文件改名或位于扫描根之外，逻辑 key 依然保持稳定
[[resources]]
key = "config/default_theme"
path = "themes/studio-v2.toml"
media_type = "application/toml"
storage = "embedded"

# 逻辑别名：左侧为别名 key，右侧为已存在的规范目标 key
[aliases]
"images/app_icon" = "images/brand/icon_256.png"
```

关键规则：

- **显式映射优先**：当 `[[resources]]` 同时提供 `key` 与 `path` 时，该文件不再以路径派生 key 重复录入；同一物理文件不可被两个显式 key 重复映射；`path` 必须为相对路径且禁止包含 `.` 或 `..`。
- **存储策略**：`storage = "auto"`（默认）时，大小不超过 `embed_threshold` 的文件内嵌进 `resources.db`（`package_snapshot`），超过阈值的自动作为 `external/` 下的外置文件交付（`non_snapshot`）。

### 4.2 `nanres` CLI 常用命令

| 命令 | 作用 | 说明 |
| --- | --- | --- |
| `nanres init` | 在当前目录生成最小 `resources.toml` 与 `assets/` 目录 | 若 `resources.toml` 已存在则拒绝覆盖 |
| `nanres scan [--lock <path>]` | 扫描清单声明的源文件，计算 SHA-256 与派生 ID，写入 lock 清单 | 默认 lock 路径为 `resources.lock.toml`；在构建流程中通常由辅助脚本写至 build 目录，不污染源码树 |
| `nanres validate [--lock <path>]` | 校验当前源文件与 lock 清单是否完全一致 | 缺失或过期时返回非零退出码 |
| `nanres pack [--lock <path>] [--output <dir>]` | 依据 lock 打包生成 `resources.db` 与按需生成的 `external/` 目录 | 内容未变时保持输出不变（打印 `unchanged`） |
| `nanres keys --header <path>` | 根据 `resources.toml` 生成 C++ 编译期逻辑键常量头 | 内容未变时不重写文件，保留头文件 mtime 避免无效重编译 |
| `nanres schema` / `nanres --version` | 输出包格式版本号（当前为 `1`）与工具版本 | 用于构建期外部工具兼容性握手 |

### 4.3 编译期常量头工作流（`nanres keys --header`）

生成的头文件**仅包含规范逻辑 key 与别名**，绝不写入内部 `ResourceId`、源路径、摘要或安装目录。例如对于 `package = "com.example.studio"` 下的 `images/hero.png` 与别名 `images/app_icon`，生成的头文件形如：

```cpp
// Generated by nanres from resources.toml. Do not edit.
#ifndef NANDINA_GENERATED_RESOURCE_KEYS_PKG_COMDOTEXAMPLEDOTSTUDIO_HPP
#define NANDINA_GENERATED_RESOURCE_KEYS_PKG_COMDOTEXAMPLEDOTSTUDIO_HPP

#include <string_view>

namespace nandina::resource_keys::pkg_comDOTexampleDOTstudio
{
    inline constexpr std::string_view RESOURCE_IMAGES_APP_ICON = "images/app_icon";
    inline constexpr std::string_view RESOURCE_IMAGES_HERO_PNG = "images/hero.png";
} // namespace nandina::resource_keys::pkg_comDOTexampleDOTstudio

#endif
```

命名与校验规则：

- 命名空间前缀固定为 `pkg_`，包标识中的 `.`、`-`、`_` 分别转义为 `DOT`、`DASH`、`UNDERSCORE`，确保 `a.b`、`a-b`、`a_b` 永不碰撞。
- 常量名以 `RESOURCE_` 开头，将 key 中字母转为大写、非字母数字折叠为 `_`。若两个不同 key 折叠出相同常量名，`nanres keys` 会直接报错退出而非静默重命名。
- 一旦资源从 `resources.toml` 中移除并重新生成头文件，仍在 C++ 中引用该常量的代码会立刻在编译期暴露错误。

### 4.4 Meson `nandina_resource_toolchain` 集成

引入 NandinaUI 作为 Meson subproject 或在主工程构建时，当 `-Dresource_tools=true`（默认）或通过 `-Dexternal_nanres=/path/to/nanres` 指定外部兼容工具时，Meson 会导出 `nandina_resource_toolchain` 字典，包含四个条目：

| 键 | 内容 |
| --- | --- |
| `nanres` | 本机 `nanres` 可执行目标或外部 `nanres` 程序 |
| `build_helper` | `tools/nanres_build_helper.py` 调用命令（支持 `build` 与 `keys` 两种模式） |
| `stage_helper` | `tools/portable_stage.py` 可重定位目录组装脚本 |
| `template` | `meson/nandina_resources.build` 标准规则模板 |

典型 Meson 集成方式（同时产出资源包与可选编译期常量头，并与应用可执行目标建立显式依赖）：

```meson
nandina_proj = subproject('NandinaUI')
nandina_dep = nandina_proj.get_variable('nandina_dep')
res_tc = nandina_proj.get_variable('nandina_resource_toolchain')

# 1. 生成编译期常量头（作为 C++ 编译输入，确保先于编译生成）
app_res_keys = custom_target(
    'app_resource_keys',
    input: files('resources.toml'),
    output: 'resource_keys.hpp',
    command: [res_tc['build_helper'], 'keys', res_tc['nanres'], '@INPUT@', '@OUTPUT@'],
    build_always_stale: true,
)

# 2. 自动 validate → scan(到 build 目录) → pack，并输出 resource-location.json
app_res_pkg = custom_target(
    'app_resources',
    input: files('resources.toml'),
    output: 'resources',
    command: [res_tc['build_helper'], 'build', res_tc['nanres'], '@INPUT@', '@OUTPUT@'],
    build_by_default: true,
    build_always_stale: true,
)

# 3. 应用可执行目标依赖常量头；运行期与资源包一同部署
app_exe = executable(
    'my_studio',
    ['src/main.cpp', app_res_keys],
    dependencies: [nandina_dep],
)
```

> 交叉编译时请配置 `-Dresource_tools=false -Dexternal_nanres=/path/to/host-nanres`，避免在目标架构上编译本地打包工具。

### 4.5 `portable_stage` 可重定位部署与运行时定位

开发期运行可直接依托 `nanres_build_helper.py` 输出的 `resource-location.json`；正式发布可整体搬运的绿色目录时，使用 `tools/portable_stage.py`（或 `res_tc['stage_helper']`）：

```bash
python3 tools/portable_stage.py \
    --executable buildDir/my_studio \
    --resources buildDir/resources \
    --output dist/my_studio-portable
```

脚本会原子化生成如下自包含目录结构（若资源包内含符号链接则拒绝打包，确保跨机器拷贝安全）：

```text
dist/my_studio-portable/
├── my_studio               # 可执行文件
├── portable-stage.json     # 部署元数据（schema=1, executable, resources）
└── resources/
    ├── resources.db        # SQLite 资源包
    └── external/           # （如有）超过阈值或显式 external 的外置文件
```

应用启动时只需配置 `NanApplicationConfig::for_process("com.example.studio")` 并将 `resource_package` 设为 `"resources.db"`，`PlatformResourceLocator` 会按「可执行文件相对目录 → 用户数据目录 → 系统数据目录」的顺序定位并自动挂载 `resources/resources.db`，整个目录复制到任意路径或无开发环境的机器上均可直接运行。

---

## 5. 字体发现、注册与合成回退

相关头文件：`nandina/app/application_config.hpp`、`nandina/app/nan_application.hpp`、`nandina/theme/font_request.hpp`、`nandina/text/font_family.hpp`、`nandina/text/font_synthesis.hpp`、`nandina/text/system_fonts.hpp`。

### 5.1 启动策略：`DefaultFontPolicy`

`NanApplicationConfig::default_font_policy` 控制应用启动时的默认字体解析行为：

| 枚举值 | 行为 | 适用场景 |
| --- | --- | --- |
| `DefaultFontPolicy::system`（**默认**） | 发现并事务性注册系统/桌面默认 UI 字体族（`families/system-ui`）、可选等宽字体族（`families/system-mono`）与受控回退链，并将框架内置字体 `families/default-ui` 保留在回退链末尾作为安全网 | 所有真实桌面应用（开箱即用原生字体与 CJK 覆盖） |
| `DefaultFontPolicy::legacy_builtin` | 不读取桌面环境字体设置，始终以内置 `families/default-ui` 为默认族并按目录扫描补充系统 CJK 回退 | 确定性单元测试、无头渲染探针、像素级视觉回归基线 |

### 5.2 跨平台桌面字体发现与安全网兜底

在 `DefaultFontPolicy::system` 模式下，框架在应用初始化时按以下顺序解析桌面字体，且**仅提取字体族与回退链，不改写应用主题字号或字重**：

1. **环境变量显式覆盖**（Linux 与 Windows 均生效，优先级最高）：
   - `NANDINA_FONT_FAMILY`：覆盖默认 UI 字体族。
   - `NANDINA_MONO_FONT_FAMILY`：覆盖默认等宽字体族。
2. **Linux 桌面发现**：
   - **GNOME / GTK 桌面**：先查询 `gsettings`（`org.gnome.desktop.interface` 的 `font-name` / `monospace-font-name`，带 150 ms 超时保护），不可用时读取 `$XDG_CONFIG_HOME/gtk-4.0/settings.ini` 或 `gtk-3.0/settings.ini`。
   - **KDE Plasma 桌面**：依次尝试 `kreadconfig6`、`kreadconfig5`（`kdeglobals` `[General]` 的 `font` / `fixed`），不可用时直接解析 `$XDG_CONFIG_HOME/kdeglobals`。
   - **纯窗口管理器或回退**：直接交由 Fontconfig 解析 `sans-serif` 与 `monospace`。
   - **CJK 覆盖保障**：若主族与 Fontconfig 回退链未覆盖代表性 CJK 码位，自动从系统字体目录按优先级补充 CJK 字体（如 Noto Sans CJK、思源黑体、Sarasa、文泉驿等）。
3. **Windows 桌面发现**：
   - 通过 DirectWrite 运行时后端解析系统默认 UI 字体、等宽字体及受控回退链（同样遵守 `NANDINA_FONT_FAMILY` / `NANDINA_MONO_FONT_FAMILY` 覆盖）。
4. **事务性提交与安全网兜底**：
   - 所有系统字体族与回退链先预加载并整体校验，通过后原子提交（`apply_system_font_plan`）；若任意步骤无法建立可用主族，注册表保持原样并安全退回内置 `families/default-ui`（来源于 `BuiltinBackend` 的 `fonts/default`）。
   - 即使系统字体注册成功，`families/default-ui` 也始终留在默认回退链末尾，确保基础拉丁与符号字形永不缺失。

### 5.3 注册应用自定义字体族

应用不需要操作底层 FreeType 句柄，只需先将字体文件挂载到 `ResourceManager`，再通过 `NanApplication::register_font_family()` 或批量接口 `register_font_families()` 提交声明（与 `styles.toml` 中的 `[[fonts.family]]` 共用同一校验与事务逻辑）：

```cpp
#include <nandina/app/nan_application.hpp>
#include <nandina/theme/font_request.hpp>

namespace res = nandina::resource;
namespace theme = nandina::theme;

auto register_brand_fonts(nandina::app::NanApplication& app)
    -> std::expected<void, std::string> {
    theme::FontFamilyDeclaration brand {
        .family = res::ResourceKey("families/brand-sans"),
        .faces = {
            theme::FontFaceDeclaration {
                .resource = res::ResourceKey("fonts/brand-regular.ttf"),
                .face_index = 0,
                .weight = 400,
                .slant = theme::FontSlant::normal,
            },
            theme::FontFaceDeclaration {
                .resource = res::ResourceKey("fonts/brand-bold.ttf"),
                .face_index = 0,
                .weight = 700,
                .slant = theme::FontSlant::normal,
            },
            theme::FontFaceDeclaration {
                .resource = res::ResourceKey("fonts/brand-italic.ttf"),
                .face_index = 0,
                .weight = 400,
                .slant = theme::FontSlant::italic,
            },
        },
        .fallbacks = {
            res::ResourceKey("families/system-ui"),
        },
        .is_default = false, // 设为 true 可切换应用全局默认字体族
    };

    return app.register_font_family(brand);
}
```

- 批量注册 `register_font_families(std::span<const theme::FontFamilyDeclaration>)` 按声明顺序校验重名、字面列表与 `fallbacks` 引用，**全部通过后一次性生效**；任一声明校验失败时，已有注册表完全不受影响。
- 若使用 TrueType Collection（`.ttc`），通过 `face_index` 指定集合内的子字体索引。

### 5.4 `FontRequest` 解析链与合成粗体/斜体回退

控件通过 `theme::FontRequest` 描述字体需求：

```cpp
struct FontRequest {
    std::optional<resource::ResourceKey> family; // 为空表示沿用默认族或 StyleContext 继承
    int weight = 400;                            // CSS 字重（100..900，常规 400，粗体 700）
    FontSlant slant = FontSlant::normal;         // normal / italic / oblique
};
```

**解析顺序**：

1. 请求的 `family`（及其声明的 `fallbacks`）
2. 注册表的默认字体族（`default_family`）
3. 默认回退链（`default_fallbacks`，末尾含 `families/default-ui`）

未知族名或单个字面加载失败会自动沿着回退链继续查找，只有整条链都无法提供可用字面时才返回错误。

**合成粗体与斜体回退（`text::FontSynthesis`）**：

当目标字体族只提供单字重或直立字面（例如内置字体族或仅打包 Regular 的中文/图标字体）时，`synthetic_font_style()` 会自动计算合成样式，使加粗与斜体依然具备视觉区分度：

- **真实字面永远优先**：只要字体族内匹配到的字面已经满足请求的 `weight` 或 `slant`，就不启用合成。
- **合成粗体**：当 `request.weight >= 500` 且匹配到的最接近字面 `face_weight < request.weight` 时启用；加粗强度按 `(request.weight - face_weight) / 300` 在 `[0.012em, 0.042em]` 之间按比例缩放，使 Medium（500）、Semibold（600）、Bold（700+）呈现层次差异；且排版 advance 与光栅化轮廓同步加粗，避免字间重叠。不支持将更粗的真实字面「变细」。
- **合成斜体**：当 `request.slant != FontSlant::normal` 且匹配字面为 `FontSlant::normal` 时，应用约 `12°` 水平错切（对应 FreeType `FT_GlyphSlot_Oblique` 约定）。

---

## 6. 文本排版协议与缓存

相关头文件：`nandina/text/text_layout.hpp`、`nandina/text/font_loader.hpp`、`nandina/widget/label.hpp`、`nandina/widget/primitives/text.hpp`。

### 6.1 `TextWrap`、`TextOverflow` 与 `max_lines` 正交模型

文本换行与溢出截断是两个**正交**维度，不再混在单一枚举里：

| `TextWrap` | `TextOverflow` | `max_lines` | 行为 |
| --- | --- | --- | --- |
| `TextWrap::no_wrap` | `TextOverflow::ellipsis`（默认） | 被忽略 | 始终单行；超出可用宽度时在行尾插入省略号 `…` |
| `TextWrap::no_wrap` | `TextOverflow::clip` | 被忽略 | 始终单行；超出可用宽度时按边界硬裁剪 |
| `TextWrap::wrap` | `TextOverflow::ellipsis` | `0`（无限） | 在有限 `max_width` 下自动软换行，行数不限 |
| `TextWrap::wrap` | `TextOverflow::ellipsis` | `N > 0` | 最多排版 `N` 行；第 `N` 行若仍有剩余文本，在行尾插入省略号 `…` |
| `TextWrap::wrap` | `TextOverflow::clip` | `N > 0` | 最多排版 `N` 行；超出部分直接裁剪，不加省略号 |

> 注意：`TextWrap::wrap` 只有在父容器给出有限 `max_width` 时才会折行；若父容器提供无限水平约束（例如水平滚动容器内部），单段文本仍会按自然宽度展开。

### 6.2 `TextStyle` 核心字段速查

| 字段 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `color` | `foundation::NanColor` | 白色 | 文本前景色；在 `Label` 中通常由主题 `ColorToken` 驱动 |
| `font_size` | `float` | `16.0F` | 逻辑像素字号 |
| `line_height` | `float` | `0.0F` | 行高倍率（`font_size` 的倍数）；`0` 表示沿用字体度量（无度量时回退 `1.2×`），正值覆盖默认行高 |
| `font` | `theme::FontRequest` | 默认族、`400`、`normal` | 字体族、字重与斜体请求 |
| `wrap` | `TextWrap` | `TextWrap::no_wrap` | 是否允许软换行 |
| `overflow` | `TextOverflow` | `TextOverflow::ellipsis` | 溢出截断方式（`clip` / `ellipsis`） |
| `max_lines` | `int` | `0` | 最大行数；`0` 表示不限制，仅在 `wrap == TextWrap::wrap` 时生效 |
| `align` | `theme::TextAlign` | `TextAlign::start` | 行内水平对齐（`start` / `center` / `end`）；盒宽小于行宽时贴左不推出边界 |
| `vertical_align` | `TextVerticalAlign` | `TextVerticalAlign::top` | 文本块在盒子内的垂直放置（`top` / `center` / `bottom`），不影响整形 |

控件侧（如 `widget::Label`）还支持正交字段覆盖与单次清除：`set_font_family` / `set_font_weight` / `set_font_slant` 彼此独立，调用 `clear_font_family()` 仅撤销字体族覆盖并恢复 `StyleContext` 继承，调用 `clear_style_overrides()` 一次性清除所有实例级显式样式覆盖而保留 `wrap`/`overflow`/`max_lines`/`align`。

```cpp
auto summary = nandina::widget::Label::create(graph, "一段可能很长的多行项目摘要……");
summary->set_font_family(nandina::resource::ResourceKey("families/brand-sans"));
summary->set_font_weight(500);
summary->set_wrap(nandina::theme::TextWrap::wrap);
summary->set_overflow(nandina::theme::TextOverflow::ellipsis);
summary->set_max_lines(2);
```

### 6.3 FreeType + HarfBuzz + FriBidi 排版管线与缓存

NandinaUI 的生产文本后端集成三套成熟引擎：

- **FreeType**：解析 TTF/OTF/TTC 字体文件、提供度量与字形光栅化（按物理 DPI 缩放率渲染至 `GlyphAtlas`）。
- **HarfBuzz**：执行 OpenType 连字、字距微调（kerning）、组合变音符号与多脚本整形，并按字素簇（grapheme cluster）构建 `TextCaretStop` 映射，支撑精确的光标定位（`caret_for_point` / `caret_for_source` / `caret_for_x`）。
- **FriBidi**：处理阿拉伯语、希伯来语等 RTL 与双向混排文本的视觉重排，并在每行输出 `TextLayoutLine::right_to_left` 标记；对于纯 LTR 文本自动走快速路径跳过 FriBidi，减少常规界面文本的整形开销。

为了保证拖拽缩放窗口与高频列表滚动时的流畅度，文本子系统提供三层缓存协同：

1. **字面缓存（`FontLoader`）**：以 `(ResourceScopeIdentity, face_index)` 为键缓存 `FreeTypeFontFace`（默认 `FontLoaderLimits::max_entries = 64`）；支持定向 `invalidate(resolved)` 与广域 `invalidate_wide(id)`，淘汰仅移除索引，不销毁仍被文本持有引用的字面。直接传入未挂载的 `ResourceHandle` 会绕过共享缓存。
2. **字形图集缓存（`GlyphAtlas`）**：光栅化后的字形位图按物理像素网格缓存复用；绘制右侧裁剪时会加上 `glyph_overhang_allowance(font_size)`（`max(2.0f, font_size * 0.08f)`），防止全宽 CJK 与斜体末端墨迹被裁掉。
3. **宽度稳定区间缓存**：`TextLayoutResult` 为纯 LTR 自动换行段落认证词断行区间 `[wrap_width_floor, wrap_width_ceiling)`（`has_wrap_width_range()`）。只要新布局约束的 `max_width` 仍落在该区间内且样式未变，`Text` 控件会直接复用既有排版结果而跳过 HarfBuzz 重整形；对 `no_wrap` 文本亦跳过无关的 `min_width` / `min_height` / `max_height` 变化。

---

## 7. `TextureCache` 与图像加载管线

相关头文件：`nandina/render/texture_cache.hpp`、`nandina/render/image_decoder.hpp`、`nandina/render/render_device.hpp`、`nandina/widget/image.hpp`。

每个窗口拥有一个 `render::TextureCache` 实例，并在场景树挂载时通过 `NanSceneTree::set_texture_cache()` 注入所有 `widget::Image` 节点，实现跨组件、跨页面的纹理去重与有界显存驻留。

### 7.1 同步加载与 CPU 预处理

`TextureCache` 提供三个同步加载入口，均返回 RAII 共享纹理句柄 `std::shared_ptr<CachedTexture>`（引用归零时自动调用 `IRenderDevice::destroy_texture()` 释放显存）：

- `load_resolved(const resource::ResolvedResource&, const ImageLoadOptions& = {})`：加载已解析资源。缓存键为 `scope_identity(resolved) + options`；**若 `is_snapshot(resolved.consistency)` 为 `false`（如 `DirectoryBackend` 或 SQLite 外置文件），本次加载不会查表也不会写入缓存**。
- `load_file(std::string_view path, const ImageLoadOptions& = {})`：按文件路径加载（支持 `.png` / `.jpg` / `.jpeg` / `.bmp` / `.gif` / `.tga`）。
- `load_memory(std::string_view cache_key, std::span<const std::uint8_t> bytes, std::string_view media_type, const ImageLoadOptions& = {})`：按显式缓存键加载内存字节。

**CPU 预处理（`ImageLoadOptions`）**：

```cpp
struct ImageLoadOptions {
    std::optional<NanRect> crop = std::nullopt;   // 1. 先按像素坐标裁剪
    std::optional<NanSize> resize = std::nullopt; // 2. 再缩放到目标像素尺寸
    std::optional<NanColor> tint = std::nullopt;  // 3. 最后叠加着色
};
```

默认的后端无关 CPU 解码器基于 `stb_image` + `stb_image_resize2`（支持 PNG/JPEG/BMP/GIF/TGA），输出紧凑 RGBA8 缓冲。如需接入 AVIF/WebP/SVG 等自定义格式，可实现 `render::IImageDecoder` 并在启动阶段调用 `app.set_image_decoder(decoder)` 替换。

### 7.2 两阶段异步加载流水线

当 `TextureCache` 配置了 `TextureCacheAsyncServices`（窗口宿主默认接通应用级 `image_decoder()`、`background_executor()` 与 `dispatcher()`）时，可使用 `load_resource_async()`（加载 `res://` 资源）或 `load_memory_async()`（加载已持有的内存字节）。

以 `load_resource_async(resources, key, options, completion, priority)` 为例，完整两阶段流水线如下：

```text
UI 线程                          后台工作线程（BackgroundExecutor）
   |                                        |
   |-- 1. 按 (domain, key, options) 去重 --->|
   |      若已有在途请求则合并回调并取高优     |
   |                                        |-- 2. 阶段一：校验 domain 未过期
   |                                        |      调用 resources.require(key)
   |<-- post_ui(ResolvedResource) ----------|      校验 media_type 为 image/*
   |                                        |
   |-- 3. 拼出完整 scope_identity 缓存键      |
   |      若为快照且缓存命中 -> 直接回调结束!  |
   |      否则按并发/字节预算排队提交 -------->|
   |                                        |-- 4. 阶段二：CPU 解码 + 预处理
   |                                        |      (crop/resize/tint，失败自动重试)
   |<-- post_ui(DecodedImage RGBA8) --------|
   |                                        |
   |-- 5. 写入 ready_uploads_ 队列           |
   |      在 begin_frame() 按每帧上传预算     |
   |      调用 device.create_rgba_texture() |
   |      快照入索引与 LRU -> 触发所有回调    |
```

异步调度预算配置（`TextureCacheAsyncServices`）：

| 字段 | 默认值 | 含义 |
| --- | --- | --- |
| `max_concurrent_decodes` | `2` | 后台并发解析/解码任务上限 |
| `max_inflight_encoded_bytes` | `64 MiB` | 在途待解码编码字节预算，防止大批量大图同时积压内存 |
| `max_ready_upload_bytes` | `64 MiB` | 已解码待上传 RGBA8 缓冲上限，达到后暂停提交新解码任务 |
| `max_load_attempts` | `2` | 后台资源读取或解码失败时的最大尝试次数 |
| `max_uploads_per_frame` | `0`（不限） | 每帧最多执行的纹理上传数；设为正整数可把大量图片上传平滑分摊到多帧，配合 `has_pending_uploads()` 保持按需重绘唤醒 |

- **优先级调度**：`priority` 数值越小越先提交解码（默认 `0` 表示当前可见区域图片），同一资源被多处请求时会合并回调并提升为其中最小（最高）优先级。
- **生命周期安全**：所有回传 UI 线程的回调都携带 `alive_` 原子守卫与 `generation_` 代次号；若 `TextureCache` 已销毁或调用过 `clear()`，过期的后台结果会被安全丢弃，不会触发悬空访问。

### 7.3 LRU 容量控制与过期域清扫

`TextureCache` 内部维护「弱引用索引表（`index_`）」与「强引用 LRU 保留链表（`retained_`）」两层结构：

- **默认容量上限（`TextureCacheLimits`）**：`max_retained_entries = 64`，`max_retained_bytes = 128 MiB`（按 `width × height × 4` 估算 RGBA 显存占用）。
- **淘汰语义**：当保留条目数或总字节数超限时，从 LRU 尾部逐出条目。逐出只释放缓存自身的强引用——**只要某个仍在屏幕上的 `widget::Image` 持有 `std::shared_ptr<CachedTexture>`，该纹理就不会被销毁，且仍可通过弱引用索引表命中复用**。
- **定向失效与过期域清扫**：
  - `invalidate(const resource::ResolvedResource& reference)`：精确移除该作用域的索引与保留关联，不破坏调用方已持有的纹理。
  - `sweep_expired()`：清除已销毁的纹理弱引用以及所属 `ResourceDomainToken` 已过期的资源条目。`begin_frame()` 与每次 LRU `trim()` 都会自动执行，无需手工维护，且不会回调已销毁的 `ResourceManager`。
  - `clear()`：递增内部代次、清空排队任务与全部保留条目。

### 7.4 在 `widget::Image` 中使用声明式 DSL、同步/异步与视口预取

在声明式构建器中，`ui.make<widget::Image>()` 直接支持 `.source()`（固定字符串或响应式信号）、`.image_scale()`、`.alignment()`、`.tint()`、`.placeholder_color()` 与 `.load_mode()`，并由构建上下文自动注入 `ResourceManager`：

```cpp
#include <nandina/widget/controls.hpp>

auto cover = ui.make<widget::Image>()
    .source("res://images/hero.png") // 也支持传入 Signal<std::string> / Computed<std::string>
    .image_scale(nandina::widget::ImageScale::cover)
    .load_mode(nandina::widget::ImageLoadMode::asynchronous)
    .configure([](nandina::widget::Image& img) {
        img.set_cover_anchor(
            nandina::scene::PercentLength {50.0F},
            nandina::scene::PercentLength {30.0F}
        );
        img.set_load_options(nandina::render::ImageLoadOptions {
            .resize = nandina::foundation::NanSize {640.0F, 360.0F},
        });
        // 配合长列表/滚动视口：仅当图片进入当前裁剪视口外扩 240px 范围内才触发异步加载
        img.set_prefetch_distance(240.0F);
    });
```

- `ImageLoadMode::automatic`（默认）：当窗口纹理缓存启用异步服务时优先异步加载，否则回退同步加载。
- 需要首帧立即可见（如启动画面、离屏截图或导出）时，显式设为 `ImageLoadMode::synchronous`。

---

## 8. 相关文档

- [参考手册总览](README.md)
- [构建与工程接入](build_and_integration.md)
- [窗口与应用生命周期](application_and_window.md)
- [主题、设计系统与样式覆盖](theme_and_styling.md)
- [输入、焦点、IME 与无障碍语义](input_focus_and_accessibility.md)
- [Image 组件手册](../components/image.md)
- [Label 组件手册](../components/label.md)
- [主题、字体与资源入门](../getting_started/8_theme_and_resources.md)
- [场景实战指南](../guide/README.md)
