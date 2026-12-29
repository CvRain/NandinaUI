//
// text/glyph_run_renderer — draw shaped layout lines through a glyph atlas.
//

#include "glyph_run_renderer.hpp"

#include "../render/draw_context.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace nandina::text
{

    GlyphRunRenderer::GlyphRunRenderer(GlyphAtlas& atlas, GlyphAtlasTexture& texture):
        bindings_({GlyphAtlasBinding {.atlas = &atlas, .texture = &texture}}) {
        if (&texture.atlas() != &atlas) {
            throw std::invalid_argument("GlyphRunRenderer atlas binding does not match texture");
        }
    }

    GlyphRunRenderer::GlyphRunRenderer(
        const HarfBuzzTextLayoutBackend& backend,
        std::span<const GlyphAtlasBinding> bindings
    ):
        bindings_(bindings.begin(), bindings.end()) {
        if (bindings_.empty()) {
            throw std::invalid_argument("GlyphRunRenderer requires at least one atlas binding");
        }
        if (bindings_.size() != backend.font_count()) {
            throw std::invalid_argument(
                "GlyphRunRenderer bindings do not cover backend font slots"
            );
        }
        for (std::size_t index = 0; index < bindings_.size(); ++index) {
            const auto& binding = bindings_[index];
            if (binding.atlas == nullptr || binding.texture == nullptr) {
                throw std::invalid_argument("GlyphRunRenderer atlas binding is incomplete");
            }
            if (&binding.texture->atlas() != binding.atlas) {
                throw std::invalid_argument(
                    "GlyphRunRenderer atlas binding does not match texture"
                );
            }
            if (&binding.atlas->face() != backend.font_face(index).get()) {
                throw std::invalid_argument(
                    "GlyphRunRenderer atlas face does not match backend slot"
                );
            }
            // 一张图集只能由一个纹理桥接上传：脏区域在 sync() 时被**取走并清空**，
            // 若两个纹理共享同一张图集，第二个就会漏掉那些像素而画出陈旧字形。
            for (std::size_t earlier = 0; earlier < index; ++earlier) {
                if (bindings_[earlier].atlas == binding.atlas) {
                    throw std::invalid_argument("GlyphRunRenderer requires one texture per atlas");
                }
            }
        }
    }

    void GlyphRunRenderer::draw(
        const TextLayoutResult& layout,
        render::DrawContext& context,
        foundation::NanPoint position,
        foundation::NanColor color
    ) {
        const auto scale = context.scale();
        float line_top = position.get_y();
        for (const auto& line: layout.lines) {
            draw_line(
                line,
                foundation::NanPoint(
                    // 行起点 = 块起点 + 该行的对齐偏移（见 TextLayoutLine::origin_x）。
                    position.get_x() + context.logical_to_screen(line.origin_x),
                    line_top + context.logical_to_screen(line.baseline)
                ),
                color,
                layout.font_size,
                scale.logical_to_screen,
                scale.screen_to_physical
            );
            line_top += context.logical_to_screen(line.size.get_height());
        }
    }

    void GlyphRunRenderer::draw_line(
        const TextLayoutLine& line,
        foundation::NanPoint baseline_origin,
        foundation::NanColor color,
        const float logical_pixel_size,
        const float logical_to_screen,
        const float screen_to_physical
    ) {
        if (!std::isfinite(logical_to_screen) || logical_to_screen <= 0.0F
            || !std::isfinite(screen_to_physical) || screen_to_physical <= 0.0F)
        {
            throw std::invalid_argument("GlyphRunRenderer scales must be finite and positive");
        }
        const float raster_pixel_size = logical_pixel_size * logical_to_screen * screen_to_physical;
        // Quarter-pixel horizontal subpixel positioning eliminates ±1px rounding collisions
        // between adjacent glyphs at UI sizes without GPU bilinear blur; large display glyphs
        // (> 48 physical px) collapse to bin 0 to keep atlas occupancy compact.
        constexpr float kSubpixelMaxRasterSize = 48.0F;
        const auto subpixel_bin_for = [raster_pixel_size](float physical_x) -> std::uint8_t {
            if (raster_pixel_size > kSubpixelMaxRasterSize || !std::isfinite(physical_x)) {
                return 0U;
            }
            const float quantized_quarters = std::floor(physical_x * 4.0F + 0.5F);
            const float base_px = std::floor(quantized_quarters * 0.25F);
            const float remainder = quantized_quarters - base_px * 4.0F;
            return static_cast<std::uint8_t>(std::clamp(static_cast<int>(remainder), 0, 3));
        };

        struct CachedGlyph {
            std::size_t binding = 0;
            const GlyphAtlasEntry* entry = nullptr;
            foundation::NanPoint origin;
        };

        std::vector<CachedGlyph> glyphs;
        glyphs.reserve(line.glyphs.size());
        std::vector<bool> used_bindings(bindings_.size(), false);
        float pen_x = baseline_origin.get_x();
        float pen_y = baseline_origin.get_y();
        for (const auto& shaped: line.glyphs) {
            if (shaped.font_index >= bindings_.size()) {
                throw std::out_of_range("Glyph font index has no atlas binding");
            }
            const float draw_x = pen_x + shaped.x_offset * logical_to_screen;
            const float draw_y = pen_y - shaped.y_offset * logical_to_screen;
            const std::uint8_t subpixel_bin = subpixel_bin_for(draw_x * screen_to_physical);
            auto& binding = bindings_[shaped.font_index];
            glyphs.push_back(
                CachedGlyph {
                    .binding = shaped.font_index,
                    .entry =
                        &binding.atlas
                             ->cache_glyph(shaped.glyph_index, raster_pixel_size, subpixel_bin),
                    .origin = foundation::NanPoint(draw_x, draw_y),
                }
            );
            used_bindings[shaped.font_index] = true;
            pen_x += shaped.x_advance * logical_to_screen;
            pen_y -= shaped.y_advance * logical_to_screen;
        }
        for (std::size_t index = 0; index < bindings_.size(); ++index) {
            if (used_bindings[index]) {
                bindings_[index].texture->sync();
            }
        }

        for (const auto& cached: glyphs) {
            bindings_[cached.binding]
                .texture->draw(*cached.entry, cached.origin, color, screen_to_physical);
        }
    }

} // namespace nandina::text
