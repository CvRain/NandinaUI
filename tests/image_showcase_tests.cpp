#include "theme_test_support.hpp"
// Exercise the maintained Image showcase page: res:// lookup, TextureCache reuse, scale/align/tint.
#include "../showcase/pages/image_page.hpp"

#include <nandina/render/draw_context.hpp>
#include <nandina/render/image_decoder.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/render/texture_cache.hpp>
#include <nandina/resource/backends/memory_backend.hpp>
#include <nandina/resource/resource_manager.hpp>
#include <nandina/scene/scene_tree.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace nandina;

namespace
{
    class ImageProbeDevice final: public render::IRenderDevice {
    public:
        struct DrawnRegion {
            render::TextureHandle handle {};
            foundation::NanRect source;
            foundation::NanRect destination;
            foundation::NanColor tint;
        };

        std::uint64_t next_id = 1;
        std::size_t uploads = 0;
        std::unordered_map<std::uint64_t, foundation::NanSize> sizes;
        std::vector<DrawnRegion> draws;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_text(
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}

        [[nodiscard]] auto supports_rgba_texture_upload() const -> bool override {
            return true;
        }

        [[nodiscard]] auto
        create_rgba_texture(const int width, const int height, std::span<const std::uint8_t> rgba)
            -> render::TextureHandle override {
            if (width <= 0 || height <= 0
                || rgba.size() != static_cast<std::size_t>(width) * height * 4U)
            {
                return {};
            }
            const auto id = next_id++;
            ++uploads;
            sizes.emplace(
                id,
                foundation::NanSize(static_cast<float>(width), static_cast<float>(height))
            );
            return render::TextureHandle {.value = id};
        }

        void destroy_texture(const render::TextureHandle handle) override {
            sizes.erase(handle.value);
        }

        [[nodiscard]] auto texture_size(const render::TextureHandle handle)
            -> foundation::NanSize override {
            const auto found = sizes.find(handle.value);
            return found != sizes.end() ? found->second : foundation::NanSize {};
        }

        void draw_texture_region(
            const render::TextureHandle texture,
            const foundation::NanRect& source,
            const foundation::NanRect& destination,
            const foundation::NanColor& tint
        ) override {
            draws.push_back(
                DrawnRegion {
                    .handle = texture,
                    .source = source,
                    .destination = destination,
                    .tint = tint,
                }
            );
        }
    };

    void mount_showcase_images(resource::ResourceManager& manager) {
        const std::filesystem::path root(NANDINA_SHOWCASE_ASSETS_DIR);
        REQUIRE(std::filesystem::is_directory(root));

        std::vector<std::pair<std::string, std::filesystem::path>> files;
        for (const auto& entry: std::filesystem::recursive_directory_iterator(root)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            const auto relative = std::filesystem::relative(entry.path(), root);
            bool hidden = false;
            for (const auto& part: relative) {
                const auto name = part.string();
                if (!name.empty() && name.front() == '.') {
                    hidden = true;
                    break;
                }
            }
            std::string ext = entry.path().extension().string();
            for (char& ch: ext) {
                ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? (ch - 'A' + 'a') : ch);
            }
            const auto key = relative.generic_string();
            if (!hidden && !key.empty() && (ext == ".jpg" || ext == ".jpeg")) {
                files.emplace_back(key, entry.path());
            }
        }
        std::ranges::sort(files, {}, &std::pair<std::string, std::filesystem::path>::first);
        REQUIRE(files.size() == 4);

        auto backend = std::make_shared<resource::MemoryBackend>("showcase-assets");
        std::uint64_t next_id = 1;
        for (const auto& [key, path]: files) {
            std::ifstream input(path, std::ios::binary);
            REQUIRE(input.good());
            std::vector<std::uint8_t> bytes(
                (std::istreambuf_iterator<char>(input)),
                std::istreambuf_iterator<char>()
            );
            resource::ResourceId::Bytes id_bytes {};
            const std::uint64_t current = next_id++;
            for (int shift = 0; shift < 8; ++shift) {
                id_bytes[15 - shift] = static_cast<std::uint8_t>((current >> (shift * 8)) & 0xFFU);
            }
            REQUIRE(backend
                        ->insert(
                            resource::ResourceId(id_bytes),
                            resource::ResourceKey(key),
                            "image/jpeg",
                            std::move(bytes)
                        )
                        .has_value());
        }
        (void)manager.mount(std::move(backend), 0);
    }

    auto find_text(scene::NanNode& node, const std::string_view prefix) -> scene::NanControl* {
        const auto properties = node.resolved_semantics_properties();
        if (properties.role == semantics::Role::static_text && properties.label.starts_with(prefix))
        {
            return node.as_control();
        }
        for (std::size_t i = 0; i < node.child_count(); ++i) {
            if (auto* found = find_text(*node.get_child(i), prefix)) {
                return found;
            }
        }
        return nullptr;
    }

    void require_settled(scene::NanSceneTree& tree, const foundation::NanSize viewport) {
        REQUIRE(tree.layout_root(viewport) >= 1);
        REQUIRE(tree.layout_root(viewport) == 0);
        REQUIRE(tree.layout_root(viewport) == 0);
    }
} // namespace

TEST_CASE(
    "the maintained Image page resolves res:// assets, shares cached textures, and settles layout",
    "[image][showcase]"
) {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    resource::ResourceManager resources;
    mount_showcase_images(resources);

    ImageProbeDevice device;
    render::TextureCache textures(
        device,
        render::TextureCacheLimits {},
        render::TextureCacheAsyncServices {
            .decoder = render::make_cpu_image_decoder(),
        }
    );

    app::PageContext context {
        graph,
        scope,
        themes.theme(),
        nullptr,
        {},
        &resources,
        nullptr,
        nullptr,
        nullptr,
        &themes,
    };

    scene::NanSceneTree tree;
    tree.set_texture_cache(textures);
    showcase::ImagePage page;
    auto root = page.build(context);
    tree.set_root(root);

    const foundation::NanSize tall_viewport(1200.0F, 2400.0F);
    require_settled(tree, tall_viewport);

    REQUIRE(find_text(*root, "图片（Image）") != nullptr);
    REQUIRE(find_text(*root, "基础用法") != nullptr);
    REQUIRE(find_text(*root, "缩放模式") != nullptr);
    REQUIRE(find_text(*root, "包含对齐") != nullptr);
    REQUIRE(find_text(*root, "着色") != nullptr);

    textures.begin_frame();
    render::DrawContext draw_ctx {device};
    tree.render(draw_ctx);

    // 4 distinct showcase JPEGs are uploaded once and shared across all 11 Image widgets on the page
    // (3 cover heroes + 3 scale modes + 3 contain alignments + 2 tint specimens).
    REQUIRE(device.uploads == 4);
    REQUIRE(textures.retained_entries() == 4);
    REQUIRE(device.draws.size() == 11);

    // Alignment section (indices 6, 7, 8): start < center < end horizontal placement.
    CHECK(device.draws[6].destination.get_left() < device.draws[7].destination.get_left());
    CHECK(device.draws[7].destination.get_left() < device.draws[8].destination.get_left());

    // Tint section (indices 9, 10): default white tint vs #D8B4F0 tint.
    CHECK(device.draws[9].tint == foundation::NanColor::from_hex(0xFFFFFF));
    CHECK(device.draws[10].tint == foundation::NanColor::from_hex(0xD8B4F0));

    // After first-draw natural_size population, one layout pass settles and subsequent frames do 0.
    require_settled(tree, foundation::NanSize(1200.0F, 800.0F));
    auto* root_control = root->as_control();
    REQUIRE(root_control != nullptr);
    CHECK(root_control->width() <= 1200.0F + foundation::nan_epsilon);
    CHECK(root_control->height() <= 800.0F + foundation::nan_epsilon);

    require_settled(tree, foundation::NanSize(520.0F, 800.0F));
    CHECK(root_control->width() <= 520.0F + foundation::nan_epsilon);
    CHECK(root_control->height() <= 800.0F + foundation::nan_epsilon);

    tree.set_root(nullptr);
    root.reset();
    tree.clear_texture_cache();
    textures.clear();
    CHECK(device.sizes.empty());
}
