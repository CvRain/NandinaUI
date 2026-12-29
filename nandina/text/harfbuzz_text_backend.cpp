//
// text/harfbuzz_text_backend — HarfBuzz shaping into TextLayoutResult glyph runs.
//

#include "harfbuzz_text_backend.hpp"

#include "line_break.hpp"

#include "../foundation/utf8.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include <fribidi.h>
#include <hb-ft.h>
#include <hb.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nandina::text
{
    namespace
    {
        [[nodiscard]] auto pixels(hb_position_t value) -> float {
            return static_cast<float>(value) / 64.0F;
        }

        [[nodiscard]] auto may_require_bidi(const char32_t cp) noexcept -> bool {
            if (cp < 0x0590U) {
                return false;
            }
            if (cp <= 0x08FFU) {
                return true;
            }
            if (cp >= 0x3000U && cp <= 0xA4CFU) {
                return false;
            }
            return (cp >= 0x200EU && cp <= 0x200FU) || (cp >= 0x202AU && cp <= 0x202EU)
                || (cp >= 0x2066U && cp <= 0x2069U) || (cp >= 0xFB1DU && cp <= 0xFDFFU)
                || (cp >= 0xFE70U && cp <= 0xFEFFU) || (cp >= 0x10800U && cp <= 0x10FFFU)
                || (cp >= 0x1E800U && cp <= 0x1EFFFU);
        }

        /// Decode one UTF-8 codepoint if `text` contains exactly one valid codepoint;
        /// returns `std::nullopt` for empty or multi-codepoint strings.
        [[nodiscard]] auto decode_single_codepoint(const std::string_view text) noexcept
            -> std::optional<char32_t> {
            if (text.empty()) {
                return std::nullopt;
            }
            const auto b0 = static_cast<unsigned char>(text[0]);
            if (b0 < 0x80U) {
                return text.size() == 1 ? std::optional<char32_t>(static_cast<char32_t>(b0))
                                        : std::nullopt;
            }
            if ((b0 & 0xE0U) == 0xC0U && text.size() == 2) {
                const auto b1 = static_cast<unsigned char>(text[1]);
                if ((b1 & 0xC0U) != 0x80U) {
                    return std::nullopt;
                }
                const auto cp = static_cast<char32_t>(((b0 & 0x1FU) << 6U) | (b1 & 0x3FU));
                return cp >= 0x80U ? std::optional<char32_t>(cp) : std::nullopt;
            }
            if ((b0 & 0xF0U) == 0xE0U && text.size() == 3) {
                const auto b1 = static_cast<unsigned char>(text[1]);
                const auto b2 = static_cast<unsigned char>(text[2]);
                if ((b1 & 0xC0U) != 0x80U || (b2 & 0xC0U) != 0x80U) {
                    return std::nullopt;
                }
                const auto cp = static_cast<char32_t>(
                    ((b0 & 0x0FU) << 12U) | ((b1 & 0x3FU) << 6U) | (b2 & 0x3FU)
                );
                return (cp >= 0x800U && (cp < 0xD800U || cp > 0xDFFFU))
                    ? std::optional<char32_t>(cp)
                    : std::nullopt;
            }
            if ((b0 & 0xF8U) == 0xF0U && text.size() == 4) {
                const auto b1 = static_cast<unsigned char>(text[1]);
                const auto b2 = static_cast<unsigned char>(text[2]);
                const auto b3 = static_cast<unsigned char>(text[3]);
                if ((b1 & 0xC0U) != 0x80U || (b2 & 0xC0U) != 0x80U || (b3 & 0xC0U) != 0x80U) {
                    return std::nullopt;
                }
                const auto cp = static_cast<char32_t>(
                    ((b0 & 0x07U) << 18U) | ((b1 & 0x3FU) << 12U) | ((b2 & 0x3FU) << 6U)
                    | (b3 & 0x3FU)
                );
                return (cp >= 0x10000U && cp <= 0x10FFFFU) ? std::optional<char32_t>(cp)
                                                           : std::nullopt;
            }
            return std::nullopt;
        }
    } // namespace

    class HarfBuzzTextLayoutBackend::Impl {
    public:
        struct BidiRun {
            std::size_t offset = 0;
            std::size_t length = 0;
            FriBidiLevel level = 0;

            [[nodiscard]] auto right_to_left() const -> bool {
                return (level & 1U) != 0;
            }
        };

        struct BidiRuns {
            std::vector<BidiRun> visual;
            bool paragraph_right_to_left = false;
        };

        struct BidiParagraph {
            std::vector<foundation::utf8::DecodedCodepoint> decoded;
            std::vector<FriBidiCharType> types;
            std::vector<FriBidiLevel> levels;
            FriBidiParType base_direction = FRIBIDI_PAR_LTR;
            bool simple_ltr = false;
        };

        struct ClusterRange {
            std::size_t offset = 0;
            std::size_t length = 0;
            float width = 0.0F;
        };

        struct FontRange {
            std::size_t offset = 0;
            std::size_t length = 0;
            std::size_t font_index = 0;
            bool supported = true;
        };

        struct FontChoice {
            std::size_t index = 0;
            bool supported = false;
        };

        struct FontSlot {
            std::shared_ptr<FreeTypeFontFace> face;
            hb_font_t* font = nullptr;
            mutable FT_UInt last_pixel_height = 0;
        };

        Impl(
            std::shared_ptr<FreeTypeFontFace> primary,
            std::vector<std::shared_ptr<FreeTypeFontFace>> fallbacks,
            std::vector<FontSynthesis> synthesis
        ):
            scratch_buffer(hb_buffer_create()) {
            if (!primary) {
                hb_buffer_destroy(scratch_buffer);
                scratch_buffer = nullptr;
                throw std::invalid_argument("HarfBuzzTextLayoutBackend requires a font face");
            }
            if (synthesis.empty()) {
                synthesis.resize(fallbacks.size() + 1);
            }
            if (synthesis.size() != fallbacks.size() + 1) {
                hb_buffer_destroy(scratch_buffer);
                scratch_buffer = nullptr;
                throw std::invalid_argument(
                    "HarfBuzzTextLayoutBackend synthesis count must match font count"
                );
            }
            add_font(std::move(primary), synthesis.front());
            for (std::size_t index = 0; index < fallbacks.size(); ++index) {
                auto& fallback = fallbacks[index];
                if (!fallback) {
                    hb_buffer_destroy(scratch_buffer);
                    scratch_buffer = nullptr;
                    throw std::invalid_argument("HarfBuzzTextLayoutBackend fallback face is null");
                }
                add_font(std::move(fallback), synthesis[index + 1]);
            }
        }

        ~Impl() {
            if (scratch_buffer != nullptr) {
                hb_buffer_destroy(scratch_buffer);
            }
            for (const auto& slot: fonts) {
                hb_font_destroy(slot.font);
            }
        }

        void add_font(std::shared_ptr<FreeTypeFontFace> face, FontSynthesis synthesis) {
            auto* font =
                hb_ft_font_create_referenced(static_cast<FT_Face>(face->native_face_handle()));
            if (font == nullptr) {
                throw std::runtime_error("Failed to create HarfBuzz font from FreeType face");
            }
            if (synthesis.bold) {
                // `in_place=false` widens advances by the same em fraction the FreeType outline
                // emboldening adds, so shaped positions stay aligned with the wider bitmaps.
                hb_font_set_synthetic_bold(font, synthesis.bold_em, synthesis.bold_em, false);
            }
            fonts.push_back(FontSlot {.face = std::move(face), .font = font});
        }

        [[nodiscard]] auto primary_metrics(float pixel_size) const -> FontMetrics {
            auto result = fonts.front().face->metrics(pixel_size);
            result.line_height = std::max(result.line_height, result.ascender - result.descender);
            return result;
        }

        [[nodiscard]] auto combined_metrics(float pixel_size) const -> FontMetrics {
            auto result = primary_metrics(pixel_size);
            for (std::size_t index = 1; index < fonts.size(); ++index) {
                const auto current = fonts[index].face->metrics(pixel_size);
                result.ascender = std::max(result.ascender, current.ascender);
                result.descender = std::min(result.descender, current.descender);
                result.line_height = std::max(result.line_height, current.line_height);
            }
            result.line_height = std::max(result.line_height, result.ascender - result.descender);
            return result;
        }

        [[nodiscard]] auto shape_line(
            std::string_view text,
            std::size_t source_offset,
            std::size_t source_length,
            float pixel_size,
            float line_height,
            float baseline,
            std::optional<bool> right_to_left = std::nullopt,
            std::size_t font_index = 0
        ) const -> TextLayoutLine {
            if (text.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                throw std::length_error("Text line is too large for HarfBuzz");
            }

            const auto& slot = fonts.at(font_index);
            const auto target_height = static_cast<FT_UInt>(std::max(1.0F, std::round(pixel_size)));
            (void)slot.face->metrics(pixel_size);
            if (slot.last_pixel_height != target_height) {
                hb_ft_font_changed(slot.font);
                slot.last_pixel_height = target_height;
            }

            hb_buffer_t* buffer = scratch_buffer;
            hb_buffer_clear_contents(buffer);
            hb_buffer_add_utf8(
                buffer,
                text.data(),
                static_cast<int>(text.size()),
                0,
                static_cast<int>(text.size())
            );
            hb_buffer_set_cluster_level(buffer, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
            if (right_to_left.has_value()) {
                hb_buffer_set_direction(
                    buffer,
                    *right_to_left ? HB_DIRECTION_RTL : HB_DIRECTION_LTR
                );
            }
            hb_buffer_guess_segment_properties(buffer);
            const auto direction = hb_buffer_get_direction(buffer);
            hb_shape(slot.font, buffer, nullptr, 0);

            unsigned int glyph_count = 0;
            const auto* infos = hb_buffer_get_glyph_infos(buffer, &glyph_count);
            const auto* positions = hb_buffer_get_glyph_positions(buffer, &glyph_count);

            TextLayoutLine line {
                .text_offset = source_offset,
                .text_length = source_length,
                .size = foundation::NanSize(0.0F, line_height),
                .baseline = baseline,
                .right_to_left = HB_DIRECTION_IS_BACKWARD(direction),
            };
            line.glyphs.reserve(glyph_count);

            float width = 0.0F;
            for (unsigned int index = 0; index < glyph_count; ++index) {
                const float advance = pixels(positions[index].x_advance);
                line.glyphs.push_back(
                    TextLayoutLine::Glyph {
                        .glyph_index = infos[index].codepoint,
                        .font_index = font_index,
                        .cluster = source_offset
                            + std::min<std::size_t>(infos[index].cluster, source_length),
                        .x_advance = advance,
                        .y_advance = pixels(positions[index].y_advance),
                        .x_offset = pixels(positions[index].x_offset),
                        .y_offset = pixels(positions[index].y_offset),
                    }
                );
                width += advance;
            }
            line.missing_glyphs = std::ranges::any_of(line.glyphs, [](const auto& glyph) {
                return glyph.glyph_index == 0;
            });
            line.size = foundation::NanSize(std::abs(width), line_height);
            return line;
        }

        [[nodiscard]] auto analyze_bidi(
            std::string_view text,
            std::optional<bool> paragraph_right_to_left = std::nullopt
        ) const -> BidiParagraph {
            BidiParagraph result;
            result.base_direction = paragraph_right_to_left.has_value()
                ? (*paragraph_right_to_left ? FRIBIDI_PAR_RTL : FRIBIDI_PAR_LTR)
                : FRIBIDI_PAR_ON;
            if (text.empty()) {
                return result;
            }

            // 纯 LTR 段落（无 RTL/双向控制字符且未强制 RTL）：跳过 FriBidi 分配与重排。
            if (!paragraph_right_to_left.value_or(false)) {
                bool needs_bidi = false;
                for (std::size_t i = 0; i < text.size();) {
                    const auto b0 = static_cast<unsigned char>(text[i]);
                    if (b0 < 0x80U) {
                        ++i;
                        continue;
                    }
                    std::size_t len = 1;
                    if ((b0 & 0xE0U) == 0xC0U) {
                        len = 2;
                    }
                    else if ((b0 & 0xF0U) == 0xE0U) {
                        len = 3;
                    }
                    else if ((b0 & 0xF8U) == 0xF0U) {
                        len = 4;
                    }
                    if (i + len > text.size()) {
                        needs_bidi = true;
                        break;
                    }
                    const auto cp = decode_single_codepoint(text.substr(i, len));
                    if (!cp.has_value() || may_require_bidi(*cp)) {
                        needs_bidi = true;
                        break;
                    }
                    i += len;
                }
                if (!needs_bidi) {
                    result.base_direction = FRIBIDI_PAR_LTR;
                    result.simple_ltr = true;
                    return result;
                }
            }

            result.decoded = foundation::utf8::decode(text);
            if (result.decoded.empty()) {
                return result;
            }
            if (result.decoded.size()
                > static_cast<std::size_t>(std::numeric_limits<FriBidiStrIndex>::max()))
            {
                throw std::length_error("Text line is too large for FriBidi");
            }

            std::vector<FriBidiChar> codepoints;
            codepoints.reserve(result.decoded.size());
            for (const auto& codepoint: result.decoded) {
                codepoints.push_back(static_cast<FriBidiChar>(codepoint.value));
            }

            result.types.resize(result.decoded.size());
            std::vector<FriBidiBracketType> brackets(result.decoded.size());
            result.levels.resize(result.decoded.size());
            const auto length = static_cast<FriBidiStrIndex>(result.decoded.size());
            fribidi_get_bidi_types(codepoints.data(), length, result.types.data());
            fribidi_get_bracket_types(
                codepoints.data(),
                length,
                result.types.data(),
                brackets.data()
            );
            if (fribidi_get_par_embedding_levels_ex(
                    result.types.data(),
                    brackets.data(),
                    length,
                    &result.base_direction,
                    result.levels.data()
                )
                == 0)
            {
                throw std::runtime_error("FriBidi failed to resolve paragraph embedding levels");
            }
            return result;
        }

        [[nodiscard]] auto bidi_runs(
            const BidiParagraph& paragraph,
            std::string_view text,
            std::size_t line_offset,
            std::size_t line_length
        ) const -> BidiRuns {
            if (line_length == 0) {
                return {
                    .visual = {},
                    .paragraph_right_to_left = FRIBIDI_IS_RTL(paragraph.base_direction) != 0,
                };
            }
            if (paragraph.simple_ltr) {
                return {
                    .visual =
                        {
                            BidiRun {
                                .offset = line_offset,
                                .length = line_length,
                                .level = 0,
                            },
                        },
                    .paragraph_right_to_left = false,
                };
            }
            if (paragraph.decoded.empty()) {
                return {
                    .visual = {},
                    .paragraph_right_to_left = FRIBIDI_IS_RTL(paragraph.base_direction) != 0,
                };
            }

            const auto first_codepoint = std::ranges::lower_bound(
                paragraph.decoded,
                line_offset,
                {},
                &foundation::utf8::DecodedCodepoint::byte_offset
            );
            const auto last_codepoint = std::ranges::lower_bound(
                paragraph.decoded,
                line_offset + line_length,
                {},
                &foundation::utf8::DecodedCodepoint::byte_offset
            );
            const auto first_index =
                static_cast<std::size_t>(first_codepoint - paragraph.decoded.begin());
            const auto last_index =
                static_cast<std::size_t>(last_codepoint - paragraph.decoded.begin());
            const auto line_codepoints = last_index - first_index;
            if (line_codepoints == 0) {
                return {
                    .visual = {},
                    .paragraph_right_to_left = FRIBIDI_IS_RTL(paragraph.base_direction) != 0,
                };
            }

            auto levels = paragraph.levels;
            std::vector<FriBidiStrIndex> visual_to_logical(paragraph.decoded.size());
            std::iota(visual_to_logical.begin(), visual_to_logical.end(), 0);
            if (fribidi_reorder_line(
                    FRIBIDI_FLAGS_DEFAULT,
                    paragraph.types.data(),
                    static_cast<FriBidiStrIndex>(line_codepoints),
                    static_cast<FriBidiStrIndex>(first_index),
                    paragraph.base_direction,
                    levels.data(),
                    nullptr,
                    visual_to_logical.data()
                )
                == 0)
            {
                throw std::runtime_error("FriBidi failed to reorder paragraph line");
            }
            std::vector<std::size_t> logical_to_visual(paragraph.decoded.size());
            for (std::size_t visual = 0; visual < visual_to_logical.size(); ++visual) {
                logical_to_visual[static_cast<std::size_t>(visual_to_logical[visual])] = visual;
            }

            std::vector<BidiRun> logical;
            std::size_t begin = first_index;
            while (begin < last_index) {
                std::size_t end = begin + 1;
                while (end < last_index && levels[end] == levels[begin]) {
                    ++end;
                }
                const auto byte_begin = paragraph.decoded[begin].byte_offset;
                const auto byte_end = end < paragraph.decoded.size()
                    ? paragraph.decoded[end].byte_offset
                    : text.size();
                logical.push_back(
                    BidiRun {
                        .offset = byte_begin,
                        .length = byte_end - byte_begin,
                        .level = levels[begin],
                    }
                );
                begin = end;
            }

            const auto visual_start = [&](const BidiRun& run) {
                const auto first = std::ranges::lower_bound(
                    paragraph.decoded,
                    run.offset,
                    {},
                    &foundation::utf8::DecodedCodepoint::byte_offset
                );
                const auto last = std::ranges::lower_bound(
                    paragraph.decoded,
                    run.offset + run.length,
                    {},
                    &foundation::utf8::DecodedCodepoint::byte_offset
                );
                std::size_t result = paragraph.decoded.size();
                for (auto current = first; current != last; ++current) {
                    const auto index =
                        static_cast<std::size_t>(current - paragraph.decoded.begin());
                    result = std::min(result, logical_to_visual[index]);
                }
                return result;
            };
            std::ranges::stable_sort(logical, [&](const BidiRun& lhs, const BidiRun& rhs) {
                return visual_start(lhs) < visual_start(rhs);
            });

            return {
                .visual = std::move(logical),
                .paragraph_right_to_left = FRIBIDI_IS_RTL(paragraph.base_direction) != 0,
            };
        }

        [[nodiscard]] auto bidi_runs(
            std::string_view text,
            std::optional<bool> paragraph_right_to_left = std::nullopt
        ) const -> BidiRuns {
            const auto paragraph = analyze_bidi(text, paragraph_right_to_left);
            return bidi_runs(paragraph, text, 0, text.size());
        }

        [[nodiscard]] auto
        font_for_text(std::string_view text, float pixel_size, bool right_to_left) const
            -> FontChoice {
            // 单码点簇（绝大多数 ASCII 与 CJK 字符）直接内联解码并查单码点字体缓存，
            // 避免逐字 vector 分配与 hb_shape() 调用；多码点簇仍走完整整形优选。
            if (const auto single_cp = decode_single_codepoint(text); single_cp.has_value()) {
                const char32_t cp = *single_cp;
                if (const auto cached = single_cp_font_cache_.find(cp);
                    cached != single_cp_font_cache_.end())
                {
                    return cached->second;
                }
                const bool default_ignorable = cp == U'\u200C' || cp == U'\u200D'
                    || (cp >= U'\uFE00' && cp <= U'\uFE0F')
                    || (cp >= U'\U000E0100' && cp <= U'\U000E01EF');
                FontChoice resolved {.index = 0, .supported = default_ignorable};
                if (!default_ignorable) {
                    for (std::size_t font_index = 0; font_index < fonts.size(); ++font_index) {
                        if (fonts[font_index].face->glyph_index(cp) != 0) {
                            resolved = FontChoice {.index = font_index, .supported = true};
                            break;
                        }
                    }
                }
                if (single_cp_font_cache_.size() >= kSingleCpFontCacheLimit) {
                    single_cp_font_cache_.clear();
                }
                single_cp_font_cache_.emplace(cp, resolved);
                return resolved;
            }
            const auto decoded = foundation::utf8::decode(text);
            const bool has_zwj = std::ranges::any_of(decoded, [](const auto& codepoint) {
                return codepoint.value == U'\u200D';
            });
            std::optional<std::size_t> best_font;
            std::size_t best_glyph_count = std::numeric_limits<std::size_t>::max();
            for (std::size_t font_index = 0; font_index < fonts.size(); ++font_index) {
                bool supported = true;
                for (std::size_t index = 0; index < decoded.size(); ++index) {
                    const auto& codepoint = decoded[index];
                    const bool default_ignorable = codepoint.value == U'\u200C'
                        || codepoint.value == U'\u200D'
                        || (codepoint.value >= U'\uFE00' && codepoint.value <= U'\uFE0F')
                        || (codepoint.value >= U'\U000E0100' && codepoint.value <= U'\U000E01EF');
                    supported = supported
                        && (default_ignorable
                            || fonts[font_index].face->glyph_index(codepoint.value) != 0);

                    const bool variation_selector =
                        (codepoint.value >= U'\uFE00' && codepoint.value <= U'\uFE0F')
                        || (codepoint.value >= U'\U000E0100' && codepoint.value <= U'\U000E01EF');
                    if (supported && variation_selector && index > 0) {
                        hb_codepoint_t variation_glyph = 0;
                        supported = hb_font_get_variation_glyph(
                                        fonts[font_index].font,
                                        static_cast<hb_codepoint_t>(decoded[index - 1].value),
                                        static_cast<hb_codepoint_t>(codepoint.value),
                                        &variation_glyph
                                    )
                            != 0;
                    }
                }
                if (!supported) {
                    continue;
                }

                const auto shaped = shape_line(
                    text,
                    0,
                    text.size(),
                    pixel_size,
                    pixel_size * 1.2F,
                    pixel_size,
                    right_to_left,
                    font_index
                );
                const bool has_missing = std::ranges::any_of(shaped.glyphs, [](const auto& glyph) {
                    return glyph.glyph_index == 0;
                });
                if (has_missing) {
                    continue;
                }
                if (!has_zwj) {
                    return {.index = font_index, .supported = true};
                }
                if (shaped.glyphs.size() < best_glyph_count) {
                    best_font = font_index;
                    best_glyph_count = shaped.glyphs.size();
                }
            }
            return best_font.has_value() ? FontChoice {.index = *best_font, .supported = true}
                                         : FontChoice {.index = 0, .supported = false};
        }

        [[nodiscard]] auto shape_fallback_run(
            std::string_view text,
            std::size_t source_offset,
            float pixel_size,
            float line_height,
            float baseline,
            bool right_to_left
        ) const -> TextLayoutLine {
            if (fonts.size() == 1 || text.empty()) {
                return shape_line(
                    text,
                    source_offset,
                    text.size(),
                    pixel_size,
                    line_height,
                    baseline,
                    right_to_left,
                    0
                );
            }

            std::vector<FontRange> ranges;
            std::size_t grapheme_offset = 0;
            while (grapheme_offset < text.size()) {
                const std::size_t grapheme_end =
                    foundation::utf8::next_grapheme_boundary(text, grapheme_offset);
                const std::size_t grapheme_length = grapheme_end - grapheme_offset;
                const auto choice = font_for_text(
                    text.substr(grapheme_offset, grapheme_length),
                    pixel_size,
                    right_to_left
                );
                const auto absolute_offset = source_offset + grapheme_offset;
                if (!ranges.empty() && ranges.back().font_index == choice.index
                    && ranges.back().supported == choice.supported
                    && ranges.back().offset + ranges.back().length == absolute_offset)
                {
                    ranges.back().length += grapheme_length;
                }
                else {
                    ranges.push_back(
                        FontRange {
                            .offset = absolute_offset,
                            .length = grapheme_length,
                            .font_index = choice.index,
                            .supported = choice.supported,
                        }
                    );
                }
                grapheme_offset = grapheme_end;
            }
            if (right_to_left) {
                std::ranges::reverse(ranges);
            }

            TextLayoutLine result {
                .text_offset = source_offset,
                .text_length = text.size(),
                .size = foundation::NanSize(0.0F, line_height),
                .baseline = baseline,
                .right_to_left = right_to_left,
            };
            float width = 0.0F;
            for (const auto& range: ranges) {
                const auto relative_offset = range.offset - source_offset;
                auto shaped = shape_line(
                    text.substr(relative_offset, range.length),
                    range.offset,
                    range.length,
                    pixel_size,
                    line_height,
                    baseline,
                    right_to_left,
                    range.font_index
                );
                width += shaped.size.get_width();
                result.missing_glyphs =
                    result.missing_glyphs || !range.supported || shaped.missing_glyphs;
                for (auto& glyph: shaped.glyphs) {
                    result.glyphs.push_back(std::move(glyph));
                }
            }
            result.size = foundation::NanSize(width, line_height);
            return result;
        }

        static void append_run_caret_stops(
            TextLayoutLine& line,
            const TextLayoutLine& shaped,
            const std::size_t source_begin,
            const std::size_t source_end,
            const bool right_to_left,
            const float visual_origin
        ) {
            std::vector<std::size_t> cluster_starts;
            for (const auto& glyph: shaped.glyphs) {
                if (glyph.cluster >= source_begin && glyph.cluster < source_end) {
                    cluster_starts.push_back(glyph.cluster);
                }
            }
            std::ranges::sort(cluster_starts);
            const auto unique_end = std::ranges::unique(cluster_starts).begin();
            cluster_starts.erase(unique_end, cluster_starts.end());

            float pen = visual_origin;
            std::size_t glyph_index = 0;
            while (glyph_index < shaped.glyphs.size()) {
                const auto cluster = shaped.glyphs[glyph_index].cluster;
                const float cluster_start_x = pen;
                do {
                    pen += shaped.glyphs[glyph_index].x_advance;
                    ++glyph_index;
                } while (glyph_index < shaped.glyphs.size()
                         && shaped.glyphs[glyph_index].cluster == cluster);

                if (cluster < source_begin || cluster >= source_end) {
                    continue;
                }
                const auto next = std::ranges::upper_bound(cluster_starts, cluster);
                const auto cluster_end = next == cluster_starts.end() ? source_end : *next;
                const float cluster_end_x = pen;
                line.caret_stops.push_back(
                    TextCaretStop {
                        .source_offset = cluster,
                        .x = right_to_left ? cluster_end_x : cluster_start_x,
                        .affinity = TextAffinity::downstream,
                    }
                );
                line.caret_stops.push_back(
                    TextCaretStop {
                        .source_offset = cluster_end,
                        .x = right_to_left ? cluster_start_x : cluster_end_x,
                        .affinity = TextAffinity::upstream,
                    }
                );
            }
        }

        static void normalize_caret_stops(TextLayoutLine& line) {
            if (line.caret_stops.empty()) {
                line.caret_stops.push_back(
                    TextCaretStop {
                        .source_offset = line.text_offset,
                    }
                );
                return;
            }

            // 去重语义：同一 `source_offset` 且 x 相差不超过 epsilon 的停靠点视为同一位置；
            // 先出现的胜出，`downstream` 覆盖 `upstream`。
            //
            // 原实现按 x 排序后，对**已收敛结果**做线性查找；这与停靠点数成 O(n²)：
            // 一行 5000 字时约有 1 万个停靠点，仅这一步就要数秒（见
            // docs/engineering/text_shaping_cost.md）。这里改为三趟 O(n log n)：
            //   1. 按 (source_offset, x) 排序，使同一 offset 的停靠点连续且组内保持 x 序；
            //   2. 逐组去重 —— 组内只需与**本组**已收敛项比较，这正是原条件
            //      `existing.source_offset == stop.source_offset` 的含义；
            //   3. 再按 x 排序，恢复公共契约（`front()`/`back()` 是左右端点）。
            // 处理顺序（组内 x 序、downstream 覆盖）与原实现逐项一致。
            std::ranges::sort(line.caret_stops, [](const auto& left, const auto& right) {
                if (left.source_offset != right.source_offset) {
                    return left.source_offset < right.source_offset;
                }
                return left.x < right.x;
            });

            std::vector<TextCaretStop> normalized;
            normalized.reserve(line.caret_stops.size());
            constexpr float epsilon = 0.001F;
            for (std::size_t begin = 0; begin < line.caret_stops.size();) {
                std::size_t end = begin;
                while (end < line.caret_stops.size()
                       && line.caret_stops[end].source_offset
                           == line.caret_stops[begin].source_offset)
                {
                    ++end;
                }
                const auto group_base = normalized.size();
                for (std::size_t index = begin; index < end; ++index) {
                    const auto& stop = line.caret_stops[index];
                    auto duplicate = group_base;
                    for (; duplicate < normalized.size(); ++duplicate) {
                        if (std::abs(normalized[duplicate].x - stop.x) <= epsilon) {
                            break;
                        }
                    }
                    if (duplicate == normalized.size()) {
                        normalized.push_back(stop);
                    }
                    else if (stop.affinity == TextAffinity::downstream) {
                        normalized[duplicate].affinity = stop.affinity;
                    }
                }
                begin = end;
            }

            std::ranges::stable_sort(normalized, [](const auto& left, const auto& right) {
                return left.x < right.x;
            });
            line.caret_stops = std::move(normalized);
        }

        [[nodiscard]] auto shape_analyzed_line(
            std::string_view paragraph_text,
            const BidiParagraph& paragraph,
            std::size_t line_offset,
            std::size_t line_length,
            std::size_t paragraph_source_offset,
            std::size_t output_source_length,
            float pixel_size,
            float line_height,
            float baseline,
            bool include_metadata = true
        ) const -> TextLayoutLine {
            const auto runs = bidi_runs(paragraph, paragraph_text, line_offset, line_length);
            const auto output_offset = paragraph_source_offset + line_offset;
            TextLayoutLine line {
                .text_offset = output_offset,
                .text_length = output_source_length,
                .visible_text = include_metadata
                    ? std::string(paragraph_text.substr(line_offset, line_length))
                    : std::string {},
                .size = foundation::NanSize(0.0F, line_height),
                .baseline = baseline,
                .right_to_left = runs.paragraph_right_to_left,
            };
            float width = 0.0F;
            for (const auto& run: runs.visual) {
                auto shaped = shape_fallback_run(
                    paragraph_text.substr(run.offset, run.length),
                    paragraph_source_offset + run.offset,
                    pixel_size,
                    line_height,
                    baseline,
                    run.right_to_left()
                );
                if (include_metadata) {
                    append_run_caret_stops(
                        line,
                        shaped,
                        paragraph_source_offset + run.offset,
                        std::min(
                            paragraph_source_offset + run.offset + run.length,
                            output_offset + output_source_length
                        ),
                        run.right_to_left(),
                        width
                    );
                }
                for (auto& glyph: shaped.glyphs) {
                    glyph.cluster = std::min(glyph.cluster, output_offset + output_source_length);
                    line.glyphs.push_back(std::move(glyph));
                }
                line.missing_glyphs = line.missing_glyphs || shaped.missing_glyphs;
                width += shaped.size.get_width();
            }
            if (include_metadata) {
                normalize_caret_stops(line);
            }
            line.size = foundation::NanSize(width, line_height);
            return line;
        }

        [[nodiscard]] auto shape_bidi_line(
            std::string_view text,
            std::size_t source_offset,
            std::size_t source_length,
            float pixel_size,
            float line_height,
            float baseline,
            std::optional<bool> paragraph_right_to_left = std::nullopt,
            bool include_metadata = true
        ) const -> TextLayoutLine {
            const auto paragraph = analyze_bidi(text, paragraph_right_to_left);
            return shape_analyzed_line(
                text,
                paragraph,
                0,
                text.size(),
                source_offset,
                source_length,
                pixel_size,
                line_height,
                baseline,
                include_metadata
            );
        }

        [[nodiscard]] auto clusters(const TextLayoutLine& line, std::size_t paragraph_end) const
            -> std::vector<ClusterRange> {
            std::vector<ClusterRange> result;
            if (line.glyphs.empty()) {
                return result;
            }

            std::vector<std::pair<std::size_t, float>> cluster_widths;
            cluster_widths.reserve(line.glyphs.size());
            for (const auto& glyph: line.glyphs) {
                cluster_widths.emplace_back(glyph.cluster, glyph.x_advance);
            }
            std::ranges::sort(cluster_widths, [](const auto& lhs, const auto& rhs) {
                return lhs.first < rhs.first;
            });

            std::vector<std::pair<std::size_t, float>> merged;
            merged.reserve(cluster_widths.size());
            for (const auto& [cluster, advance]: cluster_widths) {
                if (!merged.empty() && merged.back().first == cluster) {
                    merged.back().second += advance;
                }
                else {
                    merged.emplace_back(cluster, advance);
                }
            }

            result.reserve(merged.size());
            for (std::size_t index = 0; index < merged.size(); ++index) {
                const auto next =
                    index + 1 < merged.size() ? merged[index + 1].first : paragraph_end;
                result.push_back(
                    ClusterRange {
                        .offset = merged[index].first,
                        .length = next - merged[index].first,
                        .width = std::abs(merged[index].second),
                    }
                );
            }
            return result;
        }

        /// 把段落切成若干行（每行一个 ClusterRange）。
        ///
        /// 断行优先在**断行机会**处进行（空格/连字符之后，或 CJK 字符之后）：一行放不下
        /// 时回退到本行内最后一个机会，而不是把当前簇硬切下去 —— 否则英文会从单词中间
        /// 断开（`cont|inues`、`availa|ble`）。找不到机会时（超长单词、URL）才退回按簇断行。
        [[nodiscard]] auto wrapped_ranges(
            const TextLayoutLine& line,
            std::string_view paragraph,
            std::size_t paragraph_offset,
            std::size_t paragraph_end,
            float width_limit,
            float& wrap_floor,
            float& wrap_ceiling
        ) const -> std::vector<ClusterRange> {
            const auto shaped_clusters = clusters(line, paragraph_end);
            if (shaped_clusters.empty()) {
                return {
                    {.offset = line.text_offset,
                     .length = line.text_length,
                     .width = line.size.get_width()}
                };
            }

            // 某个簇的源文本（用于判定它之后能否断行）。cluster.length 对最后一个簇会
            // 延伸到段落末尾，这里夹到段落范围内。
            const auto cluster_text = [&](const ClusterRange& cluster) -> std::string_view {
                if (cluster.offset < paragraph_offset) {
                    return {};
                }
                const auto begin = cluster.offset - paragraph_offset;
                if (begin >= paragraph.size()) {
                    return {};
                }
                return paragraph.substr(begin, std::min(cluster.length, paragraph.size() - begin));
            };
            // [from, to] 两个簇之间的宽度和（重算被回退的那一小段）。
            const auto width_between = [&](std::size_t from, std::size_t to) {
                auto total = 0.0F;
                for (auto index = from; index <= to && index < shaped_clusters.size(); ++index) {
                    total += shaped_clusters[index].width;
                }
                return total;
            };
            const auto push_range =
                [&](std::vector<ClusterRange>& out, std::size_t start, std::size_t last) {
                    const auto& first = shaped_clusters[start];
                    const auto& tail = shaped_clusters[last];
                    const float range_width = width_between(start, last);
                    if (last > start) {
                        wrap_floor = std::max(wrap_floor, range_width);
                    }
                    out.push_back(
                        ClusterRange {
                            .offset = first.offset,
                            .length = tail.offset + tail.length - first.offset,
                            .width = range_width,
                        }
                    );
                };

            std::vector<ClusterRange> result;
            auto line_start = std::size_t {0};
            auto last_break = std::size_t {0};
            bool has_break = false;
            float line_width = 0.0F;

            for (std::size_t index = 0; index < shaped_clusters.size(); ++index) {
                const auto& cluster = shaped_clusters[index];
                if (line_width > 0.0F && line_width + cluster.width > width_limit) {
                    if (has_break && last_break >= line_start && last_break < index) {
                        // 回退到本行最后一个断行机会；当前行吸纳下一不可拆词元所需的总宽即为上界。
                        std::size_t next_unit_end = index;
                        while (next_unit_end + 1 < shaped_clusters.size()
                               && !break_opportunity_after(
                                   cluster_text(shaped_clusters[next_unit_end])
                               ))
                        {
                            ++next_unit_end;
                        }
                        wrap_ceiling =
                            std::min(wrap_ceiling, width_between(line_start, next_unit_end));
                        push_range(result, line_start, last_break);
                        line_start = last_break + 1;
                        line_width = 0.0F;
                        has_break = false;
                        index = last_break;
                        continue;
                    }
                    wrap_ceiling = std::min(wrap_ceiling, line_width + cluster.width);
                    push_range(result, line_start, index - 1);
                    line_start = index;
                    line_width = 0.0F;
                    has_break = false;
                }
                line_width += cluster.width;
                if (break_opportunity_after(cluster_text(cluster))) {
                    last_break = index;
                    has_break = true;
                }
            }
            if (line_start < shaped_clusters.size()) {
                push_range(result, line_start, shaped_clusters.size() - 1);
            }
            return result;
        }

        static constexpr std::size_t kSingleCpFontCacheLimit = 4096;

        std::vector<FontSlot> fonts;
        hb_buffer_t* scratch_buffer = nullptr;
        mutable std::unordered_map<char32_t, FontChoice> single_cp_font_cache_;
    };

    HarfBuzzTextLayoutBackend::HarfBuzzTextLayoutBackend(
        std::shared_ptr<FreeTypeFontFace> face,
        FontSynthesis synthesis
    ):
        HarfBuzzTextLayoutBackend(std::move(face), {}, {synthesis}) {}

    HarfBuzzTextLayoutBackend::HarfBuzzTextLayoutBackend(
        std::shared_ptr<FreeTypeFontFace> primary,
        std::vector<std::shared_ptr<FreeTypeFontFace>> fallbacks,
        std::vector<FontSynthesis> synthesis
    ):
        impl_(
            std::make_unique<Impl>(std::move(primary), std::move(fallbacks), std::move(synthesis))
        ) {}

    HarfBuzzTextLayoutBackend::~HarfBuzzTextLayoutBackend() = default;

    auto HarfBuzzTextLayoutBackend::layout(TextLayoutInput input) const -> TextLayoutResult {
        const bool has_width_limit =
            std::isfinite(input.constraints.max_width) && input.constraints.max_width >= 0.0F;
        const float width_limit =
            has_width_limit ? input.constraints.max_width : std::numeric_limits<float>::infinity();

        const float font_size = std::max(1.0F, input.style.font_size);

        const bool explicit_line_height = input.style.line_height > 0.0F;
        // TextStyle carries an explicit multiplier when a theme/author leading wins; anchor its
        // baseline to the primary font strut with symmetric half-leading (CSS/Skia/Flutter model)
        // so dormant fallback faces cannot shift unrelated lines downward or clip descenders.
        // When line_height is automatic (0), keep combined fallback metrics so auto-sized lines
        // accommodate fallback scripts, while still centering any line gap with half-leading.
        const auto metrics = explicit_line_height ? impl_->primary_metrics(font_size)
                                                  : impl_->combined_metrics(font_size);
        const float line_height = explicit_line_height
            ? font_size * input.style.line_height
            : (metrics.line_height > 0.0F ? metrics.line_height : font_size * 1.2F);
        const float baseline = (line_height + metrics.ascender + metrics.descender) * 0.5F;
        const bool wrapping = input.style.wrap == theme::TextWrap::wrap;
        const bool wrap_ellipsis =
            wrapping && input.style.overflow == theme::TextOverflow::ellipsis;
        const auto max_lines = input.style.max_lines > 0
            ? static_cast<std::size_t>(input.style.max_lines)
            : std::numeric_limits<std::size_t>::max();
        // Compare with the same product used by result.size. Dividing an exact fit back
        // by a fractional line height can round down to one line too few.
        const auto fits_lines = [&](std::size_t count) {
            return count == 1
                || (wrapping && count <= max_lines
                    && (!wrap_ellipsis || !std::isfinite(input.constraints.max_height)
                        || line_height * static_cast<float>(count)
                            <= input.constraints.max_height));
        };

        const auto ellipsize_line = [&](TextLayoutLine& line,
                                        const std::string_view source_slice,
                                        const bool trim_trailing_spaces) {
            const bool rtl = line.right_to_left;
            const std::size_t line_offset = line.text_offset;
            const auto reshape = [&](std::size_t length) {
                auto visible = std::string(source_slice.substr(0, length));
                visible += "...";
                return impl_->shape_bidi_line(
                    visible,
                    line_offset,
                    length,
                    font_size,
                    line_height,
                    baseline,
                    rtl
                );
            };
            const auto trim = [=](std::size_t length) {
                while (trim_trailing_spaces && length > 0 && source_slice[length - 1] == ' ') {
                    --length;
                }
                return length;
            };
            if (!has_width_limit) {
                line = reshape(trim(source_slice.size()));
                return;
            }

            auto dots = reshape(0);
            const float budget = width_limit - dots.size.get_width();
            if (budget < 0.0F) {
                line = impl_->shape_bidi_line(
                    {},
                    line_offset,
                    0,
                    font_size,
                    line_height,
                    baseline,
                    rtl
                );
                return;
            }
            const auto clusters = impl_->clusters(line, line_offset + source_slice.size());
            float width = 0.0F;
            std::size_t fitted = 0;
            while (fitted < clusters.size() && width + clusters[fitted].width <= budget) {
                width += clusters[fitted].width;
                ++fitted;
            }
            // Removing a kerning partner or ending an Arabic joining sequence can widen
            // the retained prefix. Back off by whole source clusters until it actually fits.
            while (fitted > 0) {
                const auto& last = clusters[--fitted];
                const auto length = trim(last.offset + last.length - line_offset);
                if (length == 0) {
                    break;
                }
                auto candidate = reshape(length);
                if (candidate.size.get_width() <= width_limit) {
                    line = std::move(candidate);
                    return;
                }
            }
            line = std::move(dots);
        };

        TextLayoutResult result;
        result.font_size = font_size;
        result.baseline = baseline;
        const bool track_wrap_width_range = wrapping && has_width_limit;
        bool can_certify_wrap_range = track_wrap_width_range && !wrap_ellipsis;
        float wrap_floor = 0.0F;
        float wrap_ceiling = std::numeric_limits<float>::infinity();
        bool wrapped_truncated = false;
        bool last_line_ellipsized = false;

        std::size_t offset = 0;
        bool pending_empty_line = input.text.empty();
        while ((offset < input.text.size() || pending_empty_line)
               && fits_lines(result.lines.size() + 1))
        {
            const auto newline = input.text.find('\n', offset);
            const auto paragraph_len =
                newline == std::string_view::npos ? std::string_view::npos : newline - offset;
            auto paragraph = input.text.substr(offset, paragraph_len);
            if (newline != std::string_view::npos && paragraph.ends_with('\r')) {
                paragraph.remove_suffix(1);
            }
            const auto end = offset + paragraph.size();
            const auto bidi_paragraph = impl_->analyze_bidi(paragraph);
            if (!paragraph.empty()
                && (!bidi_paragraph.simple_ltr
                    || paragraph.find("\xC2\xAD") != std::string_view::npos))
            {
                can_certify_wrap_range = false;
            }
            const bool defer_paragraph_metadata =
                track_wrap_width_range && bidi_paragraph.simple_ltr;
            auto shaped = impl_->shape_analyzed_line(
                paragraph,
                bidi_paragraph,
                0,
                paragraph.size(),
                offset,
                paragraph.size(),
                font_size,
                line_height,
                baseline,
                !defer_paragraph_metadata
            );

            if (track_wrap_width_range && shaped.size.get_width() > width_limit) {
                wrap_ceiling = std::min(wrap_ceiling, shaped.size.get_width());
                const auto ranges = impl_->wrapped_ranges(
                    shaped,
                    paragraph,
                    offset,
                    end,
                    width_limit,
                    wrap_floor,
                    wrap_ceiling
                );
                for (std::size_t range_index = 0;
                     range_index < ranges.size() && fits_lines(result.lines.size() + 1);
                     ++range_index)
                {
                    const auto& range = ranges[range_index];
                    const auto relative_offset = range.offset - offset;
                    auto line = impl_->shape_analyzed_line(
                        paragraph,
                        bidi_paragraph,
                        relative_offset,
                        range.length,
                        offset,
                        range.length,
                        font_size,
                        line_height,
                        baseline
                    );
                    bool line_ellipsized = false;
                    if (line.size.get_width() > width_limit) {
                        result.overflowed = true;
                        wrap_ceiling = std::min(wrap_ceiling, line.size.get_width());
                        // An indivisible oversized cluster stays on its own line for clipping.
                        // Only reshape here if the line grew past the limit after breaking.
                        if (wrap_ellipsis && range.width <= width_limit) {
                            ellipsize_line(
                                line,
                                paragraph.substr(relative_offset, range.length),
                                true
                            );
                            line_ellipsized = true;
                        }
                    }
                    else {
                        wrap_floor = std::max(wrap_floor, line.size.get_width());
                    }
                    result.lines.push_back(std::move(line));
                    last_line_ellipsized = line_ellipsized;
                    if (range_index + 1 < ranges.size() && !fits_lines(result.lines.size() + 1)) {
                        result.overflowed = true;
                        wrapped_truncated = true;
                    }
                }
            }
            else {
                if (track_wrap_width_range) {
                    wrap_floor = std::max(wrap_floor, shaped.size.get_width());
                }
                if (defer_paragraph_metadata) {
                    shaped.visible_text = std::string(paragraph);
                    Impl::append_run_caret_stops(
                        shaped,
                        shaped,
                        offset,
                        offset + paragraph.size(),
                        false,
                        0.0F
                    );
                    Impl::normalize_caret_stops(shaped);
                }
                bool line_ellipsized = false;
                if (has_width_limit && shaped.size.get_width() > width_limit) {
                    result.overflowed = true;
                    if (input.style.overflow == theme::TextOverflow::ellipsis) {
                        ellipsize_line(shaped, paragraph, false);
                        line_ellipsized = true;
                    }
                }
                result.lines.push_back(std::move(shaped));
                last_line_ellipsized = line_ellipsized;
            }

            offset = newline == std::string_view::npos ? input.text.size() : newline + 1;
            pending_empty_line = newline != std::string_view::npos && offset == input.text.size();
        }

        const bool has_trailing_text = offset < input.text.size() || pending_empty_line;
        if (wrap_ellipsis && (wrapped_truncated || has_trailing_text) && !result.lines.empty()
            && !last_line_ellipsized)
        {
            auto& last = result.lines.back();
            ellipsize_line(last, input.text.substr(last.text_offset, last.text_length), true);
        }

        float width = 0.0F;
        for (const auto& line: result.lines) {
            width = std::max(width, line.size.get_width());
            result.missing_glyphs = result.missing_glyphs || line.missing_glyphs;
        }
        if (has_width_limit && width > width_limit) {
            result.overflowed = true;
        }
        result.overflowed = result.overflowed || has_trailing_text;
        if (can_certify_wrap_range && wrap_floor < wrap_ceiling) {
            result.wrap_width_floor = wrap_floor;
            result.wrap_width_ceiling = wrap_ceiling;
        }
        result.size = input.constraints.constrain(
            foundation::NanSize(width, line_height * static_cast<float>(result.lines.size()))
        );
        return result;
    }

    auto HarfBuzzTextLayoutBackend::font_face() const -> const std::shared_ptr<FreeTypeFontFace>& {
        return impl_->fonts.front().face;
    }

    auto HarfBuzzTextLayoutBackend::font_face(std::size_t index) const
        -> const std::shared_ptr<FreeTypeFontFace>& {
        return impl_->fonts.at(index).face;
    }

    auto HarfBuzzTextLayoutBackend::font_count() const -> std::size_t {
        return impl_->fonts.size();
    }

} // namespace nandina::text
