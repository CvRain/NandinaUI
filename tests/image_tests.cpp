#include "theme_test_support.hpp"
//
// Image (texture) node tests — Stage 1 of the texture subsystem.
//

#include <nandina/foundation/geometry.hpp>
#include <nandina/foundation/nandina_color.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/render/texture_cache.hpp>
#include <nandina/resource/backends/directory_backend.hpp>
#include <nandina/resource/backends/memory_backend.hpp>
#include <nandina/resource/resource_manager.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/controls.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    [[nodiscard]] auto resource_id(std::string_view value) -> resource::ResourceId {
        return *resource::ResourceId::parse(value);
    }

    struct TempDirectory {
        std::filesystem::path path = std::filesystem::temp_directory_path()
            / ("nandina-image-cache-" + resource::ResourceId::random().to_string());
        TempDirectory() {
            std::filesystem::create_directories(path);
        }
        ~TempDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    };

    /// 记录纹理调用，验证 load / size / draw_texture_region 的调用序与参数。
    class TextureRecordingDevice final: public render::IRenderDevice {
    public:
        struct Region {
            foundation::NanRect source;
            foundation::NanRect destination;
            foundation::NanColor tint;
        };

        std::vector<std::string> loaded;
        int memory_loads = 0;
        std::vector<std::uint8_t> loaded_bytes;
        std::string loaded_media_type;
        int draw_regions = 0;
        int drawn_rects = 0;
        int rgba_uploads = 0;
        std::vector<render::TextureHandle> destroyed;
        std::vector<Region> regions;
        bool fail_loads = false;
        /// 设为 false 模拟「后端不能直载图片」（如 SDL 设备）。
        bool image_loading_supported = true;
        /// 模拟「后端支持 RGBA 上传」（SDL 设备为 true）。
        bool rgba_upload_supported = false;
        foundation::NanSize size_to_return {64.0F, 32.0F};
        render::ImageLoadOptions last_options {};

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {
            ++drawn_rects;
        }
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}

        [[nodiscard]] auto supports_direct_image_loading() const -> bool override {
            return image_loading_supported;
        }

        [[nodiscard]] auto supports_rgba_texture_upload() const -> bool override {
            return rgba_upload_supported;
        }

        [[nodiscard]] auto
        load_texture_from_file(std::string_view path, const render::ImageLoadOptions& options)
            -> render::TextureHandle override {
            if (fail_loads) {
                return {};
            }
            loaded.emplace_back(path);
            last_options = options;
            return render::TextureHandle {.value = loaded.size()};
        }

        [[nodiscard]] auto texture_size(render::TextureHandle) -> foundation::NanSize override {
            return size_to_return;
        }

        [[nodiscard]] auto load_texture_from_memory(
            std::span<const std::uint8_t> bytes,
            std::string_view media_type,
            const render::ImageLoadOptions& options
        ) -> render::TextureHandle override {
            if (fail_loads) {
                return {};
            }
            ++memory_loads;
            loaded_bytes.assign(bytes.begin(), bytes.end());
            loaded_media_type = media_type;
            last_options = options;
            return render::TextureHandle {.value = static_cast<std::uint64_t>(memory_loads + 100)};
        }

        void draw_texture_region(
            render::TextureHandle,
            const foundation::NanRect& source,
            const foundation::NanRect& destination,
            const foundation::NanColor& tint
        ) override {
            ++draw_regions;
            regions.push_back(Region {source, destination, tint});
        }

        void destroy_texture(const render::TextureHandle texture) override {
            destroyed.push_back(texture);
        }

        [[nodiscard]] auto create_rgba_texture(int, int, std::span<const std::uint8_t>)
            -> render::TextureHandle override {
            ++rgba_uploads;
            return render::TextureHandle {.value = static_cast<std::uint64_t>(200 + rgba_uploads)};
        }
    };

    class RecordingDecoder final: public render::IImageDecoder {
    public:
        int calls = 0;
        std::vector<std::uint8_t> decoded_bytes;

        [[nodiscard]] auto decode_memory(
            std::span<const std::uint8_t> bytes,
            std::string_view,
            const render::ImageLoadOptions&
        ) -> render::DecodedImage override {
            ++calls;
            if (!bytes.empty()) {
                decoded_bytes.push_back(bytes[0]);
            }
            return render::DecodedImage {
                .width = 2,
                .height = 1,
                .rgba = std::vector<std::uint8_t>(8, 255),
            };
        }
    };

    /// 前 N 次失败、之后成功的解码器，用于验证失败重试。
    class FlakyDecoder final: public render::IImageDecoder {
    public:
        explicit FlakyDecoder(int failures_before_success): failures_(failures_before_success) {}

        [[nodiscard]] auto decode_memory(
            std::span<const std::uint8_t>,
            std::string_view,
            const render::ImageLoadOptions&
        ) -> render::DecodedImage override {
            ++calls;
            if (calls <= failures_) {
                return render::DecodedImage {};
            }
            return render::DecodedImage {
                .width = 2,
                .height = 1,
                .rgba = std::vector<std::uint8_t>(8, 255),
            };
        }

        int calls = 0;

    private:
        int failures_ = 0;
    };

    class ManualTaskQueue {
    public:
        [[nodiscard]] auto submit(std::move_only_function<void()> task) -> bool {
            tasks.push_back(std::move(task));
            return true;
        }

        void drain() {
            while (!tasks.empty()) {
                auto task = std::move(tasks.front());
                tasks.pop_front();
                task();
            }
        }

        std::deque<std::move_only_function<void()>> tasks;
    };

    /// 包装 MemoryBackend 并记录按 key 的 find 次数，用于证明资源读取发生在后台。
    class RecordingBackend final: public resource::IResourceBackend {
    public:
        explicit RecordingBackend(std::string name):
            inner_(std::make_shared<resource::MemoryBackend>(std::move(name))) {}

        [[nodiscard]] auto name() const noexcept -> std::string_view override {
            return inner_->name();
        }
        [[nodiscard]] auto find(const resource::ResourceKey& key) const
            -> resource::ResourceSnapshotLookup override {
            ++key_finds;
            return inner_->find(key);
        }
        [[nodiscard]] auto find(resource::ResourceId id) const
            -> resource::ResourceSnapshotLookup override {
            return inner_->find(id);
        }
        [[nodiscard]] auto insert(
            resource::ResourceId id,
            resource::ResourceKey key,
            std::string media_type,
            std::vector<std::uint8_t> bytes
        ) {
            return inner_->insert(id, std::move(key), std::move(media_type), std::move(bytes));
        }

        mutable int key_finds = 0;

    private:
        std::shared_ptr<resource::MemoryBackend> inner_;
    };
} // namespace

TEST_CASE("image loads its source on first draw and draws the region", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    tree.set_root(image);
    REQUIRE(tree.layout_root(foundation::NanSize(200.0F, 100.0F)) >= 1);

    tree.draw(dev);

    REQUIRE(dev.loaded.size() == 1);
    REQUIRE(dev.loaded[0] == "hero.png");
    REQUIRE(dev.draw_regions == 1);
    // 源为自然尺寸，目标为节点世界矩形。
    REQUIRE(dev.regions[0].source.get_width() == Catch::Approx(64.0F));
    REQUIRE(dev.regions[0].source.get_height() == Catch::Approx(32.0F));
    REQUIRE(dev.regions[0].destination.get_width() == Catch::Approx(200.0F));
    REQUIRE(dev.regions[0].destination.get_height() == Catch::Approx(100.0F));
    REQUIRE(image->natural_size().get_width() == Catch::Approx(64.0F));
}

TEST_CASE("image loads its source exactly once across draws", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(200.0F, 100.0F));

    tree.draw(dev);
    tree.draw(dev);

    REQUIRE(dev.loaded.size() == 1);
    REQUIRE(dev.draw_regions == 2);
}

TEST_CASE("image skips drawing when the texture fails to load", "[image]") {
    TextureRecordingDevice dev;
    dev.fail_loads = true;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("missing.png");
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(200.0F, 100.0F));

    tree.draw(dev);

    REQUIRE(dev.loaded.empty());
    REQUIRE(dev.draw_regions == 0);
}

TEST_CASE("image multiplies tint alpha by inherited opacity", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    image->set_local_opacity(0.5F);
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(200.0F, 100.0F));

    tree.draw(dev);

    REQUIRE(dev.draw_regions == 1);
    REQUIRE(dev.regions[0].tint.alpha() == Catch::Approx(0.5F));
}

TEST_CASE("image honors source_rect crop", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    image->set_source_rect(foundation::NanRect::from_xywh(8.0F, 4.0F, 16.0F, 8.0F));
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(200.0F, 100.0F));

    tree.draw(dev);

    REQUIRE(dev.draw_regions == 1);
    REQUIRE(dev.regions[0].source.get_left() == Catch::Approx(8.0F));
    REQUIRE(dev.regions[0].source.get_top() == Catch::Approx(4.0F));
    REQUIRE(dev.regions[0].source.get_width() == Catch::Approx(16.0F));
    REQUIRE(dev.regions[0].source.get_height() == Catch::Approx(8.0F));
}

TEST_CASE("image contain letterboxes and centers by default", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    image->set_scale_mode(widget::ImageScale::contain);
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100.0F, 100.0F));

    tree.draw(dev);

    REQUIRE(dev.draw_regions == 1);
    // 64:32 的自然尺寸放入 100x100：等比缩到宽 100、高 50，垂直居中。
    REQUIRE(dev.regions[0].destination.get_width() == Catch::Approx(100.0F));
    REQUIRE(dev.regions[0].destination.get_height() == Catch::Approx(50.0F));
    REQUIRE(dev.regions[0].destination.get_top() == Catch::Approx(25.0F));
    REQUIRE(dev.regions[0].source.get_width() == Catch::Approx(64.0F));
}

TEST_CASE("image contain alignment start and end anchor the box", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    image->set_scale_mode(widget::ImageScale::contain);
    image->set_alignment(widget::ImageAlignment::start);
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100.0F, 100.0F));

    tree.draw(dev);
    image->set_alignment(widget::ImageAlignment::end);
    tree.draw(dev);

    REQUIRE(dev.regions[0].destination.get_top() == Catch::Approx(0.0F));
    REQUIRE(dev.regions[0].destination.get_left() == Catch::Approx(0.0F));
    REQUIRE(dev.regions[1].destination.get_bottom() == Catch::Approx(100.0F));
    REQUIRE(dev.regions[1].destination.get_right() == Catch::Approx(100.0F));
}

TEST_CASE("image cover crops the source to the destination aspect", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    image->set_scale_mode(widget::ImageScale::cover);
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100.0F, 100.0F));

    tree.draw(dev);

    REQUIRE(dev.draw_regions == 1);
    // 64:32 → 100x100 的 cover：裁宽度到 32，水平居中（left=16）。
    REQUIRE(dev.regions[0].source.get_width() == Catch::Approx(32.0F));
    REQUIRE(dev.regions[0].source.get_height() == Catch::Approx(32.0F));
    REQUIRE(dev.regions[0].source.get_left() == Catch::Approx(16.0F));
    REQUIRE(dev.regions[0].destination.get_width() == Catch::Approx(100.0F));
    REQUIRE(dev.regions[0].destination.get_height() == Catch::Approx(100.0F));
}

TEST_CASE("image passes load options to the device", "[image]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    image->set_load_options(
        render::ImageLoadOptions {
            .resize = foundation::NanSize(32.0F, 32.0F),
            .tint = foundation::NanColor::from_hex(0xFF0000),
        }
    );
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(200.0F, 100.0F));

    tree.draw(dev);

    REQUIRE(dev.last_options.resize.has_value());
    REQUIRE(dev.last_options.resize->get_width() == Catch::Approx(32.0F));
    REQUIRE(dev.last_options.resize->get_height() == Catch::Approx(32.0F));
    REQUIRE(dev.last_options.tint.has_value());
}

TEST_CASE(
    "image loads res URI bytes through the resource manager exactly once",
    "[image][resource]"
) {
    auto backend = std::make_shared<resource::MemoryBackend>("images");
    const std::vector<std::uint8_t> png_bytes {0x89, 0x50, 0x4E, 0x47};
    REQUIRE(backend
                ->insert(
                    resource::ResourceId::random(),
                    resource::ResourceKey("assets/hero.png"),
                    "image/png",
                    png_bytes
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);

    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("res://assets/hero.png");
    image->set_resource_manager(&resources);
    image->set_load_options(
        render::ImageLoadOptions {
            .resize = foundation::NanSize(24.0F, 12.0F),
        }
    );
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(200.0F, 100.0F));

    tree.draw(dev);
    tree.draw(dev);

    REQUIRE(dev.memory_loads == 1);
    REQUIRE(dev.loaded.empty());
    REQUIRE(dev.loaded_bytes == png_bytes);
    REQUIRE(dev.loaded_media_type == "image/png");
    REQUIRE(dev.last_options.resize.has_value());
    REQUIRE(dev.draw_regions == 2);
}

TEST_CASE("image res URI failures are safe and are not retried", "[image][resource]") {
    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("res://missing.png");
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100.0F, 100.0F));

    tree.draw(dev);
    tree.draw(dev);

    REQUIRE(dev.memory_loads == 0);
    REQUIRE(dev.loaded.empty());
    REQUIRE(dev.draw_regions == 0);

    auto backend = std::make_shared<resource::MemoryBackend>("documents");
    REQUIRE(backend
                ->insert(
                    resource::ResourceId::random(),
                    resource::ResourceKey("readme.txt"),
                    "text/plain",
                    std::vector<std::uint8_t> {'n', 'o'}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);
    image->set_resource_manager(&resources);
    image->set_source("res://still-missing.png");

    tree.draw(dev);
    tree.draw(dev);

    REQUIRE(dev.memory_loads == 0);
    REQUIRE(dev.draw_regions == 0);

    image->set_source("res://readme.txt");

    tree.draw(dev);
    tree.draw(dev);

    REQUIRE(dev.memory_loads == 0);
    REQUIRE(dev.draw_regions == 0);
}

TEST_CASE("image switches between packaged resources and file paths", "[image][resource]") {
    auto backend = std::make_shared<resource::MemoryBackend>("images");
    REQUIRE(backend
                ->insert(
                    resource::ResourceId::random(),
                    resource::ResourceKey("logo.png"),
                    "image/png",
                    std::vector<std::uint8_t> {1, 2, 3}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);

    TextureRecordingDevice dev;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("res://logo.png");
    image->set_resource_manager(&resources);
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100.0F, 100.0F));

    tree.draw(dev);
    image->set_source("logo-from-disk.png");
    tree.draw(dev);
    image->set_source("res://logo.png");
    tree.draw(dev);

    REQUIRE(dev.memory_loads == 2);
    REQUIRE(dev.loaded == std::vector<std::string> {"logo-from-disk.png"});
    REQUIRE(dev.draw_regions == 3);
    REQUIRE(dev.destroyed.size() == 2);
}

TEST_CASE("window texture cache reuses a packaged image across node lifetimes", "[image][cache]") {
    auto backend = std::make_shared<resource::MemoryBackend>("images");
    REQUIRE(backend
                ->insert(
                    resource_id("00112233-4455-4677-8899-aabbccddeeff"),
                    resource::ResourceKey("logo.png"),
                    "image/png",
                    std::vector<std::uint8_t> {1, 2, 3}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);

    TextureRecordingDevice dev;
    render::TextureCache cache(dev);
    scene::NanSceneTree tree;
    tree.set_texture_cache(cache);

    auto first = widget::Image::create("res://logo.png");
    first->set_resource_manager(&resources);
    tree.set_root(first);
    tree.draw(dev);
    tree.set_root(nullptr);
    first.reset();

    auto second = widget::Image::create("res://logo.png");
    second->set_resource_manager(&resources);
    tree.set_root(second);
    tree.draw(dev);

    REQUIRE(dev.memory_loads == 1);
    REQUIRE(dev.draw_regions == 2);
    REQUIRE(dev.destroyed.empty());
    REQUIRE(cache.retained_entries() == 1);
}

TEST_CASE(
    "packaged image cache identity follows mount and publish generation",
    "[image][resource][cache]"
) {
    const auto shared_id = resource_id("10213243-5465-4768-899a-abbccddeeff1");
    const auto key = resource::ResourceKey("logo.png");
    auto first_backend = std::make_shared<resource::MemoryBackend>("first");
    REQUIRE(first_backend->insert(shared_id, key, "image/png", {1}).has_value());
    resource::ResourceManager resources;
    const auto first_mount = resources.mount(first_backend);

    TextureRecordingDevice device;
    render::TextureCache cache(device);
    scene::NanSceneTree tree;
    tree.set_texture_cache(cache);
    const auto draw = [&] {
        auto image = widget::Image::create("res://logo.png");
        image->set_resource_manager(&resources);
        tree.set_root(image);
        tree.draw(device);
    };

    draw();
    REQUIRE(device.memory_loads == 1);
    // 同一作用域、同一代次的再次绘制必须命中缓存，不能重复解码/上传。
    draw();
    REQUIRE(device.memory_loads == 1);

    // 同一挂载、同一 ID 的新发布不能命中上一代纹理。
    REQUIRE(first_backend->insert(shared_id, key, "image/png", {2}, resource::InsertMode::replace)
                .has_value());
    draw();
    REQUIRE(device.memory_loads == 2);

    // 跨挂载复用同一 ID 也必须使用新挂载的身份。
    REQUIRE(resources.unmount(first_mount));
    auto second_backend = std::make_shared<resource::MemoryBackend>("second");
    REQUIRE(second_backend->insert(shared_id, key, "image/png", {3}).has_value());
    (void)resources.mount(second_backend);
    draw();
    REQUIRE(device.memory_loads == 3);
}

TEST_CASE(
    "non-snapshot directory images are not reused after external rewrites",
    "[image][resource][cache]"
) {
    TempDirectory temp;
    const auto file = temp.path / "logo.bin";
    {
        std::ofstream output(file, std::ios::binary);
        output.write("\x01", 1);
    }
    const auto image_id = resource_id("11213243-5465-4768-899a-abbccddeeff1");
    auto backend = resource::DirectoryBackend::open({
        .root = temp.path,
        .resources = {{
            .id = image_id,
            .key = resource::ResourceKey("logo.png"),
            .relative_path = "logo.bin",
            .media_type = "image/png",
        }},
    });
    REQUIRE(backend.has_value());
    resource::ResourceManager resources;
    (void)resources.mount(*backend);

    TextureRecordingDevice device;
    render::TextureCache cache(device);
    scene::NanSceneTree tree;
    tree.set_texture_cache(cache);
    const auto draw = [&] {
        auto image = widget::Image::create("res://logo.png");
        image->set_resource_manager(&resources);
        tree.set_root(image);
        tree.draw(device);
    };

    draw();
    REQUIRE(device.memory_loads == 1);

    // 目录后端没有发布入口；外部改写后不能把同代次的旧纹理当作快照复用。
    {
        std::ofstream output(file, std::ios::binary | std::ios::trunc);
        output.write("\x02", 1);
    }
    draw();
    REQUIRE(device.memory_loads == 2);
}

TEST_CASE(
    "async packaged image cache identity follows mount and generation",
    "[image][resource][cache][async]"
) {
    const auto first_id = resource_id("12213243-5465-4768-899a-abbccddeeff1");
    const auto second_id = resource_id("13213243-5465-4768-899a-abbccddeeff1");
    const auto key = resource::ResourceKey("hero.png");
    auto first_backend = std::make_shared<resource::MemoryBackend>("first");
    REQUIRE(first_backend->insert(first_id, key, "image/png", {1}).has_value());
    resource::ResourceManager resources;
    const auto first_mount = resources.mount(first_backend);

    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );
    scene::NanSceneTree tree;
    tree.set_texture_cache(cache);
    const auto draw = [&] {
        auto image = widget::Image::create("res://hero.png");
        image->set_resource_manager(&resources);
        image->set_size(foundation::NanSize(100.0F, 50.0F));
        image->set_load_mode(widget::ImageLoadMode::asynchronous);
        image->set_placeholder_color(foundation::NanColor::from_hex(0x808080));
        tree.set_root(image);
        (void)tree.layout_root(foundation::NanSize(100.0F, 50.0F));
        tree.draw(device);
        for (int round = 0; round < 2; ++round) {
            background.drain();
            ui.drain();
        }
    };

    draw();
    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 1);

    // 旧代次不能被文本 key 的同名缓存命中。
    REQUIRE(first_backend->insert(first_id, key, "image/png", {2}, resource::InsertMode::replace)
                .has_value());
    draw();
    REQUIRE(decoder->calls == 2);
    REQUIRE(device.rgba_uploads == 2);

    // 跨挂载同 key、不同 ID 也要重新解析。
    REQUIRE(resources.unmount(first_mount));
    auto second_backend = std::make_shared<resource::MemoryBackend>("second");
    REQUIRE(second_backend->insert(second_id, key, "image/png", {3}).has_value());
    (void)resources.mount(second_backend);
    draw();
    REQUIRE(decoder->calls == 3);
    REQUIRE(device.rgba_uploads == 3);
}

TEST_CASE(
    "async packaged image shows a placeholder before UI-thread upload",
    "[image][cache][async]"
) {
    auto backend = std::make_shared<resource::MemoryBackend>("images");
    REQUIRE(backend
                ->insert(
                    resource_id("10213243-5465-4768-899a-abbccddeeff0"),
                    resource::ResourceKey("hero.png"),
                    "image/png",
                    std::vector<std::uint8_t> {1, 2, 3}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);

    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );
    scene::NanSceneTree tree;
    tree.set_texture_cache(cache);
    auto image = widget::Image::create("res://hero.png");
    image->set_resource_manager(&resources);
    image->set_size(foundation::NanSize(100.0F, 50.0F));
    image->set_load_mode(widget::ImageLoadMode::asynchronous);
    image->set_placeholder_color(foundation::NanColor::from_hex(0x808080));
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100.0F, 50.0F));

    tree.draw(device);
    REQUIRE(image->load_state() == widget::ImageLoadState::loading);
    REQUIRE(device.drawn_rects == 1);
    REQUIRE(device.draw_regions == 0);
    REQUIRE(device.rgba_uploads == 0);
    REQUIRE(decoder->calls == 0);

    background.drain();
    REQUIRE(decoder->calls == 0);
    REQUIRE(ui.tasks.size() == 1);

    // 解析完成后的 UI 检查未命中缓存，才提交后台解码。
    ui.drain();
    REQUIRE(decoder->calls == 0);
    REQUIRE(background.tasks.size() == 1);

    background.drain();
    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 0);
    REQUIRE(ui.tasks.size() == 1);

    ui.drain();
    REQUIRE(image->load_state() == widget::ImageLoadState::ready);
    REQUIRE(device.rgba_uploads == 1);
    REQUIRE(image->natural_size() == foundation::NanSize(2.0F, 1.0F));

    tree.draw(device);
    REQUIRE(device.drawn_rects == 1);
    REQUIRE(device.draw_regions == 1);
}

TEST_CASE(
    "async resource load reads and decodes on the background worker",
    "[image][cache][async]"
) {
    auto backend = std::make_shared<RecordingBackend>("images");
    REQUIRE(backend
                ->insert(
                    resource_id("10213243-5465-4768-899a-abbccddeeff0"),
                    resource::ResourceKey("hero.png"),
                    "image/png",
                    std::vector<std::uint8_t> {1, 2, 3}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);

    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );
    scene::NanSceneTree tree;
    tree.set_texture_cache(cache);
    auto image = widget::Image::create("res://hero.png");
    image->set_resource_manager(&resources);
    image->set_size(foundation::NanSize(100.0F, 50.0F));
    image->set_load_mode(widget::ImageLoadMode::asynchronous);
    image->set_placeholder_color(foundation::NanColor::from_hex(0x808080));
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100.0F, 50.0F));

    tree.draw(device);
    // C5.5：UI 线程只显示占位，既不读资源也不解码。
    REQUIRE(image->load_state() == widget::ImageLoadState::loading);
    REQUIRE(backend->key_finds == 0);
    REQUIRE(decoder->calls == 0);
    REQUIRE(device.rgba_uploads == 0);

    background.drain();
    // 第一阶段只在后台解析作用域，解码尚未开始。
    REQUIRE(backend->key_finds == 1);
    REQUIRE(decoder->calls == 0);
    REQUIRE(device.rgba_uploads == 0);
    REQUIRE(ui.tasks.size() == 1);

    // UI 线程检查缓存未命中，提交第二阶段后台解码。
    ui.drain();
    REQUIRE(decoder->calls == 0);
    REQUIRE(background.tasks.size() == 1);

    background.drain();
    REQUIRE(backend->key_finds == 1);
    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 0);
    REQUIRE(ui.tasks.size() == 1);

    ui.drain();
    REQUIRE(image->load_state() == widget::ImageLoadState::ready);
    REQUIRE(device.rgba_uploads == 1);
}

TEST_CASE(
    "async resource cache hits skip decode and upload after resolving",
    "[image][cache][async][resource]"
) {
    auto backend = std::make_shared<RecordingBackend>("images");
    REQUIRE(backend
                ->insert(
                    resource_id("16213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("hero.png"),
                    "image/png",
                    {1, 2, 3}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);

    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );

    int completions = 0;
    const auto request = [&] {
        REQUIRE(cache.load_resource_async(
            resources,
            resource::ResourceKey("hero.png"),
            {},
            [&completions](auto texture) {
                ++completions;
                REQUIRE(texture);
            }
        ));
    };

    request();
    for (int round = 0; round < 2; ++round) {
        background.drain();
        ui.drain();
    }
    REQUIRE(completions == 1);
    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 1);
    REQUIRE(backend->key_finds == 1);
    REQUIRE(cache.retained_entries() == 1);

    // 第二次请求仍需解析以确认作用域，但命中缓存后不得再解码或上传。
    request();
    background.drain();
    REQUIRE(backend->key_finds == 2);
    REQUIRE(decoder->calls == 1);
    REQUIRE(ui.tasks.size() == 1);
    ui.drain();
    REQUIRE(completions == 2);
    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 1);
    REQUIRE(cache.retained_entries() == 1);
}

TEST_CASE(
    "async resource loads keep distinct logical keys separate in pending",
    "[image][cache][async][resource]"
) {
    auto backend = std::make_shared<resource::MemoryBackend>("images");
    REQUIRE(backend
                ->insert(
                    resource_id("14213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("a.png"),
                    "image/png",
                    {1}
                )
                .has_value());
    REQUIRE(backend
                ->insert(
                    resource_id("15213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("b.png"),
                    "image/png",
                    {2}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);

    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );

    int completions = 0;
    REQUIRE(cache.load_resource_async(
        resources,
        resource::ResourceKey("a.png"),
        {},
        [&completions](auto texture) {
            ++completions;
            REQUIRE(texture);
        }
    ));
    REQUIRE(cache.load_resource_async(
        resources,
        resource::ResourceKey("b.png"),
        {},
        [&completions](auto texture) {
            ++completions;
            REQUIRE(texture);
        }
    ));
    REQUIRE(background.tasks.size() == 2);
    background.drain();
    REQUIRE(decoder->calls == 0);
    REQUIRE(ui.tasks.size() == 2);

    ui.drain();
    REQUIRE(background.tasks.size() == 2);

    background.drain();
    REQUIRE(decoder->calls == 2);
    ui.drain();
    REQUIRE(completions == 2);
    REQUIRE(device.rgba_uploads == 2);
}

TEST_CASE(
    "async non-snapshot images are uploaded but not retained",
    "[image][resource][cache][async]"
) {
    TempDirectory temp;
    const auto file = temp.path / "logo.bin";
    {
        std::ofstream output(file, std::ios::binary);
        output.write("\x01", 1);
    }
    const auto image_id = resource_id("16213243-5465-4768-899a-abbccddeeff1");
    auto backend = resource::DirectoryBackend::open({
        .root = temp.path,
        .resources = {{
            .id = image_id,
            .key = resource::ResourceKey("logo.png"),
            .relative_path = "logo.bin",
            .media_type = "image/png",
        }},
    });
    REQUIRE(backend.has_value());
    resource::ResourceManager resources;
    (void)resources.mount(*backend);

    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );
    scene::NanSceneTree tree;
    tree.set_texture_cache(cache);
    const auto draw = [&] {
        auto image = widget::Image::create("res://logo.png");
        image->set_resource_manager(&resources);
        image->set_size(foundation::NanSize(100.0F, 50.0F));
        image->set_load_mode(widget::ImageLoadMode::asynchronous);
        image->set_placeholder_color(foundation::NanColor::from_hex(0x808080));
        tree.set_root(image);
        (void)tree.layout_root(foundation::NanSize(100.0F, 50.0F));
        tree.draw(device);
        for (int round = 0; round < 2; ++round) {
            background.drain();
            ui.drain();
        }
    };

    draw();
    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 1);
    // 非快照内容上传后不得进入索引/保留列表。
    REQUIRE(cache.retained_entries() == 0);

    {
        std::ofstream output(file, std::ios::binary | std::ios::trunc);
        output.write("\x02", 1);
    }
    draw();
    REQUIRE(decoder->calls == 2);
    REQUIRE(device.rgba_uploads == 2);
    REQUIRE(cache.retained_entries() == 0);
}

TEST_CASE("async texture cache merges matching pending decodes", "[image][cache][async]") {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );
    auto bytes =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {1, 2, 3});
    std::shared_ptr<render::CachedTexture> first;
    std::shared_ptr<render::CachedTexture> second;

    REQUIRE(cache.load_memory_async(
        "same-resource",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [&first](auto texture) { first = std::move(texture); }
    ));
    REQUIRE(cache.load_memory_async(
        "same-resource",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [&second](auto texture) { second = std::move(texture); }
    ));
    REQUIRE(background.tasks.size() == 1);

    background.drain();
    ui.drain();

    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 1);
    REQUIRE(first != nullptr);
    REQUIRE(second == first);
}

TEST_CASE(
    "rejected async submission completes without leaving a stuck request",
    "[image][cache][async]"
) {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [](std::move_only_function<void()>) { return false; },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );
    auto bytes =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {1, 2, 3});
    bool completed = false;

    REQUIRE(cache.load_memory_async(
        "rejected",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [&completed](auto texture) {
            REQUIRE(texture == nullptr);
            completed = true;
        }
    ));

    REQUIRE(completed);
    REQUIRE(decoder->calls == 0);
    cache.begin_frame();
    REQUIRE(decoder->calls == 0);
}

TEST_CASE("destroyed texture cache drops background decode completion", "[image][cache][async]") {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    auto cache = std::make_unique<render::TextureCache>(
        device,
        render::TextureCacheLimits {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );
    auto bytes =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {1, 2, 3});
    REQUIRE(cache->load_memory_async(
        "closing-resource",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [](auto) {}
    ));

    cache.reset();
    background.drain();

    // C5.5b：合作取消在解码前检查缓存存活，已销毁的缓存跳过解码、不上传、不回 UI。
    REQUIRE(decoder->calls == 0);
    REQUIRE(ui.tasks.empty());
    REQUIRE(device.rgba_uploads == 0);
}

TEST_CASE(
    "async texture cache respects the concurrent decode budget",
    "[image][cache][async][budget]"
) {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
            .max_concurrent_decodes = 1,
        }
    );
    auto bytes =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {1, 2, 3});
    REQUIRE(cache.load_memory_async(
        "first",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [](auto) {}
    ));
    REQUIRE(cache.load_memory_async(
        "second",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [](auto) {}
    ));

    // 预算 1：只提交第一个，第二个排队。
    REQUIRE(background.tasks.size() == 1);
    background.drain();
    REQUIRE(decoder->calls == 1);
    REQUIRE(ui.tasks.size() == 1);

    ui.drain();
    // 第一个完成后第二个才被提交。
    REQUIRE(background.tasks.size() == 1);
    background.drain();
    ui.drain();
    REQUIRE(decoder->calls == 2);
    REQUIRE(device.rgba_uploads == 2);
}

TEST_CASE(
    "async decode retries a bounded number of times on failure",
    "[image][cache][async][retry]"
) {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<FlakyDecoder>(/*failures_before_success=*/1);
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
            .max_load_attempts = 2,
        }
    );
    auto bytes =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {1, 2, 3});
    std::shared_ptr<render::CachedTexture> result;
    REQUIRE(cache.load_memory_async(
        "retry",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [&result](auto texture) { result = std::move(texture); }
    ));

    background.drain();
    ui.drain();

    REQUIRE(decoder->calls == 2);
    REQUIRE(result != nullptr);
    REQUIRE(device.rgba_uploads == 1);
}

TEST_CASE(
    "async resource loads honor the request domain and the cache at upload time",
    "[image][cache][async][resource][regression]"
) {
    auto backend = std::make_shared<resource::MemoryBackend>();
    const resource::ResourceKey key("logo.png");
    REQUIRE(
        backend->insert(resource_id("16213243-5465-4768-899a-abbccddeeff1"), key, "image/png", {1})
    );
    resource::ResourceManager resources;
    (void)resources.mount(backend);
    TextureRecordingDevice device;
    device.rgba_upload_supported = true;
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        {
            .decoder = std::make_shared<RecordingDecoder>(),
            .submit_background = [&](auto task) { return background.submit(std::move(task)); },
            .post_ui = [&](auto task) { return ui.submit(std::move(task)); },
            .max_uploads_per_frame = 1,
        }
    );
    const auto finish = [&] {
        for (int round = 0; round < 2; ++round) {
            background.drain();
            ui.drain();
        }
    };
    SECTION("replacing the domain before resolution cannot redirect the request") {
        bool completed = false;
        REQUIRE(cache.load_resource_async(resources, key, {}, [&](auto texture) {
            completed = true;
            CHECK_FALSE(texture);
        }));
        resource::ResourceManager replacement;
        (void)replacement.mount(backend);
        SECTION("the original domain is still live") {
            std::swap(resources, replacement);
        }
        SECTION("the manager has transferred its domain") {
            replacement = std::move(resources);
        }
        SECTION("the original domain has expired") {
            resources = std::move(replacement);
        }
        finish();
        CHECK(completed);
        CHECK(device.rgba_uploads == 0);
    }
    SECTION("a synchronous hit while waiting for the next frame avoids a duplicate upload") {
        auto bytes = std::make_shared<std::vector<std::uint8_t>>(1, 2);
        REQUIRE(cache.load_memory_async("first", bytes, *bytes, "image/png", {}, [](auto) {}));
        std::shared_ptr<render::CachedTexture> delivered;
        REQUIRE(cache.load_resource_async(resources, key, {}, [&](auto texture) {
            delivered = std::move(texture);
        }));
        finish();
        REQUIRE(device.rgba_uploads == 1);
        REQUIRE_FALSE(delivered);

        const auto resolved = resources.require(key);
        REQUIRE(resolved);
        const auto current = cache.load_resolved(*resolved);
        REQUIRE(current);
        cache.begin_frame();
        CHECK(delivered == current);
        CHECK(device.rgba_uploads == 2);
    }
}

TEST_CASE(
    "a failed decode does not consume an upload slot",
    "[image][cache][async][budget][regression]"
) {
    TextureRecordingDevice device;
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        {
            .decoder = std::make_shared<FlakyDecoder>(1),
            .submit_background = [&](auto task) { return background.submit(std::move(task)); },
            .post_ui = [&](auto task) { return ui.submit(std::move(task)); },
            .max_load_attempts = 1,
            .max_uploads_per_frame = 1,
        }
    );
    auto bytes = std::make_shared<std::vector<std::uint8_t>>(1, 1);
    REQUIRE(cache.load_memory_async("bad", bytes, *bytes, "image/png", {}, [](auto texture) {
        CHECK_FALSE(texture);
    }));
    REQUIRE(cache.load_memory_async("good", bytes, *bytes, "image/png", {}, [](auto texture) {
        CHECK(texture);
    }));
    background.drain();
    ui.drain();
    CHECK(device.rgba_uploads == 1);
}

TEST_CASE("async uploads respect the per-frame budget", "[image][cache][async][budget]") {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
            .max_concurrent_decodes = 2,
            .max_uploads_per_frame = 1,
        }
    );
    auto bytes =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {1, 2, 3});
    REQUIRE(cache.load_memory_async(
        "one",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [](auto) {}
    ));
    REQUIRE(cache.load_memory_async(
        "two",
        std::shared_ptr<const void>(bytes),
        *bytes,
        "image/png",
        {},
        [](auto) {}
    ));

    cache.begin_frame();
    background.drain(); // 两个解码同帧完成 → 两个 finish 进入 tasks 队列。
    ui.drain(); // 预算 1：只上传第一个，第二个排队。
    REQUIRE(device.rgba_uploads == 1);

    cache.begin_frame(); // 下一帧补做第二个。
    REQUIRE(device.rgba_uploads == 2);
}

TEST_CASE(
    "ready upload bytes apply backpressure to pending decodes",
    "[image][cache][async][budget]"
) {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
            .max_concurrent_decodes = 2,
            .max_ready_upload_bytes = 8,
            .max_uploads_per_frame = 1,
        }
    );
    std::vector<std::shared_ptr<std::vector<std::uint8_t>>> owners;
    for (std::uint8_t value = 1; value <= 4; ++value) {
        auto bytes = std::make_shared<std::vector<std::uint8_t>>(
            std::initializer_list<std::uint8_t> {value}
        );
        REQUIRE(cache.load_memory_async(
            std::to_string(value),
            std::shared_ptr<const void>(bytes),
            *bytes,
            "image/png",
            {},
            [](auto) {}
        ));
        owners.push_back(std::move(bytes));
    }

    cache.begin_frame();
    REQUIRE(background.tasks.size() == 2);
    background.drain();
    ui.drain();
    REQUIRE(background.tasks.size() == 1);

    background.drain();
    ui.drain();
    REQUIRE(decoder->calls == 3);
    REQUIRE(background.tasks.empty());

    cache.begin_frame();
    REQUIRE(background.tasks.empty());
    cache.begin_frame();
    REQUIRE(background.tasks.size() == 1);
}

TEST_CASE("texture cache keys include image preprocessing options", "[image][cache]") {
    TextureRecordingDevice dev;
    render::TextureCache cache(dev);

    const auto original = cache.load_file("hero.png");
    const auto resized = cache.load_file(
        "hero.png",
        render::ImageLoadOptions {.resize = foundation::NanSize(32.0F, 32.0F)}
    );
    const auto original_again = cache.load_file("hero.png");

    REQUIRE(original != nullptr);
    REQUIRE(resized != nullptr);
    REQUIRE(original_again == original);
    REQUIRE(dev.loaded.size() == 2);
    REQUIRE(cache.retained_entries() == 2);
}

TEST_CASE("texture cache evicts inactive least-recently-used textures", "[image][cache]") {
    TextureRecordingDevice dev;
    render::TextureCache cache(
        dev,
        render::TextureCacheLimits {
            .max_retained_entries = 1,
            .max_retained_bytes = 1024U * 1024U,
        }
    );

    std::weak_ptr<render::CachedTexture> first_weak;
    {
        auto first = cache.load_file("first.png");
        REQUIRE(first != nullptr);
        first_weak = first;
    }
    REQUIRE_FALSE(first_weak.expired());

    {
        auto second = cache.load_file("second.png");
        REQUIRE(second != nullptr);
    }

    REQUIRE(first_weak.expired());
    REQUIRE(dev.destroyed.size() == 1);
    REQUIRE(cache.retained_entries() == 1);
}

TEST_CASE(
    "async cache completion survives an overlapping unmount",
    "[image][cache][async][reclaim]"
) {
    auto backend = std::make_shared<resource::MemoryBackend>("overlap");
    REQUIRE(backend
                ->insert(
                    resource_id("22213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("overlap.png"),
                    "image/png",
                    {1}
                )
                .has_value());
    resource::ResourceManager resources;
    const auto mount = resources.mount(backend);

    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
        }
    );

    std::shared_ptr<render::CachedTexture> texture;
    REQUIRE(cache.load_resource_async(
        resources,
        resource::ResourceKey("overlap.png"),
        {},
        [&texture](auto loaded) { texture = std::move(loaded); }
    ));

    // 解析已固定旧挂载结果后卸载；完成仍可用，缓存不因卸载回调而失效。
    background.drain();
    REQUIRE(resources.unmount(mount));
    ui.drain();
    background.drain();
    ui.drain();

    REQUIRE(texture != nullptr);
    REQUIRE(device.rgba_uploads == 1);
    REQUIRE(cache.retained_entries() == 1);
    cache.begin_frame();
    REQUIRE(cache.retained_entries() == 1);
}

TEST_CASE(
    "texture cache sweeps entries from destroyed resource domains",
    "[image][cache][reclaim]"
) {
    TextureRecordingDevice device;
    render::TextureCache cache(device);
    std::shared_ptr<render::CachedTexture> texture;
    {
        auto backend = std::make_shared<resource::MemoryBackend>("domain");
        REQUIRE(backend
                    ->insert(
                        resource_id("17213243-5465-4768-899a-abbccddeeff1"),
                        resource::ResourceKey("domain.png"),
                        "image/png",
                        {1}
                    )
                    .has_value());
        resource::ResourceManager resources;
        (void)resources.mount(backend);
        const auto resolved = resources.require(resource::ResourceKey("domain.png"));
        REQUIRE(resolved.has_value());
        texture = cache.load_resolved(*resolved);
        REQUIRE(texture != nullptr);
        REQUIRE(cache.retained_entries() == 1);
        // 域仍存活：清扫不删除关联。
        cache.sweep_expired();
        REQUIRE(cache.retained_entries() == 1);
    }

    // 域销毁不会回调缓存；下一次帧边界清扫删除关联。
    REQUIRE(cache.retained_entries() == 1);
    cache.begin_frame();
    REQUIRE(cache.retained_entries() == 0);
    REQUIRE(device.destroyed.empty());
    texture.reset();
    REQUIRE(device.destroyed.size() == 1);
}

TEST_CASE(
    "texture cache keeps unmounted live-domain entries until capacity eviction",
    "[image][cache][reclaim]"
) {
    TextureRecordingDevice device;
    render::TextureCache cache(
        device,
        render::TextureCacheLimits {
            .max_retained_entries = 1,
            .max_retained_bytes = 1024U * 1024U,
        }
    );
    auto backend = std::make_shared<resource::MemoryBackend>("live");
    REQUIRE(backend
                ->insert(
                    resource_id("18213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("a.png"),
                    "image/png",
                    {1}
                )
                .has_value());
    REQUIRE(backend
                ->insert(
                    resource_id("19213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("b.png"),
                    "image/png",
                    {2}
                )
                .has_value());
    resource::ResourceManager resources;
    const auto mount = resources.mount(backend);
    const auto a = resources.require(resource::ResourceKey("a.png"));
    const auto b = resources.require(resource::ResourceKey("b.png"));
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());

    auto first = cache.load_resolved(*a);
    REQUIRE(first != nullptr);
    REQUIRE(resources.unmount(mount));
    cache.sweep_expired();
    // 域仍存活：卸载本身不触发广播或隐式清理。
    REQUIRE(cache.retained_entries() == 1);

    auto second = cache.load_resolved(*b);
    REQUIRE(second != nullptr);
    REQUIRE(cache.retained_entries() == 1);
    std::weak_ptr<render::CachedTexture> first_weak = first;
    first.reset();
    REQUIRE(first_weak.expired());
    REQUIRE(device.destroyed.size() == 1);
}

TEST_CASE("texture cache invalidates a single resolution scope", "[image][cache][reclaim]") {
    TextureRecordingDevice device;
    render::TextureCache cache(device);
    auto backend = std::make_shared<resource::MemoryBackend>("invalidate");
    REQUIRE(backend
                ->insert(
                    resource_id("20213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("a.png"),
                    "image/png",
                    {1}
                )
                .has_value());
    REQUIRE(backend
                ->insert(
                    resource_id("21213243-5465-4768-899a-abbccddeeff1"),
                    resource::ResourceKey("b.png"),
                    "image/png",
                    {2}
                )
                .has_value());
    resource::ResourceManager resources;
    (void)resources.mount(backend);
    const auto a = resources.require(resource::ResourceKey("a.png"));
    const auto b = resources.require(resource::ResourceKey("b.png"));
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());

    const auto first = cache.load_resolved(*a);
    const auto second = cache.load_resolved(*b);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(cache.retained_entries() == 2);

    cache.invalidate(*a);
    REQUIRE(cache.retained_entries() == 1);
    REQUIRE(first != nullptr);
    const auto loads = device.memory_loads;
    const auto reloaded = cache.load_resolved(*a);
    REQUIRE(reloaded != nullptr);
    REQUIRE(reloaded != first);
    REQUIRE(device.memory_loads == loads + 1);
}

TEST_CASE(
    "BuildContext injects resource services into authored images",
    "[image][resource][authoring]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    resource::ResourceManager resources;
    widget::BuildContext ui(graph, scope, themes, &resources);

    auto image = ui.make<widget::Image>("res://logo.png").build();

    REQUIRE(image->resource_manager() == &resources);
}

TEST_CASE("image defers loading outside its clip viewport", "[image][viewport]") {
    TextureRecordingDevice device;
    scene::NanSceneTree tree;

    auto clip = std::make_shared<scene::NanControl>();
    clip->set_overflow(scene::ControlOverflow::clip);
    clip->set_size(foundation::NanSize(100.0F, 100.0F));

    auto image = widget::Image::create("hero.png");
    image->set_size(foundation::NanSize(20.0F, 20.0F));
    image->set_position(foundation::NanPoint(1000.0F, 0.0F)); // 视口外
    image->set_prefetch_distance(50.0F);
    image->set_placeholder_color(foundation::NanColor::from_hex(0x808080));
    clip->add_child(image);

    tree.set_root(clip);
    tree.draw(device);

    // C5.6b：图片在 clip 视口（外扩预取）之外，不加载，只画占位。
    REQUIRE(image->load_state() == widget::ImageLoadState::idle);
    REQUIRE(device.loaded.empty());
    REQUIRE(device.drawn_rects == 1);

    // 移入视口后触发加载。
    image->set_position(foundation::NanPoint(80.0F, 0.0F));
    tree.draw(device);
    REQUIRE(device.loaded.size() == 1);
    REQUIRE(device.loaded.front() == "hero.png");
    REQUIRE(image->load_state() == widget::ImageLoadState::ready);
}

TEST_CASE("async decode priority orders the pending queue", "[image][cache][async][priority]") {
    TextureRecordingDevice device;
    auto decoder = std::make_shared<RecordingDecoder>();
    ManualTaskQueue background;
    ManualTaskQueue ui;
    render::TextureCache cache(
        device,
        {},
        render::TextureCacheAsyncServices {
            .decoder = decoder,
            .submit_background = [&background](
                                     std::move_only_function<void()> task
                                 ) { return background.submit(std::move(task)); },
            .post_ui =
                [&ui](std::move_only_function<void()> task) { return ui.submit(std::move(task)); },
            .max_concurrent_decodes = 1,
        }
    );
    auto a =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {1, 2, 3});
    auto b =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {2, 3, 4});
    auto c =
        std::make_shared<std::vector<std::uint8_t>>(std::initializer_list<std::uint8_t> {3, 4, 5});
    REQUIRE(cache.load_memory_async(
        "a",
        std::shared_ptr<const void>(a),
        *a,
        "image/png",
        {},
        [](auto) {},
        /*priority=*/50
    ));
    REQUIRE(cache.load_memory_async(
        "b",
        std::shared_ptr<const void>(b),
        *b,
        "image/png",
        {},
        [](auto) {},
        /*priority=*/100
    ));
    REQUIRE(cache.load_memory_async(
        "c",
        std::shared_ptr<const void>(c),
        *c,
        "image/png",
        {},
        [](auto) {},
        /*priority=*/0
    ));

    // 预算 1：先提交 a（首个），b/c 排队。a 完成后按优先级先提交 c（0）再提交 b（100）。
    background.drain();
    ui.drain();
    background.drain();
    ui.drain();
    background.drain();
    ui.drain();

    REQUIRE(decoder->calls == 3);
    REQUIRE(decoder->decoded_bytes == std::vector<std::uint8_t> {1, 3, 2});
}

TEST_CASE(
    "image does not attempt a load when the backend cannot load images",
    "[image][capability]"
) {
    // 能力查询驱动的降级：后端如实报告不能加载图片时，Image 必须在**尝试之前**就停手，
    // 而不是每次刷新都"尝试-失败-告警"（见 platform_backend_contract.md §3）。
    TextureRecordingDevice device;
    device.image_loading_supported = false;
    auto image = std::make_shared<widget::Image>("textures/photo.png");
    scene::NanSceneTree tree;
    tree.set_root(image);

    (void)tree.layout_root(foundation::NanSize(400.0F, 200.0F));
    tree.draw(device);

    REQUIRE(device.loaded.empty());
    REQUIRE(device.memory_loads == 0);
    REQUIRE(image->load_state() == widget::ImageLoadState::failed);

    // 对照组：支持加载的设备照常尝试。
    TextureRecordingDevice capable;
    auto capable_image = std::make_shared<widget::Image>("textures/photo.png");
    scene::NanSceneTree capable_tree;
    capable_tree.set_root(capable_image);
    (void)capable_tree.layout_root(foundation::NanSize(400.0F, 200.0F));
    capable_tree.draw(capable);
    REQUIRE(capable.loaded.size() == 1);
}

TEST_CASE("texture cache prefers decoder and upload service path", "[image][cache]") {
    TextureRecordingDevice device;
    device.image_loading_supported = false; // 模拟 SDL：不能直载
    device.rgba_upload_supported = true;
    auto decoder = std::make_shared<RecordingDecoder>();
    render::TextureCache cache(
        device,
        render::TextureCacheLimits {},
        render::TextureCacheAsyncServices {.decoder = decoder}
    );
    REQUIRE(cache.can_decode());
    REQUIRE(cache.can_upload_decoded());
    const std::vector<std::uint8_t> bytes {1, 2, 3};
    const auto texture = cache.load_memory("image-a", bytes, "image/png");
    REQUIRE(texture);
    REQUIRE(decoder->calls == 1);
    REQUIRE(device.rgba_uploads == 1);
    REQUIRE(device.memory_loads == 0);
}

TEST_CASE("texture cache falls back to direct loading only when declared", "[image][cache]") {
    // 有解码器但设备不支持上传、支持直载 → 直载路径。
    {
        TextureRecordingDevice device;
        device.image_loading_supported = true;
        device.rgba_upload_supported = false;
        auto decoder = std::make_shared<RecordingDecoder>();
        render::TextureCache cache(
            device,
            render::TextureCacheLimits {},
            render::TextureCacheAsyncServices {.decoder = decoder}
        );
        REQUIRE_FALSE(cache.can_upload_decoded());
        REQUIRE(cache.load_memory("image-b", std::vector<std::uint8_t> {1}, "image/png"));
        REQUIRE(device.memory_loads == 1);
        REQUIRE(device.rgba_uploads == 0);
        REQUIRE(decoder->calls == 0);
    }
    // 既没有解码上传、也没有直载 → 明确失败，不静默换路。
    {
        TextureRecordingDevice device;
        device.image_loading_supported = false;
        device.rgba_upload_supported = false;
        auto decoder = std::make_shared<RecordingDecoder>();
        render::TextureCache cache(
            device,
            render::TextureCacheLimits {},
            render::TextureCacheAsyncServices {.decoder = decoder}
        );
        REQUIRE_FALSE(cache.load_memory("image-c", std::vector<std::uint8_t> {1}, "image/png"));
        REQUIRE(device.memory_loads == 0);
        REQUIRE(device.rgba_uploads == 0);
    }
}

TEST_CASE(
    "cover anchors select horizontal source excess without reloading",
    "[image][cover-anchor]"
) {
    TextureRecordingDevice device;
    scene::NanSceneTree tree;
    auto image = widget::Image::create("hero.png");
    image->set_scale_mode(widget::ImageScale::cover);
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100, 100));
    tree.draw(device);
    REQUIRE(image->cover_anchor() == foundation::NanPoint(50, 50));
    CHECK(device.regions.back().source.get_left() == Catch::Approx(16));
    image->clear_layout_dirty();
    image->clear_dirty(scene::DirtyFlags::paint);
    image->set_cover_anchor(scene::percent(25), scene::percent(100));
    CHECK_FALSE(image->layout_dirty());
    CHECK(image->is_dirty(scene::DirtyFlags::paint));
    tree.draw(device);
    CHECK(device.regions.back().source == foundation::NanRect::from_xywh(8, 0, 32, 32));
    image->set_cover_anchor(scene::percent(100), scene::percent(0));
    tree.draw(device);
    CHECK(device.regions.back().source == foundation::NanRect::from_xywh(32, 0, 32, 32));
    image->set_cover_anchor(scene::percent(0), scene::percent(0));
    tree.draw(device);
    CHECK(device.regions.back().source == foundation::NanRect::from_xywh(0, 0, 32, 32));
    image->clear_dirty(scene::DirtyFlags::paint);
    image->set_cover_anchor(scene::percent(0), scene::percent(0));
    CHECK_FALSE(image->is_dirty(scene::DirtyFlags::paint));
    CHECK(device.loaded.size() == 1);
    CHECK(image->natural_size() == foundation::NanSize(64, 32));
}

TEST_CASE(
    "cover anchors use source_rect excess in texture pixels at viewport scale",
    "[image][cover-anchor]"
) {
    TextureRecordingDevice device;
    device.size_to_return = foundation::NanSize(80, 120);
    scene::NanSceneTree tree;
    auto image = widget::Image::create("portrait.png");
    image->set_scale_mode(widget::ImageScale::cover);
    image->set_source_rect(foundation::NanRect::from_xywh(8, 10, 40, 80));
    image->set_cover_anchor(scene::percent(100), scene::percent(25));
    tree.set_root(image);
    (void)tree.layout_root(foundation::NanSize(100, 100));
    render::DrawContext context(
        device,
        foundation::NanTransform2D::from_scale(2),
        {.logical_to_screen = 2, .screen_to_physical = 3}
    );
    tree.render(context);
    REQUIRE(device.regions.size() == 1);
    CHECK(device.regions.back().source == foundation::NanRect::from_xywh(8, 20, 40, 40));
    CHECK(device.regions.back().destination == foundation::NanRect::from_xywh(0, 0, 200, 200));
    image->set_cover_anchor(scene::percent(0), scene::percent(100));
    tree.render(context);
    CHECK(device.regions.back().source == foundation::NanRect::from_xywh(8, 50, 40, 40));
    image->set_scale_mode(widget::ImageScale::contain);
    image->set_alignment(widget::ImageAlignment::start);
    tree.render(context);
    CHECK(device.regions.back().source == *image->source_rect());
    CHECK(device.regions.back().destination == foundation::NanRect::from_xywh(0, 0, 100, 200));
    image->set_scale_mode(widget::ImageScale::stretch);
    tree.render(context);
    CHECK(device.regions.back().source == *image->source_rect());
    CHECK(device.regions.back().destination == foundation::NanRect::from_xywh(0, 0, 200, 200));
    CHECK(device.loaded.size() == 1);
}

TEST_CASE(
    "cover anchors reject invalid percentages without changing their state",
    "[image][cover-anchor]"
) {
    auto image = widget::Image::create();
    for (const auto value:
         {-1.0F,
          101.0F,
          std::numeric_limits<float>::infinity(),
          std::numeric_limits<float>::quiet_NaN()})
    {
        REQUIRE_THROWS_AS(
            image->set_cover_anchor(scene::PercentLength {value}, scene::percent(20)),
            std::invalid_argument
        );
        REQUIRE_THROWS_AS(
            image->set_cover_anchor(scene::percent(20), scene::PercentLength {value}),
            std::invalid_argument
        );
        CHECK(image->cover_anchor() == foundation::NanPoint(50, 50));
    }
}

TEST_CASE(
    "a zero-inset split Card lets its cover reach every assigned edge",
    "[image][cover-anchor][surface-authoring]"
) {
    TextureRecordingDevice device;
    reactive::Graph graph;
    reactive::ReactiveScope scope(graph);
    theme_test::Manager themes;
    widget::BuildContext ui(graph, scope, themes);
    auto cover = ui.make<widget::Image>("hero.png")
                     .width(scene::percent(50))
                     .height(scene::fill)
                     .image_scale(widget::ImageScale::cover)
                     .cover_anchor(scene::percent(100), scene::percent(50))
                     .build();
    auto card =
        ui.make<widget::Card>()
            .width(scene::fill)
            .height(scene::fill)
            .content_insets(foundation::NanInsets::all(0))
            .child(ui.row()
                       .width(scene::fill)
                       .height(scene::fill)
                       .children(ui.column().width(scene::percent(50)).height(scene::fill), cover))
            .build();
    scene::NanSceneTree tree;
    tree.set_root(card);
    (void)tree.layout_root(foundation::NanSize(200, 100));
    tree.draw(device);
    REQUIRE(device.regions.size() == 1);
    CHECK(device.regions.back().destination == foundation::NanRect::from_xywh(100, 0, 100, 100));
    CHECK(device.regions.back().source == foundation::NanRect::from_xywh(32, 0, 32, 32));
    CHECK(cover->global_bounds().get_right() == Catch::Approx(card->global_bounds().get_right()));
}
