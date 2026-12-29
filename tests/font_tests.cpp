//
// FreeType font-face integration tests.
//

#include <nandina/render/draw_context.hpp>
#include <nandina/resource/resource_manager.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/text/font_face.hpp>
#include <nandina/text/font_family.hpp>
#include <nandina/text/font_loader.hpp>
#include <nandina/text/font_pipeline.hpp>
#include <nandina/text/glyph_atlas.hpp>
#include <nandina/text/glyph_run_renderer.hpp>
#include <nandina/text/harfbuzz_text_backend.hpp>
#include <nandina/widget/primitives/editable_text.hpp>
#include <nandina/widget/primitives/text.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

using namespace nandina;

namespace
{
    class TextureRecordingDevice final: public render::IRenderDevice {
    public:
        int creates = 0;
        bool fail_create = false;
        int updates = 0;
        int region_updates = 0;
        bool fail_upload = false;
        int destroys = 0;
        int draws = 0;
        int text_draws = 0;
        foundation::NanRect last_source;
        foundation::NanRect last_destination;
        foundation::NanRect last_region;
        int last_region_full_width = 0;
        int last_region_full_height = 0;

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
        ) override {
            ++text_draws;
        }

        [[nodiscard]] auto supports_alpha_textures() const -> bool override {
            return true;
        }

        [[nodiscard]] auto
        create_alpha_texture(int width, int height, std::span<const std::uint8_t> alpha)
            -> render::TextureHandle override {
            REQUIRE(alpha.size() == static_cast<std::size_t>(width * height));
            if (fail_create) {
                throw std::runtime_error("texture creation failed");
            }
            ++creates;
            return {.value = 1};
        }

        void update_alpha_texture(
            render::TextureHandle,
            int width,
            int height,
            std::span<const std::uint8_t> alpha
        ) override {
            REQUIRE(alpha.size() == static_cast<std::size_t>(width * height));
            ++updates;
        }

        /// 记录局部上传。仍然记进 `updates`，这样"一次上传"这类既有断言在
        /// 走脏矩形路径时同样成立。
        void update_alpha_texture_region(
            render::TextureHandle,
            int full_width,
            int full_height,
            const foundation::NanRect& region,
            std::span<const std::uint8_t> alpha
        ) override {
            REQUIRE(alpha.size() == static_cast<std::size_t>(full_width) * full_height);
            ++updates;
            if (fail_upload) {
                throw std::runtime_error("region upload failed");
            }
            ++region_updates;
            last_region = region;
            last_region_full_width = full_width;
            last_region_full_height = full_height;
        }

        void destroy_texture(render::TextureHandle) override {
            ++destroys;
        }

        void draw_texture_region(
            render::TextureHandle,
            const foundation::NanRect& source,
            const foundation::NanRect& destination,
            const foundation::NanColor&
        ) override {
            ++draws;
            last_source = source;
            last_destination = destination;
        }
    };

    [[nodiscard]] auto test_font_path() -> std::filesystem::path {
        return std::filesystem::path(NANDINA_TEST_FONT_PATH);
    }

    [[nodiscard]] auto bold_test_font_path() -> std::filesystem::path {
        return std::filesystem::path(NANDINA_BOLD_TEST_FONT_PATH);
    }

    [[nodiscard]] auto italic_test_font_path() -> std::filesystem::path {
        return std::filesystem::path(NANDINA_ITALIC_TEST_FONT_PATH);
    }

    [[nodiscard]] auto rtl_test_font_path() -> std::filesystem::path {
        return std::filesystem::path(NANDINA_RTL_TEST_FONT_PATH);
    }

    [[nodiscard]] auto arabic_mark_test_font_path() -> std::filesystem::path {
        return std::filesystem::path(NANDINA_ARABIC_MARK_TEST_FONT_PATH);
    }
} // namespace

TEST_CASE("FreeTypeFontFace reports invalid font paths", "[text][freetype]") {
    REQUIRE_THROWS_AS(
        text::FreeTypeFontFace(std::filesystem::path("missing-nandina-font.ttf")),
        std::runtime_error
    );
}

TEST_CASE("FreeTypeFontFace exposes metrics and grayscale glyphs", "[text][freetype]") {
    text::FreeTypeFontFace face(test_font_path());

    REQUIRE_FALSE(face.family_name().empty());
    REQUIRE(face.glyph_index(U'a') != 0);
    REQUIRE(face.glyph_index(U'中') == 0);

    const auto font_metrics = face.metrics(24.0F);
    REQUIRE(font_metrics.ascender > 0.0F);
    REQUIRE(font_metrics.descender <= 0.0F);
    REQUIRE(font_metrics.line_height > 0.0F);

    const auto glyph_metrics = face.glyph_metrics(U'a', 24.0F);
    REQUIRE(glyph_metrics.glyph_index == face.glyph_index(U'a'));
    REQUIRE(glyph_metrics.advance_x > 0.0F);
    REQUIRE(glyph_metrics.width > 0.0F);
    REQUIRE(glyph_metrics.height > 0.0F);

    const auto bitmap = face.rasterize(U'a', 24.0F);
    REQUIRE(bitmap.metrics.glyph_index == glyph_metrics.glyph_index);
    REQUIRE(bitmap.width > 0);
    REQUIRE(bitmap.height > 0);
    REQUIRE(bitmap.pitch == bitmap.width);
    REQUIRE(bitmap.alpha.size() == static_cast<std::size_t>(bitmap.width * bitmap.height));
    REQUIRE(bitmap.metrics.width == Catch::Approx(static_cast<float>(bitmap.width)));
    REQUIRE(bitmap.metrics.height == Catch::Approx(static_cast<float>(bitmap.height)));
    REQUIRE(bitmap.metrics.bearing_x == Catch::Approx(std::round(bitmap.metrics.bearing_x)));
    REQUIRE(bitmap.metrics.bearing_y == Catch::Approx(std::round(bitmap.metrics.bearing_y)));
}

TEST_CASE("GlyphAtlas caches and packs FreeType glyphs", "[text][atlas]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 64, 64);

    const auto& first = atlas.cache(U'a', 24.0F);
    const auto first_revision = atlas.revision();
    const auto& cached = atlas.cache(U'a', 24.0F);

    REQUIRE(&first == &cached);
    REQUIRE(first_revision == 1);
    REQUIRE(atlas.revision() == first_revision);
    REQUIRE(first.pixel_bounds.is_valid());
    REQUIRE(first.metrics.advance_x > 0.0F);
    REQUIRE(atlas.find(U'a', 24.0F) == &first);
    REQUIRE(std::ranges::any_of(atlas.pixels(), [](std::uint8_t alpha) { return alpha != 0; }));
}

TEST_CASE("GlyphAtlas tracks only the pixels written since the last consume", "[text][atlas]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 64, 64);

    // 还没写入任何字形：没有脏区域。
    REQUIRE_FALSE(atlas.dirty_bounds().is_valid());

    const auto& first = atlas.cache(U'a', 24.0F);
    const auto after_first = atlas.dirty_bounds();
    REQUIRE(after_first.is_valid());
    REQUIRE(atlas.dirty_bounds().get_width() >= first.pixel_bounds.get_width());

    // 再缓存一个字，脏区域扩张到覆盖两者，而不是变成"最后一个字形"。
    // 注意测试字体是 harfbuzz 的子集字体 ab.ttf，只有 a / b 两个字形；
    // 换成 W 会拿到空的 .notdef，位图为空、不写入图集。
    const auto& second = atlas.cache(U'b', 24.0F);
    const auto after_second = atlas.dirty_bounds();
    REQUIRE(after_second.is_valid());
    REQUIRE(
        after_second.get_width() * after_second.get_height()
        >= after_first.get_width() * after_first.get_height()
    );
    const auto right = std::max(first.pixel_bounds.get_right(), second.pixel_bounds.get_right());
    REQUIRE(after_second.get_right() >= right);

    // 取走之后清空；重复缓存同一个字形也不再产生脏区域。
    REQUIRE(atlas.consume_dirty_bounds().is_valid());
    REQUIRE_FALSE(atlas.dirty_bounds().is_valid());
    (void)atlas.cache(U'a', 24.0F);
    REQUIRE_FALSE(atlas.dirty_bounds().is_valid());
}

TEST_CASE(
    "GlyphAtlasTexture uploads only the dirty region instead of the whole atlas",
    "[text][atlas][render]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 256, 256);
    TextureRecordingDevice device;

    text::GlyphAtlasTexture texture(device, atlas);
    REQUIRE(device.region_updates == 0);

    const auto& glyph = atlas.cache(U'a', 24.0F);
    texture.sync();

    // 走的是局部上传，而且区域只覆盖新字形所在的一小块。
    REQUIRE(device.region_updates == 1);
    REQUIRE(device.last_region_full_width == 256);
    REQUIRE(device.last_region_full_height == 256);
    REQUIRE(device.last_region.is_valid());
    REQUIRE(device.last_region.get_left() <= glyph.pixel_bounds.get_left());
    REQUIRE(device.last_region.get_top() <= glyph.pixel_bounds.get_top());
    REQUIRE(device.last_region.get_right() >= glyph.pixel_bounds.get_right());
    REQUIRE(device.last_region.get_bottom() >= glyph.pixel_bounds.get_bottom());
    REQUIRE(device.last_region.get_width() * device.last_region.get_height() < 256 * 256);

    // 没有新字形就不该再传。
    texture.sync();
    REQUIRE(device.region_updates == 1);

    // 新字形只扩张脏区域，不会退化成整张图集。
    (void)atlas.cache(U'b', 24.0F);
    texture.sync();
    REQUIRE(device.region_updates == 2);
    REQUIRE(device.last_region.get_width() * device.last_region.get_height() < 256 * 256);
}

TEST_CASE("GlyphAtlas grows instead of failing when it runs out of space", "[text][atlas]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 32, 32);

    // 测试字体只有 a / b，所以靠不同字号制造足够多的条目把 32×32 填满。
    const auto& first = atlas.cache(U'a', 24.0F);
    REQUIRE(first.pixel_bounds.is_valid());
    const auto first_bounds = first.pixel_bounds;
    const auto initial_pixels = atlas.width() * atlas.height();

    const auto region_pixels = [&atlas](const foundation::NanRect& region) {
        std::vector<std::uint8_t> out;
        const int stride = atlas.width();
        for (int row = 0; row < static_cast<int>(region.get_height()); ++row) {
            const auto* source = atlas.pixels().data()
                + (static_cast<int>(region.get_top()) + row) * stride
                + static_cast<int>(region.get_left());
            out.insert(out.end(), source, source + static_cast<int>(region.get_width()));
        }
        return out;
    };
    const auto before = region_pixels(first_bounds);

    for (float size = 25.0F; size <= 40.0F; size += 1.0F) {
        REQUIRE(atlas.cache(U'a', size).pixel_bounds.is_valid());
    }

    // 容量不够时自动扩容，而不是抛 "GlyphAtlas is full"。
    REQUIRE(atlas.width() * atlas.height() > initial_pixels);
    REQUIRE(atlas.width() <= text::GlyphAtlas::kMaxDimension);
    REQUIRE(atlas.height() <= text::GlyphAtlas::kMaxDimension);

    // 扩容只加宽/加高、不重排，所以早先缓存的字形仍在原坐标且像素不变。
    REQUIRE(region_pixels(first_bounds) == before);
    REQUIRE(atlas.find(U'a', 24.0F) == &first);
}

TEST_CASE("GlyphAtlas grows in both axes when it runs out of height", "[text][atlas][growth]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 32, 32, 1, 128);

    // 每个字形都窄于初始宽度，因此容量压力只来自纵向行数。扩容策略必须同时加宽，
    // 否则图集会被用成 32×128 的长条，几十个普通字形就会触发 "does not fit"。
    for (float size = 24.0F; size <= 33.0F; size += 1.0F) {
        REQUIRE(atlas.cache(U'a', size).pixel_bounds.is_valid());
    }

    CHECK(atlas.width() > 32);
    CHECK(atlas.height() > 32);
    CHECK(atlas.width() <= text::GlyphAtlas::kMaxDimension);
    CHECK(atlas.height() <= text::GlyphAtlas::kMaxDimension);
}

TEST_CASE("GlyphAtlas skips a glyph larger than the maximum atlas", "[text][atlas]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    // 把上限收紧到 64，这样用一个中等字号就能造出超过上限的字形位图，
    // 不必真的去栅格化一张 4096 像素的字形。
    text::GlyphAtlas atlas(face, 32, 32, 1, 64);

    // 这条路径在渲染过程中（draw → cache_glyph → allocate），抛出去会终止进程；
    // 放不下时应当只让这一个字形不显示。
    const text::GlyphAtlasEntry* entry = nullptr;
    REQUIRE_NOTHROW(entry = &atlas.cache(U'a', 220.0F));
    REQUIRE(entry != nullptr);
    REQUIRE_FALSE(entry->pixel_bounds.is_valid());

    // 图集没有被撑爆，仍然可以继续放正常大小的字形。
    REQUIRE(atlas.width() <= 64);
    REQUIRE(atlas.height() <= 64);
    REQUIRE(atlas.cache(U'b', 24.0F).pixel_bounds.is_valid());
}

TEST_CASE("GlyphAtlasTexture rebuilds its texture when the atlas grows", "[text][atlas][render]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 32, 32);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);
    REQUIRE(device.creates == 1);

    for (float size = 24.0F; size <= 40.0F; size += 1.0F) {
        (void)atlas.cache(U'a', size);
    }
    REQUIRE(atlas.width() * atlas.height() > 32 * 32);

    // 图集变大后纹理尺寸必须跟着变：旧纹理释放、按新尺寸重建、整张上传一次。
    texture.sync();
    REQUIRE(device.creates == 2);
    REQUIRE(device.destroys == 1);
    REQUIRE(texture.uploaded_revision() == atlas.revision());

    // 重建之后再同步不会反复重建。
    texture.sync();
    REQUIRE(device.creates == 2);
}

TEST_CASE("GlyphAtlasTexture uploads revisions and positions glyphs", "[text][atlas][render]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 64, 64);
    TextureRecordingDevice device;

    {
        text::GlyphAtlasTexture texture(device, atlas);
        REQUIRE(device.creates == 1);
        REQUIRE(texture.uploaded_revision() == 0);

        const auto& glyph = atlas.cache(U'a', 24.0F);
        texture.draw(
            glyph,
            foundation::NanPoint(10.0F, 30.0F),
            foundation::NanColor::from(foundation::NanOklch {})
        );

        REQUIRE(device.updates == 1);
        REQUIRE(device.draws == 1);
        REQUIRE(texture.uploaded_revision() == atlas.revision());
        REQUIRE(device.last_source.get_left() == Catch::Approx(glyph.pixel_bounds.get_left()));
        REQUIRE(device.last_source.get_top() == Catch::Approx(glyph.pixel_bounds.get_top()));
        REQUIRE(device.last_source.get_width() == Catch::Approx(glyph.pixel_bounds.get_width()));
        REQUIRE(device.last_source.get_height() == Catch::Approx(glyph.pixel_bounds.get_height()));
        REQUIRE(
            device.last_destination.get_left()
            == Catch::Approx(std::round(10.0F + glyph.metrics.bearing_x))
        );
        REQUIRE(
            device.last_destination.get_top()
            == Catch::Approx(std::round(30.0F - glyph.metrics.bearing_y))
        );

        texture.sync();
        REQUIRE(device.updates == 1);
    }
    REQUIRE(device.destroys == 1);
}

TEST_CASE(
    "GlyphAtlasTexture snaps fractional shaped positions without resizing glyphs",
    "[text][atlas][render]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 64, 64);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);
    const auto& glyph = atlas.cache(U'a', 24.0F);

    texture.draw(
        glyph,
        foundation::NanPoint(10.25F, 30.75F),
        foundation::NanColor::from(foundation::NanOklch {})
    );

    REQUIRE(
        device.last_destination.get_left()
        == Catch::Approx(std::round(10.25F + glyph.metrics.bearing_x))
    );
    REQUIRE(
        device.last_destination.get_top()
        == Catch::Approx(std::round(30.75F - glyph.metrics.bearing_y))
    );
    REQUIRE(device.last_destination.get_width() == Catch::Approx(glyph.pixel_bounds.get_width()));
    REQUIRE(device.last_destination.get_height() == Catch::Approx(glyph.pixel_bounds.get_height()));
}

TEST_CASE("GlyphAtlasTexture converts physical glyphs back to screen space", "[text][atlas][dpi]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 128, 128);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);
    const auto& glyph = atlas.cache(U'a', 48.0F);

    texture.draw(
        glyph,
        foundation::NanPoint(10.25F, 30.75F),
        foundation::NanColor::from(foundation::NanOklch {}),
        2.0F
    );

    REQUIRE(
        device.last_destination.get_left()
        == Catch::Approx(std::round(10.25F * 2.0F + glyph.metrics.bearing_x) / 2.0F)
    );
    REQUIRE(
        device.last_destination.get_top()
        == Catch::Approx(std::round(30.75F * 2.0F - glyph.metrics.bearing_y) / 2.0F)
    );
    REQUIRE(
        device.last_destination.get_width() == Catch::Approx(glyph.pixel_bounds.get_width() / 2.0F)
    );
    REQUIRE(
        device.last_destination.get_height()
        == Catch::Approx(glyph.pixel_bounds.get_height() / 2.0F)
    );
}

TEST_CASE("HarfBuzz backend produces glyph runs with source clusters", "[text][harfbuzz]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);

    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = "ab",
            .style =
                text::TextStyle {
                    .font_size = 24.0F,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 1,
                },
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );

    REQUIRE(layout.lines.size() == 1);
    REQUIRE(layout.lines.front().glyphs.size() == 2);
    REQUIRE(layout.lines.front().glyphs[0].cluster == 0);
    REQUIRE(layout.lines.front().glyphs[1].cluster == 1);
    REQUIRE(layout.lines.front().glyphs[0].glyph_index == face->glyph_index(U'a'));
    REQUIRE(layout.lines.front().glyphs[1].glyph_index == face->glyph_index(U'b'));
    REQUIRE(layout.lines.front().size.get_width() > 0.0F);
    REQUIRE(layout.baseline > 0.0F);
}

TEST_CASE("HarfBuzz caret geometry follows shaped graphemes", "[text][harfbuzz][caret]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    constexpr std::string_view source =
        "a\xCC\x81"
        "b";
    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = source,
            .style = text::TextStyle {.font_size = 24.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );

    const auto& line = layout.lines.front();
    REQUIRE(line.caret_stops.size() == 3);
    REQUIRE(line.caret_stops[0].source_offset == 0);
    REQUIRE(line.caret_stops[1].source_offset == 3);
    REQUIRE(line.caret_stops[2].source_offset == source.size());
    REQUIRE(line.caret_for_source(2).source_offset == 0);
    REQUIRE(line.caret_for_source(source.size()).x == Catch::Approx(line.size.get_width()));
}

TEST_CASE("HarfBuzz caret stops dedupe a long line", "[text][harfbuzz][caret]") {
    // 去重曾经对已收敛结果做线性查找（O(n²)）；这里只断言结构契约：一行 8000 个簇
    // 产生每个簇一个下游停靠点 + 末尾一个上游停靠点，且按 x 有序。
    // 墙钟保护已迁移到 tests/benchmarks/text_performance_benchmark.cpp：单测在
    // ASan/UBSan 与共享 runner 上测量实际耗时不稳，不能作为门禁。
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);

    std::string source;
    source.reserve(6000);
    for (int index = 0; index < 8000; ++index) {
        source += "abc";
    }

    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = source,
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 1,
                },
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );

    REQUIRE(layout.lines.size() == 1);
    const auto& line = layout.lines.front();
    REQUIRE(line.caret_stops.size() == source.size() + 1);
    REQUIRE(line.caret_stops.front().source_offset == 0);
    REQUIRE(line.caret_stops.back().source_offset == source.size());
    // 公共契约：按 x 递增，front()/back() 是左右端点。
    REQUIRE(std::ranges::is_sorted(line.caret_stops, {}, &text::TextCaretStop::x));
}

TEST_CASE("HarfBuzz glyph runs draw through the atlas texture", "[text][harfbuzz][render]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = "ab",
            .style = text::TextStyle {.font_size = 24.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );

    text::GlyphAtlas atlas(face, 64, 64);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);
    text::GlyphRunRenderer renderer(atlas, texture);
    renderer.draw_line(
        layout.lines.front(),
        foundation::NanPoint(10.0F, 30.0F),
        foundation::NanColor::from(foundation::NanOklch {}),
        layout.font_size
    );

    int expected_draws = 0;
    for (const auto& glyph: layout.lines.front().glyphs) {
        const auto bitmap = backend.font_face(glyph.font_index)
                                ->rasterize_glyph(glyph.glyph_index, layout.font_size);
        expected_draws += bitmap.width > 0 && bitmap.height > 0 ? 1 : 0;
    }
    REQUIRE(device.draws == expected_draws);
    REQUIRE(device.updates >= 1);
    REQUIRE(texture.uploaded_revision() == atlas.revision());
}

TEST_CASE("GlyphRunRenderer rasterizes at viewport times DPI scale", "[text][harfbuzz][scale]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = "a",
            .style = text::TextStyle {.font_size = 16.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );
    text::GlyphAtlas atlas(face, 128, 128);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);
    text::GlyphRunRenderer renderer(atlas, texture);
    render::DrawContext context(
        device,
        foundation::NanTransform2D::from_scale(1.5F),
        {.logical_to_screen = 1.5F, .screen_to_physical = 2.0F}
    );

    renderer.draw(
        layout,
        context,
        foundation::NanPoint(10.0F, 20.0F),
        foundation::NanColor::from(foundation::NanOklch {})
    );

    const auto glyph_index = layout.lines.front().glyphs.front().glyph_index;
    const auto* cached = atlas.find_glyph(glyph_index, 48.0F);
    REQUIRE(cached != nullptr);
    REQUIRE(cached->pixel_size == Catch::Approx(48.0F));
    REQUIRE(
        device.last_destination.get_width()
        == Catch::Approx(cached->pixel_bounds.get_width() / 2.0F)
    );
}

TEST_CASE("HarfBuzz backend honors explicit line limits", "[text][harfbuzz]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);

    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = "a\nb\na",
            .style =
                text::TextStyle {
                    .font_size = 24.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 2,
                },
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );

    REQUIRE(layout.lines.size() == 2);
    REQUIRE(layout.lines[0].text_offset == 0);
    REQUIRE(layout.lines[1].text_offset == 2);
    REQUIRE(layout.overflowed);
}

TEST_CASE("FriBidi orders pure RTL and mixed-direction glyph runs", "[text][harfbuzz][bidi]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(rtl_test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);

    const auto rtl = backend.layout(
        text::TextLayoutInput {
            .text = "لسان",
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );
    REQUIRE(rtl.lines.size() == 1);
    REQUIRE(rtl.lines.front().right_to_left);
    REQUIRE(rtl.lines.front().glyphs.size() >= 2);
    REQUIRE(rtl.lines.front().glyphs.front().cluster > rtl.lines.front().glyphs.back().cluster);

    const auto mixed = backend.layout(
        text::TextLayoutInput {
            .text = "abc لسان",
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );
    REQUIRE_FALSE(mixed.lines.front().right_to_left);
    bool has_visual_cluster_inversion = false;
    for (std::size_t index = 1; index < mixed.lines.front().glyphs.size(); ++index) {
        has_visual_cluster_inversion = has_visual_cluster_inversion
            || mixed.lines.front().glyphs[index - 1].cluster
                > mixed.lines.front().glyphs[index].cluster;
    }
    REQUIRE(has_visual_cluster_inversion);

    const auto& rtl_line = rtl.lines.front();
    REQUIRE(rtl_line.caret_for_source(0).x == Catch::Approx(rtl_line.size.get_width()));
    REQUIRE(rtl_line.caret_for_source(std::string_view("لسان").size()).x == Catch::Approx(0.0F));

    bool has_split_bidi_boundary = false;
    const auto& mixed_stops = mixed.lines.front().caret_stops;
    for (std::size_t left = 0; left < mixed_stops.size(); ++left) {
        for (std::size_t right = left + 1; right < mixed_stops.size(); ++right) {
            has_split_bidi_boundary = has_split_bidi_boundary
                || (mixed_stops[left].source_offset == mixed_stops[right].source_offset
                    && std::abs(mixed_stops[left].x - mixed_stops[right].x) > 0.01F);
        }
    }
    REQUIRE(has_split_bidi_boundary);
}

TEST_CASE("EditableText moves visually through RTL caret stops", "[text][harfbuzz][caret][bidi]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(rtl_test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    constexpr std::string_view source = "لسان";
    auto edit = std::make_shared<widget::primitives::EditableText>(std::string(source));
    edit->set_text_pipeline({.backend = &backend});

    scene::NanSceneTree tree;
    tree.set_root(edit);
    tree.set_focus(edit.get());

    edit->set_caret(0);
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::left, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() > 0);

    edit->set_caret(source.size());
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::right, scene::KeyEvent::Action::press)
    );
    REQUIRE(edit->caret() < source.size());
}

TEST_CASE(
    "FriBidi reshapes RTL overflow at logical cluster boundaries",
    "[text][harfbuzz][bidi][overflow]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(rtl_test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    constexpr std::string_view source = "لسان لسان";

    const auto natural = backend.layout(
        text::TextLayoutInput {
            .text = source,
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );
    const float width_limit = natural.size.get_width() * 0.55F;
    const foundation::NanLayoutConstraints constraints {
        .min_width = 0.0F,
        .max_width = width_limit,
        .min_height = 0.0F,
        .max_height = 200.0F,
    };

    const auto wrapped = backend.layout(
        text::TextLayoutInput {
            .text = source,
            .style =
                text::TextStyle {
                    .font_size = 32.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 4,
                },
            .constraints = constraints,
        }
    );
    REQUIRE(wrapped.lines.size() > 1);
    std::size_t consumed = 0;
    for (const auto& line: wrapped.lines) {
        REQUIRE(line.right_to_left);
        REQUIRE(line.text_offset == consumed);
        REQUIRE(line.size.get_width() <= width_limit + 0.01F);
        consumed += line.text_length;
    }
    REQUIRE(consumed == source.size());
    REQUIRE_FALSE(wrapped.overflowed);

    const auto clipped = backend.layout(
        text::TextLayoutInput {
            .text = source,
            .style =
                text::TextStyle {
                    .font_size = 32.0F,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 1,
                },
            .constraints = constraints,
        }
    );
    REQUIRE(clipped.overflowed);
    REQUIRE(clipped.lines.front().right_to_left);
    REQUIRE(clipped.lines.front().text_length == source.size());
    REQUIRE(clipped.lines.front().visible_text == source);
    REQUIRE(clipped.lines.front().size.get_width() > width_limit);
    REQUIRE(clipped.size.get_width() <= width_limit + 0.01F);

    const auto ellipsis = backend.layout(
        text::TextLayoutInput {
            .text = source,
            .style =
                text::TextStyle {
                    .font_size = 32.0F,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 1,
                },
            .constraints = constraints,
        }
    );
    REQUIRE(ellipsis.overflowed);
    REQUIRE(ellipsis.lines.front().right_to_left);
    REQUIRE(
        (ellipsis.lines.front().visible_text.empty()
         || ellipsis.lines.front().visible_text.ends_with("..."))
    );
    REQUIRE(ellipsis.lines.front().size.get_width() <= width_limit + 0.01F);

    const auto rtl_with_numbers = backend.layout(
        text::TextLayoutInput {
            .text = "لسان 123456789",
            .style =
                text::TextStyle {
                    .font_size = 32.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 12,
                },
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = width_limit * 0.7F,
                .min_height = 0.0F,
                .max_height = 500.0F,
            },
        }
    );
    bool found_numeric_continuation = false;
    for (const auto& line: rtl_with_numbers.lines) {
        if (!line.visible_text.empty() && line.visible_text.front() >= '0'
            && line.visible_text.front() <= '9')
        {
            REQUIRE(line.right_to_left);
            found_numeric_continuation = true;
        }
    }
    REQUIRE(found_numeric_continuation);
}

TEST_CASE("HarfBuzz selects fallback fonts per shaping cluster", "[text][harfbuzz][fallback]") {
    auto primary = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    auto arabic = std::make_shared<text::FreeTypeFontFace>(rtl_test_font_path());
    text::HarfBuzzTextLayoutBackend backend(primary, {arabic});

    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = "abلسان",
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );

    REQUIRE(backend.font_count() == 2);
    REQUIRE(backend.font_face(0) == primary);
    REQUIRE(backend.font_face(1) == arabic);
    bool used_primary = false;
    bool used_fallback = false;
    for (const auto& glyph: layout.lines.front().glyphs) {
        REQUIRE(glyph.glyph_index != 0);
        used_primary = used_primary || glyph.font_index == 0;
        used_fallback = used_fallback || glyph.font_index == 1;
    }
    REQUIRE(used_primary);
    REQUIRE(used_fallback);
    REQUIRE_FALSE(layout.missing_glyphs);
    const auto primary_metrics = primary->metrics(layout.font_size);
    const auto fallback_metrics = arabic->metrics(layout.font_size);
    const float combined_extent = std::max(primary_metrics.ascender, fallback_metrics.ascender)
        - std::min(primary_metrics.descender, fallback_metrics.descender);
    REQUIRE(layout.lines.front().size.get_height() >= combined_extent);

    auto arabic_marks = std::make_shared<text::FreeTypeFontFace>(arabic_mark_test_font_path());
    text::HarfBuzzTextLayoutBackend mark_backend(primary, {arabic_marks});
    const auto combining = mark_backend.layout(
        text::TextLayoutInput {
            .text = "aكِ",
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );
    bool saw_arabic_grapheme = false;
    for (const auto& glyph: combining.lines.front().glyphs) {
        if (glyph.cluster >= 1 && glyph.cluster < 5) {
            REQUIRE(glyph.font_index == 1);
            REQUIRE(glyph.glyph_index != 0);
            saw_arabic_grapheme = true;
        }
    }
    REQUIRE(saw_arabic_grapheme);

    const auto variation = backend.layout(
        text::TextLayoutInput {
            .text = "a\xEF\xB8\x8F",
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );
    REQUIRE_FALSE(variation.lines.front().glyphs.empty());
    REQUIRE(variation.lines.front().glyphs.front().font_index == 0);
    REQUIRE(variation.missing_glyphs);

    text::HarfBuzzTextLayoutBackend no_fallback(primary);
    const auto missing = no_fallback.layout(
        text::TextLayoutInput {
            .text = "لسان",
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );
    REQUIRE(missing.missing_glyphs);
}

TEST_CASE(
    "GlyphRunRenderer routes fallback glyphs to matching atlases",
    "[text][harfbuzz][fallback][render]"
) {
    auto primary = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    auto arabic = std::make_shared<text::FreeTypeFontFace>(rtl_test_font_path());
    text::HarfBuzzTextLayoutBackend backend(primary, {arabic});
    const auto layout = backend.layout(
        text::TextLayoutInput {
            .text = "abلسان",
            .style = text::TextStyle {.font_size = 32.0F},
            .constraints = foundation::NanLayoutConstraints::loose(),
        }
    );

    text::GlyphAtlas primary_atlas(primary, 128, 128);
    text::GlyphAtlas fallback_atlas(arabic, 128, 128);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture primary_texture(device, primary_atlas);
    text::GlyphAtlasTexture fallback_texture(device, fallback_atlas);
    const std::array bindings {
        text::GlyphAtlasBinding {.atlas = &primary_atlas, .texture = &primary_texture},
        text::GlyphAtlasBinding {.atlas = &fallback_atlas, .texture = &fallback_texture},
    };
    const std::array swapped_bindings {
        text::GlyphAtlasBinding {.atlas = &fallback_atlas, .texture = &fallback_texture},
        text::GlyphAtlasBinding {.atlas = &primary_atlas, .texture = &primary_texture},
    };
    REQUIRE_THROWS_AS(text::GlyphRunRenderer(backend, swapped_bindings), std::invalid_argument);
    text::GlyphRunRenderer renderer(backend, bindings);

    renderer.draw_line(
        layout.lines.front(),
        foundation::NanPoint(0.0F, layout.baseline),
        foundation::NanColor::from(foundation::NanOklch {}),
        layout.font_size
    );

    int expected_draws = 0;
    for (const auto& glyph: layout.lines.front().glyphs) {
        const auto bitmap = backend.font_face(glyph.font_index)
                                ->rasterize_glyph(glyph.glyph_index, layout.font_size);
        expected_draws += bitmap.width > 0 && bitmap.height > 0 ? 1 : 0;
    }
    REQUIRE(device.draws == expected_draws);
    REQUIRE(primary_atlas.revision() > 0);
    REQUIRE(fallback_atlas.revision() > 0);
    REQUIRE(primary_texture.uploaded_revision() == primary_atlas.revision());
    REQUIRE(fallback_texture.uploaded_revision() == fallback_atlas.revision());
}

TEST_CASE(
    "GlyphRunRenderer rejects mismatched atlas texture bindings",
    "[text][fallback][render]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    text::GlyphAtlas first(face, 64, 64);
    text::GlyphAtlas second(face, 64, 64);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, first);
    const std::array bindings {
        text::GlyphAtlasBinding {.atlas = &second, .texture = &texture},
    };

    REQUIRE_THROWS_AS(text::GlyphRunRenderer(backend, bindings), std::invalid_argument);
}

TEST_CASE(
    "Text draws HarfBuzz layouts through the glyph atlas renderer",
    "[text][harfbuzz][widget]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    text::GlyphAtlas atlas(face, 64, 64);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);
    text::GlyphRunRenderer renderer(atlas, texture);

    auto value = std::make_shared<widget::primitives::Text>("ab", backend);
    value->set_font_size(24.0F);
    value->set_layout_renderer(&renderer);

    scene::NanSceneTree tree;
    tree.set_root(value);
    tree.draw(device);

    REQUIRE(value->layout_renderer() == &renderer);
    REQUIRE(value->layout_result().lines.front().glyphs.size() == 2);
    REQUIRE(device.draws == 2);
    REQUIRE(device.text_draws == 0);
}

TEST_CASE("FontLoader loads a font face from a file path", "[text][font-import]") {
    resource::ResourceManager resources;
    text::FontLoader loader {resources};
    const auto face = loader.load_file(test_font_path());
    REQUIRE(face.has_value());
    REQUIRE_FALSE((*face)->family_name().empty());

    const auto missing = loader.load_file(std::filesystem::path("missing-nandina-font.ttf"));
    REQUIRE_FALSE(missing.has_value());
}

TEST_CASE("FontFamilyRegistry register_face resolves a direct file face", "[text][font-import]") {
    resource::ResourceManager resources;
    text::FontLoader loader {resources};
    text::FontFamilyRegistry registry;

    const auto face = loader.load_file(test_font_path());
    REQUIRE(face.has_value());
    REQUIRE(registry.register_face(resource::ResourceKey("imported"), *face).has_value());

    const auto resolved =
        registry.resolve(theme::FontRequest {.family = resource::ResourceKey("imported")}, loader);
    REQUIRE(resolved.has_value());
    REQUIRE(resolved->faces.size() == 1);
    REQUIRE(resolved->faces.front() == *face);
}

TEST_CASE("Clipped text leaves room for the last glyph's ink overhang", "[text][render][clip]") {
    struct ClipRecordingDevice final: render::IRenderDevice {
        foundation::NanRect last_clip;
        bool has_clip = false;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect& rect) override {
            last_clip = rect;
            has_clip = true;
        }
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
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
    };

    // 输入框 value text 使用 TextOverflow::clip；若把 text 裁剪到 measured advance，
    // 最后一个字形超出 advance 的 1~2px 墨迹（全宽 CJK 与比例窄字符混排）会被裁。
    widget::primitives::Text control("1f中文");
    control.set_overflow(theme::TextOverflow::clip);
    control.set_font_size(24.0F);
    (void)control.measure_layout(foundation::NanLayoutConstraints::loose());
    const float measured_width = control.measured_text_width();
    REQUIRE(measured_width > 0.0F);

    ClipRecordingDevice device;
    render::DrawContext context(device);
    control.draw_at(context, foundation::NanPoint(50.0F, 60.0F));

    const auto expected_right = 50.0F
        + context.logical_to_screen(
            measured_width + text::glyph_overhang_allowance(control.laid_out_font_size())
        );
    REQUIRE(device.has_clip);
    // 裁剪右缘要放到 measured advance 之外，封住末字形墨迹悬垂。
    REQUIRE(device.last_clip.get_right() == Catch::Approx(expected_right));
    REQUIRE(device.last_clip.get_right() > 50.0F + measured_width);
}

TEST_CASE(
    "FontFamilyRegistry matches multiple face variants by weight and slant",
    "[text][font-import]"
) {
    resource::ResourceManager resources;
    text::FontLoader loader {resources};
    text::FontFamilyRegistry registry;

    const auto regular = loader.load_file(test_font_path());
    const auto bold = loader.load_file(bold_test_font_path());
    const auto italic = loader.load_file(italic_test_font_path());
    REQUIRE(regular.has_value());
    REQUIRE(bold.has_value());
    REQUIRE(italic.has_value());

    // 同一 family 追加多个 face 变体（多字体导入）：regular / bold / italic。
    REQUIRE(registry.register_face(resource::ResourceKey("mixed"), *regular, 400).has_value());
    REQUIRE(registry.register_face(resource::ResourceKey("mixed"), *bold, 700).has_value());
    REQUIRE(
        registry
            .register_face(resource::ResourceKey("mixed"), *italic, 400, theme::FontSlant::italic)
            .has_value()
    );

    const auto resolve = [&](int weight,
                             theme::FontSlant slant) -> std::shared_ptr<text::FreeTypeFontFace> {
        const auto result = registry.resolve(
            theme::FontRequest {
                .family = resource::ResourceKey("mixed"),
                .weight = weight,
                .slant = slant,
            },
            loader
        );
        REQUIRE(result.has_value());
        return result->faces.front();
    };

    REQUIRE(resolve(700, theme::FontSlant::normal) == *bold);
    REQUIRE(resolve(400, theme::FontSlant::italic) == *italic);
    REQUIRE(resolve(400, theme::FontSlant::normal) == *regular);
}

TEST_CASE(
    "the default font pipeline does not preallocate a large atlas",
    "[text][pipeline][budget]"
) {
    // 预算守卫：图集是**起始**尺寸，写满后按需翻倍，所以默认值不该预先占一大片空图集。
    // 1024² 起步时一条管线每个 face 立刻占 1 MB CPU + 4 MB RGBA8 纹理；showcase 的
    // Label 页有 4 条管线 × 2 个 face，实测约 8 MB + 32 MB，而字形只填满几百 KB。
    // 见 docs/engineering/text_shaping_cost.md §7.2。
    const text::FontPipelineOptions defaults;
    REQUIRE(defaults.atlas_width <= 256);
    REQUIRE(defaults.atlas_height <= 256);

    // 起始尺寸小不影响正确性：图集仍然能长到放得下。
    REQUIRE(text::GlyphAtlas::kMaxDimension >= 1024);
}

TEST_CASE("synthetic font style follows request and resolved face", "[text][synthesis]") {
    using theme::FontRequest;
    using theme::FontSlant;

    const FontRequest regular {.weight = 400, .slant = FontSlant::normal};
    REQUIRE_FALSE(text::synthetic_font_style(regular, 400, FontSlant::normal).any());

    const FontRequest semibold {.weight = 600, .slant = FontSlant::normal};
    const auto synthesized_bold = text::synthetic_font_style(semibold, 400, FontSlant::normal);
    REQUIRE(synthesized_bold.bold);
    REQUIRE_FALSE(synthesized_bold.oblique);
    REQUIRE(synthesized_bold.bold_em > 0.0F);
    REQUIRE(synthesized_bold.bold_em <= text::synthetic_bold_em);
    // A real medium face is still lighter than semibold; a real bold face needs no synthesis.
    REQUIRE(text::synthetic_font_style(semibold, 500, FontSlant::normal).bold);
    REQUIRE_FALSE(text::synthetic_font_style(semibold, 700, FontSlant::normal).bold);
    // Thinning a heavier face is not supported.
    REQUIRE_FALSE(text::synthetic_font_style(regular, 700, FontSlant::normal).bold);

    // Medium gets a proportionally lighter synthetic stroke than Bold.
    const FontRequest medium {.weight = 500, .slant = FontSlant::normal};
    const auto synthesized_medium = text::synthetic_font_style(medium, 400, FontSlant::normal);
    REQUIRE(synthesized_medium.bold);
    REQUIRE(synthesized_medium.bold_em < synthesized_bold.bold_em);
    const auto synthesized_heavy = text::synthetic_font_style(
        FontRequest {.weight = 700, .slant = FontSlant::normal},
        400,
        FontSlant::normal
    );
    REQUIRE(synthesized_heavy.bold_em == Catch::Approx(text::synthetic_bold_em));

    const FontRequest italic {.weight = 400, .slant = FontSlant::italic};
    const auto synthesized_oblique = text::synthetic_font_style(italic, 400, FontSlant::normal);
    REQUIRE(synthesized_oblique.oblique);
    REQUIRE_FALSE(synthesized_oblique.bold);
    REQUIRE_FALSE(text::synthetic_font_style(italic, 400, FontSlant::italic).oblique);

    const FontRequest bold_italic {.weight = 700, .slant = FontSlant::italic};
    const auto both = text::synthetic_font_style(bold_italic, 400, FontSlant::normal);
    REQUIRE(both.bold);
    REQUIRE(both.oblique);
}

TEST_CASE(
    "FreeType synthetic bold and oblique change raster output",
    "[text][synthesis][freetype]"
) {
    text::FreeTypeFontFace face(test_font_path());
    const auto regular = face.rasterize(U'a', 32.0F);
    const auto bold = face.rasterize(U'a', 32.0F, {.bold = true});
    REQUIRE(bold.metrics.advance_x > regular.metrics.advance_x);
    REQUIRE(bold.width >= regular.width);
    REQUIRE(bold.alpha != regular.alpha);

    // Shear changes the raster bounding box but intentionally keeps the advance.
    const auto oblique = face.rasterize(U'a', 32.0F, {.oblique = true});
    REQUIRE(oblique.metrics.advance_x == Catch::Approx(regular.metrics.advance_x));
    REQUIRE(oblique.alpha != regular.alpha);
}

TEST_CASE("synthetic bold widens shaped HarfBuzz advances", "[text][synthesis][harfbuzz]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend regular(face);
    text::HarfBuzzTextLayoutBackend bold(face, {.bold = true});

    const auto layout_text = [](const text::HarfBuzzTextLayoutBackend& backend) {
        return backend.layout(
            text::TextLayoutInput {
                .text = "ab",
                .style =
                    text::TextStyle {
                        .font_size = 32.0F,
                        .overflow = theme::TextOverflow::clip,
                        .max_lines = 1,
                    },
                .constraints = foundation::NanLayoutConstraints::loose(),
            }
        );
    };

    const auto regular_layout = layout_text(regular);
    const auto bold_layout = layout_text(bold);
    REQUIRE(regular_layout.lines.size() == 1);
    REQUIRE(bold_layout.lines.size() == 1);
    REQUIRE(
        bold_layout.lines.front().size.get_width() > regular_layout.lines.front().size.get_width()
    );
}

TEST_CASE("GlyphAtlas applies synthesis to cached glyphs", "[text][synthesis][atlas]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas regular(face, 64, 64);
    text::GlyphAtlas
        bold(face, 64, 64, 1, text::GlyphAtlas::kMaxDimension, text::FontSynthesis {.bold = true});

    const auto glyph_index = face->glyph_index(U'a');
    const auto& regular_glyph = regular.cache_glyph(glyph_index, 32.0F);
    const auto& bold_glyph = bold.cache_glyph(glyph_index, 32.0F);
    REQUIRE(bold_glyph.metrics.advance_x > regular_glyph.metrics.advance_x);
    REQUIRE(bold_glyph.pixel_bounds.get_width() >= regular_glyph.pixel_bounds.get_width());
}

TEST_CASE(
    "HarfBuzz wrapped layout certifies exact width intervals and preserves single-line metadata",
    "[text][harfbuzz][wrap-cache]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);

    const std::string paragraph =
        "Window resize keeps wrapped paragraphs cached across width steps until a real word break "
        "actually moves between adjacent lines.";
    const text::TextStyle wrap_style {
        .font_size = 18.0F,
        .wrap = theme::TextWrap::wrap,
        .overflow = theme::TextOverflow::clip,
        .max_lines = 8,
    };

    const auto reference = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style = wrap_style,
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 280.0F},
        }
    );
    REQUIRE(reference.lines.size() >= 2);
    REQUIRE(reference.has_wrap_width_range());
    CHECK(reference.wrap_width_floor <= 280.0F);
    CHECK(reference.wrap_width_ceiling > 280.0F);
    REQUIRE(std::isfinite(reference.wrap_width_ceiling));

    // Every width inside [wrap_width_floor, wrap_width_ceiling) must produce identical lines/stops.
    const int first_valid = static_cast<int>(std::ceil(reference.wrap_width_floor));
    const int last_valid = static_cast<int>(std::ceil(reference.wrap_width_ceiling)) - 1;
    for (int w = first_valid; w <= last_valid; ++w) {
        const auto candidate = backend.layout(
            text::TextLayoutInput {
                .text = paragraph,
                .style = wrap_style,
                .constraints = foundation::NanLayoutConstraints {
                    .min_width = 0.0F,
                    .max_width = static_cast<float>(w),
                },
            }
        );
        REQUIRE(candidate.lines.size() == reference.lines.size());
        CHECK(candidate.overflowed == reference.overflowed);
        for (std::size_t i = 0; i < reference.lines.size(); ++i) {
            CHECK(candidate.lines[i].text_offset == reference.lines[i].text_offset);
            CHECK(candidate.lines[i].text_length == reference.lines[i].text_length);
            CHECK(candidate.lines[i].visible_text == reference.lines[i].visible_text);
            CHECK(candidate.lines[i].glyphs.size() == reference.lines[i].glyphs.size());
            CHECK(candidate.lines[i].caret_stops.size() == reference.lines[i].caret_stops.size());
        }
    }

    // Crossing wrap_width_ceiling must legitimately alter line breaks (tight upper bound).
    const auto wider = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style = wrap_style,
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = reference.wrap_width_ceiling + 0.5F,
            },
        }
    );
    bool line_breaks_changed = wider.lines.size() != reference.lines.size();
    for (std::size_t i = 0; !line_breaks_changed && i < reference.lines.size(); ++i) {
        line_breaks_changed = wider.lines[i].text_length != reference.lines[i].text_length;
    }
    CHECK(line_breaks_changed);

    // Narrowing below wrap_width_floor must also alter line breaks (tight lower bound).
    const auto narrower = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style = wrap_style,
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = reference.wrap_width_floor - 0.5F,
            },
        }
    );
    bool narrower_changed = narrower.lines.size() != reference.lines.size();
    for (std::size_t i = 0; !narrower_changed && i < reference.lines.size(); ++i) {
        narrower_changed = narrower.lines[i].text_length != reference.lines[i].text_length;
    }
    CHECK(narrower_changed);

    // Single-line wrap paragraph (deferred metadata fast path) must preserve visible_text & stops.
    const auto single_line_wrap = backend.layout(
        text::TextLayoutInput {
            .text = "short wrap line",
            .style = wrap_style,
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 500.0F},
        }
    );
    const auto single_line_clip = backend.layout(
        text::TextLayoutInput {
            .text = "short wrap line",
            .style =
                text::TextStyle {
                    .font_size = 18.0F,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 1,
                },
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 500.0F},
        }
    );
    REQUIRE(single_line_wrap.lines.size() == 1);
    CHECK(single_line_wrap.lines[0].visible_text == "short wrap line");
    CHECK(
        single_line_wrap.lines[0].caret_stops.size() == single_line_clip.lines[0].caret_stops.size()
    );

    // Mid-word query width must still certify the full word-break interval rather than a
    // single-grapheme slice, so ±0.5 px outside [floor, ceiling) genuinely shifts breaks.
    const auto aa_width = backend
                              .layout(
                                  text::TextLayoutInput {
                                      .text = "aaaa ",
                                      .style = wrap_style,
                                      .constraints = foundation::NanLayoutConstraints::loose(),
                                  }
                              )
                              .size.get_width();
    const auto bbb_width = backend
                               .layout(
                                   text::TextLayoutInput {
                                       .text = "bbb",
                                       .style = wrap_style,
                                       .constraints = foundation::NanLayoutConstraints::loose(),
                                   }
                               )
                               .size.get_width();
    const float mid_word_query = aa_width + bbb_width * 0.45F;
    const auto mid_word_ref = backend.layout(
        text::TextLayoutInput {
            .text = "aaaa bbb",
            .style = wrap_style,
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = mid_word_query},
        }
    );
    REQUIRE(mid_word_ref.lines.size() == 2);
    REQUIRE(mid_word_ref.has_wrap_width_range());
    CHECK(mid_word_ref.wrap_width_floor == Catch::Approx(std::max(aa_width, bbb_width)));
    const auto mid_word_wider = backend.layout(
        text::TextLayoutInput {
            .text = "aaaa bbb",
            .style = wrap_style,
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = mid_word_ref.wrap_width_ceiling + 0.5F,
            },
        }
    );
    const auto mid_word_narrower = backend.layout(
        text::TextLayoutInput {
            .text = "aaaa bbb",
            .style = wrap_style,
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = mid_word_ref.wrap_width_floor - 0.5F,
            },
        }
    );
    CHECK(mid_word_wider.lines.size() == 1);
    const bool mid_word_narrower_changed =
        mid_word_narrower.lines.size() != mid_word_ref.lines.size()
        || mid_word_narrower.lines[0].text_length != mid_word_ref.lines[0].text_length;
    CHECK(mid_word_narrower_changed);

    // Blank-line multi-paragraph pure-LTR still certifies intervals; complex BiDi/RTL and soft
    // hyphens (U+00AD) leave the interval uncertified per contract.
    const auto blank_line_multi = backend.layout(
        text::TextLayoutInput {
            .text = "first line\n\nsecond wrapped paragraph with multiple words",
            .style = wrap_style,
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 220.0F},
        }
    );
    CHECK(blank_line_multi.has_wrap_width_range());

    const auto bidi_wrapped = backend.layout(
        text::TextLayoutInput {
            .text = "שלום עולם hello world wrapped bidi paragraph",
            .style = wrap_style,
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 180.0F},
        }
    );
    CHECK_FALSE(bidi_wrapped.has_wrap_width_range());

    const auto soft_hyphen_wrapped = backend.layout(
        text::TextLayoutInput {
            .text = "super\u00ADcalifragilisticexpialidocious word wrap",
            .style = wrap_style,
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 180.0F},
        }
    );
    CHECK_FALSE(soft_hyphen_wrapped.has_wrap_width_range());
}

TEST_CASE(
    "HarfBuzz wrap + ellipsis supports max_lines, max_height clamping, unbreakable words, and UTF-8",
    "[text][harfbuzz][wrap][ellipsis]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);

    const std::string paragraph =
        "NandinaUI freezes orthogonal TextWrap and TextOverflow semantics before version one "
        "so multi-line paragraphs can clamp cleanly with a trailing ellipsis.";

    const auto full_wrap = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 0,
                },
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 220.0F},
        }
    );
    REQUIRE(full_wrap.lines.size() >= 4);
    CHECK_FALSE(full_wrap.overflowed);
    const float line_h = full_wrap.lines[0].size.get_height();
    REQUIRE(line_h > 0.0F);

    // 1. wrap + ellipsis with explicit max_lines = 2.
    const auto two_lines = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 2,
                },
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 220.0F},
        }
    );
    REQUIRE(two_lines.lines.size() == 2);
    CHECK(two_lines.overflowed);
    CHECK(two_lines.lines.back().visible_text.ends_with("..."));
    CHECK(two_lines.lines.back().size.get_width() <= 220.0F + 1.0F);
    CHECK_FALSE(two_lines.has_wrap_width_range());

    // 2. wrap + ellipsis with max_lines = 0 and finite max_height clamps to floor(max_height / lh).
    const auto height_clamped = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 0,
                },
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = 220.0F,
                .min_height = 0.0F,
                .max_height = line_h * 2.5F,
            },
        }
    );
    REQUIRE(height_clamped.lines.size() == 2);
    CHECK(height_clamped.overflowed);
    CHECK(height_clamped.lines.back().visible_text.ends_with("..."));
    CHECK_FALSE(height_clamped.has_wrap_width_range());

    // 3. max_height smaller than a single line still keeps 1 ellipsized line.
    const auto sub_line_height = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 0,
                },
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = 220.0F,
                .min_height = 0.0F,
                .max_height = line_h * 0.3F,
            },
        }
    );
    REQUIRE(sub_line_height.lines.size() == 1);
    CHECK(sub_line_height.overflowed);
    CHECK(sub_line_height.lines[0].visible_text.ends_with("..."));

    // 4. wrap + clip MUST NOT truncate by max_height.
    const auto clip_same_height = backend.layout(
        text::TextLayoutInput {
            .text = paragraph,
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::clip,
                    .max_lines = 0,
                },
            .constraints = foundation::NanLayoutConstraints {
                .min_width = 0.0F,
                .max_width = 220.0F,
                .min_height = 0.0F,
                .max_height = line_h * 2.0F,
            },
        }
    );
    CHECK(clip_same_height.lines.size() == full_wrap.lines.size());
    CHECK_FALSE(clip_same_height.overflowed);

    // 5. Long unbroken token wraps by grapheme across max_lines and ellipsizes the last line.
    const auto unbreakable = backend.layout(
        text::TextLayoutInput {
            .text = "SupercalifragilisticexpialidociousTokenWithoutSpaces",
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 3,
                },
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 140.0F},
        }
    );
    REQUIRE(unbreakable.lines.size() == 3);
    CHECK(unbreakable.overflowed);
    CHECK(unbreakable.lines.back().visible_text.ends_with("..."));
    for (const auto& line: unbreakable.lines) {
        CHECK(line.size.get_width() <= 140.0F + 1.0F);
    }

    // Tiny width narrower than "..." itself falls back safely without overflowing.
    const auto tiny_width = backend.layout(
        text::TextLayoutInput {
            .text = "Supercalifragilistic",
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 1,
                },
            .constraints = foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 4.0F},
        }
    );
    REQUIRE(tiny_width.lines.size() == 1);
    CHECK(tiny_width.overflowed);
    CHECK(tiny_width.lines[0].size.get_width() <= 4.0F + 1.0F);

    // 6. Trailing newline paragraph truncated under wrap + ellipsis still appends ellipsis.
    const auto newline_trunc = backend.layout(
        text::TextLayoutInput {
            .text = "line one\nline two\nline three",
            .style =
                text::TextStyle {
                    .font_size = 16.0F,
                    .wrap = theme::TextWrap::wrap,
                    .overflow = theme::TextOverflow::ellipsis,
                    .max_lines = 2,
                },
            .constraints =
                foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 300.0F},
        }
    );
    REQUIRE(newline_trunc.lines.size() == 2);
    CHECK(newline_trunc.overflowed);
    CHECK(newline_trunc.lines[1].visible_text == "line two...");

    // 7. Multi-byte UTF-8 (CJK & BiDi/RTL) ellipsizes on valid UTF-8 boundaries within max_width.
    for (const std::string_view sample:
         {
             std::string_view {"中文段落测试换行省略号边界处理是否保持合法编码并限制宽度"},
             std::string_view {"שלום עולם בדיקה של טקסט ארוך מאוד שנחתך עם שלוש נקודות"},
         })
    {
        const auto utf8_ellipsized = backend.layout(
            text::TextLayoutInput {
                .text = std::string(sample),
                .style =
                    text::TextStyle {
                        .font_size = 16.0F,
                        .wrap = theme::TextWrap::wrap,
                        .overflow = theme::TextOverflow::ellipsis,
                        .max_lines = 1,
                    },
                .constraints =
                    foundation::NanLayoutConstraints {.min_width = 0.0F, .max_width = 120.0F},
            }
        );
        REQUIRE(utf8_ellipsized.lines.size() == 1);
        CHECK(utf8_ellipsized.overflowed);
        CHECK(utf8_ellipsized.lines[0].visible_text.ends_with("..."));
        CHECK(utf8_ellipsized.lines[0].size.get_width() <= 120.0F + 1.0F);
    }
}

TEST_CASE(
    "Wrapped lines fit their measured height exactly",
    "[text][layout][ellipsis][regression]"
) {
    text::HarfBuzzTextLayoutBackend harfbuzz(
        std::make_shared<text::FreeTypeFontFace>(test_font_path())
    );
    const auto check = [](const text::ITextLayoutBackend& backend) {
        text::TextLayoutInput input {
            .text = "a\nb\na\nb\na\nb",
            .style = {
                .font_size = 11,
                .line_height = 1.2F,
                .wrap = theme::TextWrap::wrap,
                .max_lines = 5
            },
        };
        const auto measured = backend.layout(input);
        REQUIRE(measured.lines.size() == 5);
        input.constraints.max_height = measured.size.get_height();
        const auto exact = backend.layout(input);
        CHECK(exact.lines.size() == 5);
        CHECK(exact.lines.back().visible_text == "a...");
        input.constraints.max_height = std::nextafter(input.constraints.max_height, 0.0F);
        CHECK(backend.layout(input).lines.size() == 4);
        input.constraints.max_height = std::numeric_limits<float>::max();
        CHECK(backend.layout(input).lines.size() == 5);
    };
    check(text::deterministic_text_layout_backend());
    check(harfbuzz);
}

TEST_CASE(
    "Hard breaks preserve source offsets and empty lines",
    "[text][layout][wrap][regression]"
) {
    text::HarfBuzzTextLayoutBackend harfbuzz(
        std::make_shared<text::FreeTypeFontFace>(test_font_path())
    );
    const auto check = [](const text::ITextLayoutBackend& backend) {
        text::TextLayoutInput input {.text = "a\r\n\r\nb\n"};
        const auto single = backend.layout(input);
        CHECK(single.overflowed);
        CHECK(single.lines.front().visible_text == "a");
        input.style.wrap = theme::TextWrap::wrap;
        const auto wrapped = backend.layout(input);
        CHECK(wrapped.lines.size() == 4);
        CHECK(wrapped.lines.front().visible_text == "a");
        CHECK(wrapped.lines.back().text_offset == input.text.size());
        input.style.max_lines = 2;
        const auto limited = backend.layout(input);
        CHECK(limited.overflowed);
        CHECK(limited.lines.back().visible_text == "...");
        CHECK(limited.lines.back().text_offset == 3);
        CHECK(limited.lines.back().text_length == 0);
    };
    check(text::deterministic_text_layout_backend());
    check(harfbuzz);
}

TEST_CASE(
    "HarfBuzz certifies only clip wrap intervals",
    "[text][harfbuzz][wrap-cache][regression]"
) {
    text::HarfBuzzTextLayoutBackend backend(
        std::make_shared<text::FreeTypeFontFace>(bold_test_font_path())
    );
    text::TextLayoutInput input {
        .text = "ab  \nab ab  ",
        .style = {.wrap = theme::TextWrap::wrap},
        .constraints = {.max_width = 36},
    };
    const auto wrapped = backend.layout(input);
    REQUIRE_FALSE(wrapped.overflowed);
    CHECK_FALSE(wrapped.has_wrap_width_range());
    input.style.overflow = theme::TextOverflow::clip;
    const auto clipped = backend.layout(input);
    REQUIRE(clipped.has_wrap_width_range());
    for (const float width:
         {clipped.wrap_width_floor, std::nextafter(clipped.wrap_width_ceiling, 0.0F)})
    {
        input.constraints.max_width = width;
        const auto at_edge = backend.layout(input);
        REQUIRE(at_edge.lines.size() == clipped.lines.size());
        for (std::size_t i = 0; i < clipped.lines.size(); ++i) {
            CHECK(at_edge.lines[i].visible_text == clipped.lines[i].visible_text);
        }
    }
}

TEST_CASE(
    "GlyphAtlas fits a final glyph by widening the current row",
    "[text][atlas][growth][regression]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    const auto a = face->rasterize(U'a', 24);
    const auto b = face->rasterize(U'b', 24);
    const int limit = a.width + 1 + b.width;
    REQUIRE(std::max(a.height, b.height) <= limit);
    REQUIRE(a.height + 1 + b.height > limit);
    text::GlyphAtlas atlas(face, a.width, limit, 1, limit);
    REQUIRE(atlas.cache(U'a', 24).pixel_bounds.is_valid());
    const auto& second = atlas.cache(U'b', 24);
    CHECK(second.pixel_bounds.is_valid());
    CHECK(second.pixel_bounds.get_right() == limit);
}

TEST_CASE(
    "HarfBuzz fits the reshaped ellipsis at the paragraph edge",
    "[text][harfbuzz][bidi][ellipsis][regression]"
) {
    text::HarfBuzzTextLayoutBackend backend(
        std::make_shared<text::FreeTypeFontFace>(bold_test_font_path()),
        {std::make_shared<text::FreeTypeFontFace>(rtl_test_font_path())}
    );
    const auto check = [&](std::string_view source, float width, bool rtl) {
        CAPTURE(source, width);
        const auto result = backend.layout({
            .text = source,
            .style = {.font_size = 32},
            .constraints = {.max_width = width},
        });
        REQUIRE(result.overflowed);
        const auto& line = result.lines.front();
        CHECK(line.size.get_width() <= width);
        CHECK(line.right_to_left == rtl);
        CHECK(line.visible_text.ends_with("..."));
        REQUIRE(line.glyphs.size() >= 3);
        const auto& edge = rtl ? line.glyphs.front() : line.glyphs.back();
        CHECK(edge.cluster == line.text_length);
    };
    check("AVAVAVAVAV", 49, false);
    check("a لسان لسان b", 65, false);
    check("لسان abc abc", 38, true);
    check("لسان abc abc", 120, true);
}

TEST_CASE("GlyphAtlasTexture retries a failed region upload", "[text][atlas][render][regression]") {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 64, 64);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);
    (void)atlas.cache(U'a', 24);
    device.fail_upload = true;
    REQUIRE_THROWS_AS(texture.sync(), std::runtime_error);
    CHECK(texture.uploaded_revision() == 0);
    device.fail_upload = false;
    texture.sync();
    CHECK(device.region_updates == 1);
    CHECK(texture.uploaded_revision() == atlas.revision());
}

TEST_CASE(
    "GlyphAtlasTexture can retry a throwing texture rebuild",
    "[text][atlas][render][regression]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 4, 4);
    TextureRecordingDevice device;
    {
        text::GlyphAtlasTexture texture(device, atlas);
        (void)atlas.cache(U'a', 24);
        device.fail_create = true;
        REQUIRE_THROWS_AS(texture.sync(), std::runtime_error);
        device.fail_create = false;
        texture.sync();
        CHECK(texture.uploaded_revision() == atlas.revision());
    }
    CHECK(device.destroys == device.creates);
}

TEST_CASE(
    "Wrapping preserves oversized graphemes until the line limit truncates text",
    "[text][wrap][ellipsis][regression]"
) {
    text::HarfBuzzTextLayoutBackend harfbuzz(
        std::make_shared<text::FreeTypeFontFace>(bold_test_font_path())
    );
    const auto check = [](const text::ITextLayoutBackend& backend) {
        text::TextLayoutInput input {
            .text = "ab",
            .style = {.wrap = theme::TextWrap::wrap},
            .constraints = {.max_width = 1}
        };
        const auto wrapped = backend.layout(input);
        REQUIRE(wrapped.lines.size() == 2);
        CHECK(wrapped.overflowed);
        CHECK(wrapped.size.get_width() == 1);
        CHECK(wrapped.lines.front().visible_text == "a");
        CHECK(wrapped.lines.back().visible_text == "b");
        input.style.max_lines = 1;
        const auto limited = backend.layout(input);
        REQUIRE(limited.lines.size() == 1);
        CHECK(limited.lines.front().visible_text.empty());
        CHECK(limited.lines.front().text_length == 0);
        REQUIRE(limited.lines.front().caret_stops.size() == 1);
        CHECK(limited.lines.front().caret_stops.front().source_offset == 0);
    };
    check(text::deterministic_text_layout_backend());
    check(harfbuzz);
}

TEST_CASE(
    "HarfBuzz centers baseline with symmetric half-leading for explicit line heights",
    "[text][harfbuzz][baseline][regression]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::HarfBuzzTextLayoutBackend backend(face);
    constexpr float kFontSize = 20.0F;
    const auto metrics = face->metrics(kFontSize);

    for (const float factor: {1.0F, 1.25F, 1.8F}) {
        const auto layout = backend.layout(
            text::TextLayoutInput {
                .text = "Medium",
                .style =
                    text::TextStyle {
                        .font_size = kFontSize,
                        .line_height = factor,
                    },
                .constraints = foundation::NanLayoutConstraints::loose(),
            }
        );
        const float expected_line_height = kFontSize * factor;
        const float expected_baseline =
            (expected_line_height + metrics.ascender + metrics.descender) * 0.5F;
        REQUIRE(layout.lines.size() == 1);
        CHECK(layout.lines.front().size.get_height() == Catch::Approx(expected_line_height));
        CHECK(layout.baseline == Catch::Approx(expected_baseline));
        CHECK(layout.lines.front().baseline == Catch::Approx(expected_baseline));
    }
}

TEST_CASE(
    "Explicit line height anchors baseline to the primary font strut instead of fallback metrics",
    "[text][harfbuzz][baseline][fallback][regression]"
) {
    // Load the test font bytes and synthesize a fallback face whose hhea ascender is heavily
    // inflated (mirroring CJK fallback fonts such as Noto Sans CJK / Microsoft YaHei).
    std::ifstream input(test_font_path(), std::ios::binary);
    REQUIRE(input.good());
    std::vector<std::uint8_t> bytes;
    {
        std::vector<char> raw(
            (std::istreambuf_iterator<char>(input)),
            std::istreambuf_iterator<char>()
        );
        REQUIRE(raw.size() > 64);
        bytes.resize(raw.size());
        std::transform(raw.begin(), raw.end(), bytes.begin(), [](char ch) {
            return static_cast<std::uint8_t>(static_cast<unsigned char>(ch));
        });
    }

    auto read_u16 = [&](std::size_t off) -> std::uint16_t {
        return static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(bytes[off]) << 8U) | bytes[off + 1]
        );
    };
    auto read_u32 = [&](std::size_t off) -> std::uint32_t {
        return (static_cast<std::uint32_t>(bytes[off]) << 24U)
            | (static_cast<std::uint32_t>(bytes[off + 1]) << 16U)
            | (static_cast<std::uint32_t>(bytes[off + 2]) << 8U) | bytes[off + 3];
    };
    auto write_i16 = [&](std::size_t off, std::int16_t value) {
        const auto bits = static_cast<std::uint16_t>(value);
        bytes[off] = static_cast<std::uint8_t>((bits >> 8U) & 0xFFU);
        bytes[off + 1] = static_cast<std::uint8_t>(bits & 0xFFU);
    };
    auto write_u16 = [&](std::size_t off, std::uint16_t value) {
        bytes[off] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
        bytes[off + 1] = static_cast<std::uint8_t>(value & 0xFFU);
    };

    const std::uint16_t num_tables = read_u16(4);
    std::size_t hhea_offset = 0;
    std::size_t os2_offset = 0;
    for (std::uint16_t i = 0; i < num_tables; ++i) {
        const std::size_t rec = 12 + static_cast<std::size_t>(i) * 16;
        const std::uint32_t tag = read_u32(rec);
        const std::uint32_t table_offset = read_u32(rec + 8);
        if (tag == 0x68686561U) { // 'hhea'
            hhea_offset = table_offset;
        }
        else if (tag == 0x4F532F32U) { // 'OS/2'
            os2_offset = table_offset;
        }
    }
    REQUIRE(hhea_offset > 0);
    REQUIRE(os2_offset > 0);

    // Inflate hhea ascender/descender and clear USE_TYPO_METRICS on the synthesized fallback.
    const auto orig_hhea_asc = static_cast<std::int16_t>(read_u16(hhea_offset + 4));
    const auto orig_hhea_desc = static_cast<std::int16_t>(read_u16(hhea_offset + 6));
    const auto orig_fs_sel = read_u16(os2_offset + 62);
    write_i16(hhea_offset + 4, static_cast<std::int16_t>(orig_hhea_asc + 600));
    write_i16(hhea_offset + 6, static_cast<std::int16_t>(orig_hhea_desc - 200));
    write_u16(os2_offset + 62, static_cast<std::uint16_t>(orig_fs_sel & ~0x0080U));

    auto inflated_resource = std::make_shared<resource::Resource>(
        resource::ResourceId::random(),
        resource::ResourceKey("fonts/inflated-fallback.ttf"),
        "font/ttf",
        resource::ResourceStorage::memory,
        bytes
    );
    auto primary = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    auto inflated_fallback = std::make_shared<text::FreeTypeFontFace>(inflated_resource);

    constexpr float kFontSize = 14.0F;
    const auto primary_metrics = primary->metrics(kFontSize);
    const auto fallback_metrics = inflated_fallback->metrics(kFontSize);
    REQUIRE(fallback_metrics.ascender > primary_metrics.ascender + 2.0F);

    text::HarfBuzzTextLayoutBackend primary_only(primary);
    text::HarfBuzzTextLayoutBackend with_fallback(primary, {inflated_fallback});

    const text::TextLayoutInput explicit_input {
        .text = "Medium",
        .style = {.font_size = kFontSize, .line_height = 1.25F},
        .constraints = foundation::NanLayoutConstraints::loose(),
    };
    const auto alone_layout = primary_only.layout(explicit_input);
    const auto fallback_layout = with_fallback.layout(explicit_input);
    CHECK(fallback_layout.baseline == Catch::Approx(alone_layout.baseline));
    CHECK(fallback_layout.lines.front().baseline == Catch::Approx(alone_layout.baseline));

    // When OS/2 USE_TYPO_METRICS (bit 7) is set, FreeTypeFontFace::metrics() must honor
    // sTypoAscender/sTypoDescender/sTypoLineGap rather than the inflated hhea values.
    write_u16(os2_offset + 62, static_cast<std::uint16_t>(orig_fs_sel | 0x0080U));
    auto typo_resource = std::make_shared<resource::Resource>(
        resource::ResourceId::random(),
        resource::ResourceKey("fonts/use-typo-metrics.ttf"),
        "font/ttf",
        resource::ResourceStorage::memory,
        bytes
    );
    text::FreeTypeFontFace typo_face(typo_resource);
    const auto typo_metrics = typo_face.metrics(kFontSize);
    CHECK(typo_metrics.ascender < fallback_metrics.ascender - 2.0F);
    CHECK(typo_metrics.ascender == Catch::Approx(primary_metrics.ascender).margin(0.15F));
}

TEST_CASE(
    "FreeTypeFontFace quarter-pixel subpixel rasterization shifts ink horizontally",
    "[text][freetype][subpixel]"
) {
    text::FreeTypeFontFace face(test_font_path());
    const auto ink_center_x = [](const text::GlyphBitmap& bitmap) -> double {
        double weighted = 0.0;
        double total = 0.0;
        for (int row = 0; row < bitmap.height; ++row) {
            for (int col = 0; col < bitmap.width; ++col) {
                const double alpha = static_cast<double>(
                    bitmap.alpha[static_cast<std::size_t>(row * bitmap.pitch + col)]
                );
                weighted += alpha * (static_cast<double>(bitmap.metrics.bearing_x) + col + 0.5);
                total += alpha;
            }
        }
        REQUIRE(total > 0.0);
        return weighted / total;
    };

    std::array<double, 4> centers {};
    for (std::uint8_t bin = 0; bin < 4; ++bin) {
        const auto bitmap = face.rasterize(U'a', 14.0F, {}, bin);
        REQUIRE(bitmap.width > 0);
        centers[bin] = ink_center_x(bitmap);
    }
    for (std::size_t bin = 1; bin < 4; ++bin) {
        CHECK(centers[bin] - centers[bin - 1] == Catch::Approx(0.25).margin(0.08));
    }
    CHECK(centers[3] - centers[0] == Catch::Approx(0.75).margin(0.12));
}

TEST_CASE(
    "GlyphAtlas and GlyphRunRenderer apply quarter-pixel subpixel bins without double shifting",
    "[text][atlas][subpixel][render]"
) {
    auto face = std::make_shared<text::FreeTypeFontFace>(test_font_path());
    text::GlyphAtlas atlas(face, 128, 128);
    TextureRecordingDevice device;
    text::GlyphAtlasTexture texture(device, atlas);

    const auto& bin0 = atlas.cache(U'a', 14.0F, 0);
    const auto& bin2 = atlas.cache(U'a', 14.0F, 2);
    REQUIRE(&bin0 != &bin2);
    CHECK(bin0.subpixel_x == 0);
    CHECK(bin2.subpixel_x == 2);
    CHECK(atlas.find(U'a', 14.0F, 2) == &bin2);

    // At x = 10.60, quantized position is 10.50 = base 10 + bin 2 (0.50).
    // Draw must anchor at base 10 (not 11), since the +0.50 shift is baked into the bitmap.
    texture.draw(
        bin2,
        foundation::NanPoint(10.60F, 20.0F),
        foundation::NanColor::from(foundation::NanOklch {})
    );
    CHECK(device.last_destination.get_left() == Catch::Approx(10.0F + bin2.metrics.bearing_x));

    // Negative coordinates follow the same floor-based phase rule: -3.60 -> -3.50 = -4 + 0.50.
    texture.draw(
        bin2,
        foundation::NanPoint(-3.60F, 20.0F),
        foundation::NanColor::from(foundation::NanOklch {})
    );
    CHECK(device.last_destination.get_left() == Catch::Approx(-4.0F + bin2.metrics.bearing_x));

    // GlyphRunRenderer populates the quantized subpixel bin at UI sizes and collapses to bin 0
    // above the 48px raster threshold.
    text::HarfBuzzTextLayoutBackend backend(face);
    const auto small_layout = backend.layout({
        .text = "a",
        .style = {.font_size = 14.0F},
        .constraints = foundation::NanLayoutConstraints::loose(),
    });
    text::GlyphAtlas run_atlas(face, 128, 128);
    text::GlyphAtlasTexture run_texture(device, run_atlas);
    text::GlyphRunRenderer renderer(run_atlas, run_texture);
    renderer.draw_line(
        small_layout.lines.front(),
        foundation::NanPoint(10.50F, 20.0F),
        foundation::NanColor::from(foundation::NanOklch {}),
        14.0F
    );
    const auto glyph_index = small_layout.lines.front().glyphs.front().glyph_index;
    CHECK(run_atlas.find_glyph(glyph_index, 14.0F, 2) != nullptr);
    CHECK(run_atlas.find_glyph(glyph_index, 14.0F, 0) == nullptr);

    const auto large_layout = backend.layout({
        .text = "a",
        .style = {.font_size = 64.0F},
        .constraints = foundation::NanLayoutConstraints::loose(),
    });
    renderer.draw_line(
        large_layout.lines.front(),
        foundation::NanPoint(10.50F, 80.0F),
        foundation::NanColor::from(foundation::NanOklch {}),
        64.0F
    );
    CHECK(run_atlas.find_glyph(glyph_index, 64.0F, 0) != nullptr);
    CHECK(run_atlas.find_glyph(glyph_index, 64.0F, 2) == nullptr);
}
