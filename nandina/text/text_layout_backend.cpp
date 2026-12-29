//
// text/text_layout_backend — deterministic fallback implementation.
//

#include "text_layout_backend.hpp"

#include "line_break.hpp"

#include "../foundation/utf8.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace nandina::text
{
    namespace
    {
        [[nodiscard]] auto estimated_width(std::size_t count, float font_size) -> float {
            return static_cast<float>(count) * font_size * 0.56F;
        }

        [[nodiscard]] auto estimated_text_width(std::string_view text, float font_size) -> float {
            return estimated_width(foundation::utf8::grapheme_ranges(text).size(), font_size);
        }

        /// 逐簇推进用 foundation 的非分配入口。原实现每次都对整段剩余文本重新分段
        /// （`grapheme_ranges(text.substr(offset))`），在整段文本上是 O(n²)，而且每次都要
        /// 分配一个 vector：5000 字的页面构建因此要数秒。见 docs/engineering/text_shaping_cost.md。
        using foundation::utf8::next_grapheme_boundary;

        [[nodiscard]] auto caret_stops_for(
            const std::string_view source,
            const std::size_t source_offset,
            const float font_size
        ) -> std::vector<TextCaretStop> {
            std::vector<TextCaretStop> stops;
            stops.push_back(
                TextCaretStop {
                    .source_offset = source_offset,
                    .x = 0.0F,
                    .affinity = TextAffinity::downstream,
                }
            );
            for (const auto& grapheme: foundation::utf8::grapheme_ranges(source)) {
                stops.push_back(
                    TextCaretStop {
                        .source_offset = source_offset + grapheme.offset + grapheme.length,
                        .x = estimated_width(stops.size(), font_size),
                        .affinity = TextAffinity::upstream,
                    }
                );
            }
            return stops;
        }

        // 用与测量相同的乘法判断边界。先减去省略号宽度再除以字宽会少算恰好放下的簇。
        [[nodiscard]] auto
        ellipsize(std::string_view& source, float font_size, float width, bool trim_spaces)
            -> std::string {
            constexpr std::string_view dots = "...";
            if (estimated_width(dots.size(), font_size) > width) {
                source = {};
                return {};
            }
            std::size_t end = 0;
            for (std::size_t count = 1;
                 end < source.size() && estimated_width(count + dots.size(), font_size) <= width;
                 ++count)
            {
                end = next_grapheme_boundary(source, end);
            }
            source = source.substr(0, end);
            while (trim_spaces && source.ends_with(' ')) {
                source.remove_suffix(1);
            }
            return std::string(source) + std::string(dots);
        }

        [[nodiscard]] auto newline_bytes(std::string_view text, std::size_t offset) -> std::size_t {
            const auto rest = text.substr(offset);
            if (rest.starts_with("\r\n")) {
                return 2;
            }
            return rest.starts_with('\n') ? 1 : 0;
        }

        class DeterministicTextLayoutBackend final: public ITextLayoutBackend {
        public:
            [[nodiscard]] auto layout(TextLayoutInput input) const -> TextLayoutResult override {
                TextLayoutResult result;
                result.font_size = input.style.font_size;

                const bool has_width_limit = std::isfinite(input.constraints.max_width)
                    && input.constraints.max_width >= 0.0F;
                const float width_limit = has_width_limit ? input.constraints.max_width
                                                          : std::numeric_limits<float>::infinity();
                const float line_height = result.font_size
                    * (input.style.line_height > 0.0F ? input.style.line_height : 1.2F);
                // Synthetic fallback font metrics: ascender = 1.0 * em, descender = -0.2 * em,
                // so default 1.2x line_height keeps baseline == font_size while custom leading
                // splits extra/deficit space symmetrically via half-leading.
                result.baseline = (line_height + result.font_size * 0.8F) * 0.5F;

                if (input.style.wrap == theme::TextWrap::wrap) {
                    const std::size_t style_max_lines = input.style.max_lines > 0
                        ? static_cast<std::size_t>(input.style.max_lines)
                        : std::numeric_limits<std::size_t>::max();
                    const bool ellipsis = input.style.overflow == theme::TextOverflow::ellipsis;
                    // 用与结果高度相同的乘法比较，避免整行高度除回行数时向下舍入。
                    const auto fits_lines = [&](std::size_t count) {
                        return count <= style_max_lines
                            && (!ellipsis || count == 1
                                || !std::isfinite(input.constraints.max_height)
                                || line_height * static_cast<float>(count)
                                    <= input.constraints.max_height);
                    };

                    std::size_t offset = 0;
                    bool pending_empty_line = input.text.empty();
                    while ((offset < input.text.size() || pending_empty_line)
                           && fits_lines(result.lines.size() + 1))
                    {
                        const auto line_offset = offset;
                        std::size_t line_end = offset;
                        std::size_t graphemes = 0;

                        while (
                            line_end < input.text.size() && newline_bytes(input.text, line_end) == 0
                            && (graphemes == 0
                                || estimated_width(graphemes + 1, result.font_size) <= width_limit))
                        {
                            line_end = next_grapheme_boundary(input.text, line_end);
                            ++graphemes;
                        }

                        // 按字符数切出来的位置可能落在单词中间。若这一段里存在断行机会
                        // （空格/连字符之后，或 CJK 字符之后），就回退到最后一个机会，
                        // 让 fallback 的换行也按词而不是按字符断开；找不到机会时保留
                        // 原切分点 —— 超长单词与 URL 必须能在词中间断开，否则会溢出。
                        if (line_end < input.text.size()
                            && newline_bytes(input.text, line_end) == 0)
                        {
                            const auto opportunity =
                                last_break_opportunity(input.text, line_offset, line_end);
                            if (opportunity > line_offset) {
                                line_end = opportunity;
                            }
                        }

                        offset = line_end;
                        const auto newline = newline_bytes(input.text, offset);
                        offset += newline;
                        pending_empty_line = newline > 0 && offset == input.text.size();

                        auto kept = input.text.substr(line_offset, line_end - line_offset);
                        const float raw_width = estimated_text_width(kept, result.font_size);
                        const bool too_wide = has_width_limit && raw_width > width_limit;
                        const bool truncated = (offset < input.text.size() || pending_empty_line)
                            && !fits_lines(result.lines.size() + 2);
                        result.overflowed = result.overflowed || too_wide || truncated;
                        // 单簇超宽仍可独占一行；只有截去后文才需要末行省略。
                        const bool elide = ellipsis && truncated;
                        auto visible = elide ? ellipsize(kept, result.font_size, width_limit, true)
                                             : std::string(kept);
                        const float line_width =
                            elide ? estimated_text_width(visible, result.font_size) : raw_width;
                        result.lines.push_back(
                            TextLayoutLine {
                                .text_offset = line_offset,
                                .text_length = kept.size(),
                                .visible_text = std::move(visible),
                                .caret_stops = caret_stops_for(kept, line_offset, result.font_size),
                                .size = foundation::NanSize(line_width, line_height),
                                .baseline = result.baseline,
                            }
                        );
                    }

                    float width = 0.0F;
                    for (const auto& line: result.lines) {
                        width = std::max(width, line.size.get_width());
                    }
                    result.size = input.constraints.constrain(
                        foundation::NanSize(
                            width,
                            line_height * static_cast<float>(result.lines.size())
                        )
                    );
                    return result;
                }

                // theme::TextWrap::no_wrap: strictly single-line (truncate at first '\n' if any).
                const auto newline = input.text.find('\n');
                auto single_source = input.text.substr(0, newline);
                result.overflowed = newline != std::string_view::npos;
                if (result.overflowed && single_source.ends_with('\r')) {
                    single_source.remove_suffix(1);
                }
                const float unconstrained_width =
                    estimated_text_width(single_source, input.style.font_size);
                const bool too_wide = has_width_limit && unconstrained_width > width_limit;
                result.overflowed = result.overflowed || too_wide;
                auto laid_out_text =
                    too_wide && input.style.overflow == theme::TextOverflow::ellipsis
                    ? ellipsize(single_source, result.font_size, width_limit, false)
                    : std::string(single_source);

                const float line_width = estimated_text_width(laid_out_text, result.font_size);

                result.size =
                    input.constraints.constrain(foundation::NanSize(line_width, line_height));
                result.lines.push_back(
                    TextLayoutLine {
                        .text_offset = 0,
                        .text_length = single_source.size(),
                        .visible_text = std::move(laid_out_text),
                        .caret_stops = caret_stops_for(single_source, 0, result.font_size),
                        .size = foundation::NanSize(line_width, line_height),
                        .baseline = result.baseline,
                    }
                );
                return result;
            }
        };
    } // namespace

    auto deterministic_text_layout_backend() -> const ITextLayoutBackend& {
        static const DeterministicTextLayoutBackend backend;
        return backend;
    }

} // namespace nandina::text
