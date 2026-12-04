//
// text/text_layout_backend — deterministic fallback implementation.
//

#include "text_layout_backend.hpp"

#include "line_break.hpp"

#include "../foundation/utf8.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nandina::text
{
    namespace
    {
        constexpr float text_layout_epsilon = 0.01F;

        [[nodiscard]] auto estimated_text_width(std::string_view text, float font_size) -> float {
            return static_cast<float>(foundation::utf8::grapheme_ranges(text).size()) * font_size
                * 0.56F;
        }

        /// 逐簇推进用 foundation 的非分配入口。原实现每次都对整段剩余文本重新分段
        /// （`grapheme_ranges(text.substr(offset))`），在整段文本上是 O(n²)，而且每次都要
        /// 分配一个 vector：5000 字的页面构建因此要数秒。见 docs/engineering/text_shaping_cost.md。
        using foundation::utf8::next_grapheme_boundary;

        [[nodiscard]] auto caret_stops_for(
            const std::string_view source,
            const std::size_t source_offset,
            const float grapheme_width
        ) -> std::vector<TextCaretStop> {
            std::vector<TextCaretStop> stops;
            stops.push_back(
                TextCaretStop {
                    .source_offset = source_offset,
                    .x = 0.0F,
                    .affinity = TextAffinity::downstream,
                }
            );
            float x = 0.0F;
            for (const auto& grapheme: foundation::utf8::grapheme_ranges(source)) {
                x += grapheme_width;
                stops.push_back(
                    TextCaretStop {
                        .source_offset = source_offset + grapheme.offset + grapheme.length,
                        .x = x,
                        .affinity = TextAffinity::upstream,
                    }
                );
            }
            return stops;
        }

        class DeterministicTextLayoutBackend final: public ITextLayoutBackend {
        public:
            [[nodiscard]] auto layout(TextLayoutInput input) const -> TextLayoutResult override {
                TextLayoutResult result;
                result.font_size = input.style.font_size;

                const bool has_width_constraint = std::isfinite(input.constraints.max_width);
                result.baseline = result.font_size;

                if (input.style.overflow == TextOverflow::wrap) {
                    const float line_height = result.font_size
                        * (input.style.line_height > 0.0F ? input.style.line_height : 1.2F);
                    const float char_width = std::max(1.0F, result.font_size * 0.56F);
                    const auto chars_per_line = has_width_constraint
                        ? std::max<std::size_t>(
                              1,
                              static_cast<std::size_t>(
                                  std::max(0.0F, input.constraints.max_width) / char_width
                              )
                          )
                        : std::max<std::size_t>(
                              1,
                              foundation::utf8::grapheme_ranges(input.text).size()
                          );
                    const auto max_lines =
                        static_cast<std::size_t>(std::max(1, input.style.max_lines));

                    std::size_t offset = 0;
                    bool pending_empty_line = input.text.empty();
                    while ((offset < input.text.size() || pending_empty_line)
                           && result.lines.size() < max_lines)
                    {
                        const auto line_offset = offset;
                        std::size_t line_end = offset;
                        std::size_t graphemes = 0;
                        pending_empty_line = false;

                        while (line_end < input.text.size() && input.text[line_end] != '\n'
                               && graphemes < chars_per_line)
                        {
                            line_end = next_grapheme_boundary(input.text, line_end);
                            ++graphemes;
                        }

                        // 按字符数切出来的位置可能落在单词中间。若这一段里存在断行机会
                        // （空格/连字符之后，或 CJK 字符之后），就回退到最后一个机会，
                        // 让 fallback 的换行也按词而不是按字符断开；找不到机会时保留
                        // 原切分点 —— 超长单词与 URL 必须能在词中间断开，否则会溢出。
                        if (line_end < input.text.size() && input.text[line_end] != '\n') {
                            const auto opportunity =
                                last_break_opportunity(input.text, line_offset, line_end);
                            if (opportunity > line_offset) {
                                line_end = opportunity;
                            }
                        }

                        const auto line_text =
                            input.text.substr(line_offset, line_end - line_offset);
                        const float line_width = has_width_constraint
                            ? std::min(
                                  estimated_text_width(line_text, result.font_size),
                                  input.constraints.max_width
                              )
                            : estimated_text_width(line_text, result.font_size);
                        result.lines.push_back(
                            TextLayoutLine {
                                .text_offset = line_offset,
                                .text_length = line_end - line_offset,
                                .visible_text = std::string(line_text),
                                .caret_stops = caret_stops_for(line_text, line_offset, char_width),
                                .size = foundation::NanSize(line_width, line_height),
                                .baseline = result.baseline,
                            }
                        );

                        offset = line_end;
                        if (offset < input.text.size() && input.text[offset] == '\n') {
                            ++offset;
                            pending_empty_line = offset == input.text.size();
                        }
                    }

                    result.overflowed = offset < input.text.size() || pending_empty_line;
                    float width = 0.0F;
                    for (const auto& line: result.lines) {
                        width = std::max(width, line.size.get_width());
                    }
                    result.size = foundation::NanSize(
                        width,
                        line_height * static_cast<float>(result.lines.size())
                    );
                    return result;
                }

                std::string laid_out_text {input.text};
                std::size_t source_text_length = input.text.size();
                const float unconstrained_width =
                    estimated_text_width(input.text, input.style.font_size);

                if (has_width_constraint && input.constraints.max_width >= 0.0F
                    && unconstrained_width > input.constraints.max_width + text_layout_epsilon)
                {
                    result.overflowed = true;
                    const float char_width = std::max(1.0F, input.style.font_size * 0.56F);
                    if (input.style.overflow == TextOverflow::scale && unconstrained_width > 0.0F) {
                        result.font_size = std::max(
                            1.0F,
                            input.style.font_size
                                * (input.constraints.max_width / unconstrained_width)
                        );
                    }
                    else if (input.style.overflow == TextOverflow::ellipsis) {
                        constexpr std::string_view dots = "...";
                        const float dots_width = estimated_text_width(dots, input.style.font_size);
                        const float budget =
                            std::max(0.0F, input.constraints.max_width - dots_width);
                        const auto keep = static_cast<std::size_t>(std::floor(budget / char_width));
                        const auto graphemes = foundation::utf8::grapheme_ranges(input.text);
                        source_text_length =
                            keep >= graphemes.size() ? input.text.size() : graphemes[keep].offset;
                        laid_out_text = std::string(input.text.substr(0, source_text_length))
                            + std::string(dots);
                    }
                }

                const float line_width = estimated_text_width(laid_out_text, result.font_size);
                const float line_height = result.font_size
                    * (input.style.line_height > 0.0F ? input.style.line_height : 1.2F);
                result.baseline = result.font_size;

                result.size =
                    input.constraints.constrain(foundation::NanSize(line_width, line_height));
                result.lines.push_back(
                    TextLayoutLine {
                        .text_offset = 0,
                        .text_length = source_text_length,
                        .visible_text = std::move(laid_out_text),
                        .caret_stops = caret_stops_for(
                            input.text.substr(0, source_text_length),
                            0,
                            result.font_size * 0.56F
                        ),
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
