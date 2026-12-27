//
// widget/primitives/editable_text — focused text editing primitive.
//

#include "editable_text.hpp"

#include "../../foundation/input.hpp"

#include "../../foundation/utf8.hpp"
#include "../../render/draw_context.hpp"
#include "../../scene/input_event.hpp"
#include "../../theme/theme_manager.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace nandina::widget::primitives
{
    namespace
    {
        constexpr float caret_width = 1.0F;
        constexpr std::size_t history_limit = 100;

        [[nodiscard]] auto
        clamp_grapheme_boundary(const std::string_view text, const std::size_t offset)
            -> std::size_t {
            const auto requested = std::min(offset, text.size());
            for (const auto& grapheme: foundation::utf8::grapheme_ranges(text)) {
                const auto end = grapheme.offset + grapheme.length;
                if (requested < end) {
                    return grapheme.offset;
                }
            }
            return text.size();
        }

        [[nodiscard]] auto
        grapheme_boundary_at_or_after(const std::string_view text, const std::size_t offset)
            -> std::size_t {
            if (offset >= text.size()) {
                return text.size();
            }
            std::size_t boundary = 0;
            while (boundary < offset) {
                boundary = foundation::utf8::next_grapheme_boundary(text, boundary);
            }
            return boundary;
        }

        enum class WordClass : std::uint8_t {
            newline,
            whitespace,
            word,
            cjk,
            punctuation,
        };

        [[nodiscard]] auto first_codepoint(const std::string_view text) noexcept -> char32_t {
            if (text.empty()) {
                return 0;
            }
            const auto b0 = static_cast<unsigned char>(text[0]);
            if (b0 < 0x80U) {
                return static_cast<char32_t>(b0);
            }
            if ((b0 & 0xE0U) == 0xC0U && text.size() >= 2) {
                const auto b1 = static_cast<unsigned char>(text[1]);
                if ((b1 & 0xC0U) == 0x80U) {
                    return static_cast<char32_t>(((b0 & 0x1FU) << 6U) | (b1 & 0x3FU));
                }
            }
            if ((b0 & 0xF0U) == 0xE0U && text.size() >= 3) {
                const auto b1 = static_cast<unsigned char>(text[1]);
                const auto b2 = static_cast<unsigned char>(text[2]);
                if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U) {
                    return static_cast<char32_t>(
                        ((b0 & 0x0FU) << 12U) | ((b1 & 0x3FU) << 6U) | (b2 & 0x3FU)
                    );
                }
            }
            if ((b0 & 0xF8U) == 0xF0U && text.size() >= 4) {
                const auto b1 = static_cast<unsigned char>(text[1]);
                const auto b2 = static_cast<unsigned char>(text[2]);
                const auto b3 = static_cast<unsigned char>(text[3]);
                if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U && (b3 & 0xC0U) == 0x80U) {
                    return static_cast<char32_t>(
                        ((b0 & 0x07U) << 18U) | ((b1 & 0x3FU) << 12U) | ((b2 & 0x3FU) << 6U)
                        | (b3 & 0x3FU)
                    );
                }
            }
            return foundation::utf8::replacement_character;
        }

        [[nodiscard]] auto classify_codepoint(const char32_t cp) noexcept -> WordClass {
            if (cp == U'\n' || cp == U'\r') {
                return WordClass::newline;
            }
            if (cp == U' ' || cp == U'\t' || cp == U'\v' || cp == U'\f' || cp == 0x00A0U
                || cp == 0x3000U || (cp >= 0x2000U && cp <= 0x200AU))
            {
                return WordClass::whitespace;
            }
            if ((cp >= U'a' && cp <= U'z') || (cp >= U'A' && cp <= U'Z')
                || (cp >= U'0' && cp <= U'9') || cp == U'_')
            {
                return WordClass::word;
            }
            if ((cp >= 0x3040U && cp <= 0x30FFU) || (cp >= 0x3400U && cp <= 0x4DBFU)
                || (cp >= 0x4E00U && cp <= 0x9FFFU) || (cp >= 0xAC00U && cp <= 0xD7AFU)
                || (cp >= 0xF900U && cp <= 0xFAFFU) || (cp >= 0x20000U && cp <= 0x2FA1FU))
            {
                return WordClass::cjk;
            }
            if (cp < 0x80U) {
                return WordClass::punctuation;
            }
            // CJK / general / fullwidth punctuation blocks.
            if ((cp >= 0x2000U && cp <= 0x206FU) || (cp >= 0x3001U && cp <= 0x303FU)
                || (cp >= 0xFE30U && cp <= 0xFE6FU) || (cp >= 0xFF01U && cp <= 0xFF0FU)
                || (cp >= 0xFF1AU && cp <= 0xFF20U) || (cp >= 0xFF3BU && cp <= 0xFF40U)
                || (cp >= 0xFF5BU && cp <= 0xFF65U))
            {
                return WordClass::punctuation;
            }
            return WordClass::word;
        }

        [[nodiscard]] auto grapheme_class(
            const std::string_view text,
            const foundation::utf8::ByteRange& range
        ) noexcept -> WordClass {
            return classify_codepoint(first_codepoint(text.substr(range.offset, range.length)));
        }

        [[nodiscard]] auto previous_word_boundary(
            const std::string_view text,
            const std::size_t offset,
            const bool masked
        ) -> std::size_t {
            if (offset == 0 || text.empty()) {
                return 0;
            }
            if (masked) {
                return 0;
            }
            const auto graphemes = foundation::utf8::grapheme_ranges(text);
            std::size_t idx = graphemes.size();
            for (std::size_t i = 0; i < graphemes.size(); ++i) {
                if (graphemes[i].offset >= offset) {
                    idx = i;
                    break;
                }
            }
            while (idx > 0) {
                const auto cls = grapheme_class(text, graphemes[idx - 1]);
                if (cls != WordClass::whitespace && cls != WordClass::newline) {
                    break;
                }
                --idx;
            }
            if (idx == 0) {
                return 0;
            }
            const auto target = grapheme_class(text, graphemes[idx - 1]);
            while (idx > 0 && grapheme_class(text, graphemes[idx - 1]) == target) {
                --idx;
            }
            return graphemes[idx].offset;
        }

        [[nodiscard]] auto
        next_word_boundary(const std::string_view text, const std::size_t offset, const bool masked)
            -> std::size_t {
            if (offset >= text.size() || text.empty()) {
                return text.size();
            }
            if (masked) {
                return text.size();
            }
            const auto graphemes = foundation::utf8::grapheme_ranges(text);
            std::size_t idx = graphemes.size();
            for (std::size_t i = 0; i < graphemes.size(); ++i) {
                if (graphemes[i].offset + graphemes[i].length > offset) {
                    idx = i;
                    break;
                }
            }
            while (idx < graphemes.size()) {
                const auto cls = grapheme_class(text, graphemes[idx]);
                if (cls != WordClass::whitespace && cls != WordClass::newline) {
                    break;
                }
                ++idx;
            }
            if (idx >= graphemes.size()) {
                return text.size();
            }
            const auto target = grapheme_class(text, graphemes[idx]);
            while (idx < graphemes.size() && grapheme_class(text, graphemes[idx]) == target) {
                ++idx;
            }
            return idx < graphemes.size() ? graphemes[idx].offset : text.size();
        }

        /// A string plus mappings between its own byte offsets and the committed value.
        struct MappedText {
            std::string text;
            std::vector<std::size_t> from_source;
            std::vector<std::size_t> to_source;
        };

        /// Map one run of source text to what the text pipeline should see. Masked runs
        /// collapse every grapheme to one bullet while keeping byte boundaries mappable.
        [[nodiscard]] auto map_text(const std::string_view source, const bool masked)
            -> MappedText {
            MappedText mapped;
            mapped.from_source.resize(source.size() + 1);
            if (!masked) {
                mapped.text.assign(source);
                mapped.to_source.resize(source.size() + 1);
                for (std::size_t index = 0; index <= source.size(); ++index) {
                    mapped.from_source[index] = index;
                    mapped.to_source[index] = index;
                }
                return mapped;
            }

            // U+2022 BULLET: one visual cell per grapheme, independent of its UTF-8 length.
            constexpr std::string_view bullet = "\xE2\x80\xA2";
            for (const auto& grapheme: foundation::utf8::grapheme_ranges(source)) {
                const auto source_begin = grapheme.offset;
                const auto source_end = grapheme.offset + grapheme.length;
                const auto visual_begin = mapped.text.size();
                mapped.text.append(bullet);
                const auto visual_end = mapped.text.size();
                mapped.to_source.resize(visual_end + 1, source_end);
                mapped.from_source[source_begin] = visual_begin;
                for (std::size_t index = source_begin + 1; index < source_end; ++index) {
                    mapped.from_source[index] = visual_begin;
                }
                for (std::size_t index = visual_begin; index < visual_end; ++index) {
                    mapped.to_source[index] = source_begin;
                }
                mapped.to_source[visual_end] = source_end;
            }
            mapped.from_source[source.size()] = mapped.text.size();
            if (mapped.to_source.empty()) {
                mapped.to_source.push_back(0);
            }
            return mapped;
        }

    } // namespace

    EditableText::EditableText(std::string value):
        value_(std::move(value)),
        caret_(value_.size()),
        text_(value_) {
        clear_selection();
        rebuild_visual();
    }

    void EditableText::set_value(std::string value) {
        if (value_ == value) {
            return;
        }
        value_ = std::move(value);
        caret_ = clamp_grapheme_boundary(value_, caret_);
        caret_affinity_ = text::TextAffinity::downstream;
        clear_selection();
        composition_.reset();
        undo_stack_.clear();
        redo_stack_.clear();
        sync_text();
    }

    auto EditableText::value() const -> std::string_view {
        return value_;
    }

    void EditableText::set_style(text::TextStyle style) {
        text_.set_style(style);
        mark_layout_dirty();
    }

    auto EditableText::style() const -> const text::TextStyle& {
        return text_.style();
    }

    void EditableText::set_caret(const std::size_t offset, const text::TextAffinity affinity) {
        caret_ = clamp_grapheme_boundary(value_, offset);
        caret_affinity_ = affinity;
        clear_selection();
        reset_caret_blink_phase();
    }

    auto EditableText::caret() const -> std::size_t {
        return caret_;
    }

    auto EditableText::caret_affinity() const -> text::TextAffinity {
        return caret_affinity_;
    }

    void EditableText::set_selection(TextSelection selection) {
        selection.anchor = clamp_grapheme_boundary(value_, selection.anchor);
        selection.focus = clamp_grapheme_boundary(value_, selection.focus);
        selection_ = selection;
        caret_ = selection.focus;
        caret_affinity_ = selection.focus_affinity;
        reset_caret_blink_phase();
    }

    auto EditableText::selection() const -> TextSelection {
        return selection_;
    }

    auto EditableText::has_selection() const -> bool {
        return selection_.anchor != selection_.focus;
    }

    void EditableText::select_all() {
        selection_ = TextSelection {
            .anchor = 0,
            .anchor_affinity = text::TextAffinity::downstream,
            .focus = value_.size(),
            .focus_affinity = text::TextAffinity::upstream,
        };
        caret_ = selection_.focus;
        caret_affinity_ = selection_.focus_affinity;
        reset_caret_blink_phase();
    }

    void EditableText::clear_selection() {
        selection_ = TextSelection {
            .anchor = caret_,
            .anchor_affinity = caret_affinity_,
            .focus = caret_,
            .focus_affinity = caret_affinity_,
        };
    }

    auto EditableText::selected_text() const -> std::string {
        if (!has_selection()) {
            return {};
        }
        const auto lower = std::min(selection_.anchor, selection_.focus);
        const auto upper = std::max(selection_.anchor, selection_.focus);
        return value_.substr(lower, upper - lower);
    }

    void EditableText::set_read_only(const bool value) {
        if (read_only_ == value) {
            return;
        }
        read_only_ = value;
        notify_text_input_config_changed();
    }
    auto EditableText::read_only() const -> bool {
        return read_only_;
    }
    void EditableText::set_selection_color(const foundation::NanColor color) {
        selection_color_ = color;
    }

    void EditableText::set_composition(TextComposition composition) {
        composition.selection_start =
            std::min(composition.selection_start, composition.text.size());
        composition.selection_end = std::min(composition.selection_end, composition.text.size());
        composition_ = std::move(composition);
        sync_text();
    }
    void EditableText::clear_composition() {
        if (!composition_) {
            return;
        }
        composition_.reset();
        sync_text();
    }
    auto EditableText::composition() const -> const std::optional<TextComposition>& {
        return composition_;
    }

    auto EditableText::caret_at(const foundation::NanPoint point) const -> text::TextCaretStop {
        const auto visual_stop = text_.layout_result().caret_for_point(point);
        return text::TextCaretStop {
            .source_offset = value_offset(visual_stop.source_offset),
            .x = visual_stop.x,
            .affinity = visual_stop.affinity,
        };
    }

    void EditableText::set_on_change(std::function<void(std::string_view)> callback) {
        on_change_ = std::move(callback);
    }

    auto EditableText::execute_edit_command(
        const scene::EditCommand command,
        scene::IClipboard* clipboard
    ) -> bool {
        switch (command) {
            case scene::EditCommand::select_all:
                select_all();
                return true;
            case scene::EditCommand::copy:
                // 密码输入框禁止把明文复制到系统剪贴板，消费命令但不外泄内容。
                if (!masked() && clipboard != nullptr && has_selection()) {
                    (void)clipboard->write_text(selected_text());
                }
                return true;
            case scene::EditCommand::cut:
                if (!masked() && !read_only_ && clipboard != nullptr && has_selection()
                    && clipboard->write_text(selected_text()))
                {
                    erase_selection();
                }
                return true;
            case scene::EditCommand::paste:
                if (!read_only_ && clipboard != nullptr) {
                    if (const auto text = clipboard->read_text(); text && !text->empty()) {
                        insert_text(*text);
                    }
                }
                return true;
            case scene::EditCommand::undo:
                if (!read_only_) {
                    undo();
                }
                return true;
            case scene::EditCommand::redo:
                if (!read_only_) {
                    redo();
                }
                return true;
        }
        return false;
    }

    auto EditableText::can_undo() const noexcept -> bool {
        return !undo_stack_.empty();
    }

    auto EditableText::can_redo() const noexcept -> bool {
        return !redo_stack_.empty();
    }

    auto EditableText::text_node() -> Text& {
        return text_;
    }

    auto EditableText::text_node() const -> const Text& {
        return text_;
    }

    void EditableText::set_text_pipeline(text::TextPipeline pipeline) {
        text_.set_text_pipeline(pipeline);
        mark_layout_dirty();
        (void)text_.measure_layout(last_layout_constraints());
        set_size(text_.size());
    }

    auto EditableText::text_pipeline() const -> text::TextPipeline {
        return text_.text_pipeline();
    }

    void EditableText::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        text_.apply_default_text_pipeline(pipeline);
        mark_layout_dirty();
    }

    void EditableText::apply_font_context(text::FontContext& context) {
        text_.apply_font_context(context);
        mark_layout_dirty();
    }

    void EditableText::on_style_context_changed(const theme::ResolvedStyleContext& context) {
        text_.on_style_context_changed(context);
        mark_layout_dirty();
    }

    void EditableText::on_theme_changed(const theme::ThemeManager& manager) {
        (void)set_reduced_motion(manager.reduced_motion());
    }

    void EditableText::on_theme_motion_changed(const theme::ThemeManager& manager) {
        (void)set_reduced_motion(manager.reduced_motion());
    }

    void EditableText::on_theme_context_removed() {
        (void)set_reduced_motion(false);
    }

    void EditableText::draw_at(render::DrawContext& ctx, foundation::NanPoint position) {
        const auto& layout = text_.layout_result();
        if (has_selection()) {
            const auto visual = visual_selection();
            const auto lower = std::min(visual.anchor, visual.focus);
            const auto upper = std::max(visual.anchor, visual.focus);
            const auto color =
                selection_color_.with_alpha(selection_color_.alpha() * ctx.opacity());
            float line_top = 0.0F;
            for (const auto& line: layout.lines) {
                for (std::size_t index = 1; index < line.caret_stops.size(); ++index) {
                    const auto& left = line.caret_stops[index - 1];
                    const auto& right = line.caret_stops[index];
                    const auto source_begin = std::min(left.source_offset, right.source_offset);
                    const auto source_end = std::max(left.source_offset, right.source_offset);
                    if (source_end <= lower || source_begin >= upper || left.x == right.x) {
                        continue;
                    }
                    ctx.device().draw_rect(
                        foundation::NanRect::from_xywh(
                            position.get_x() + ctx.logical_to_screen(std::min(left.x, right.x)),
                            position.get_y() + ctx.logical_to_screen(line_top),
                            ctx.logical_to_screen(std::abs(right.x - left.x)),
                            ctx.logical_to_screen(line.size.get_height())
                        ),
                        color
                    );
                }
                line_top += line.size.get_height();
            }
        }
        text_.draw_at(ctx, position);

        if (!focused_) {
            return;
        }

        if (composing_) {
            const auto color = text_.color().with_alpha(text_.color().alpha() * ctx.opacity());
            float line_bottom = 0.0F;
            for (const auto& line: layout.lines) {
                if (line.text_offset >= composition_visual_end_) {
                    break;
                }
                line_bottom += line.size.get_height();
                if (line.text_offset + line.text_length <= composition_visual_begin_) {
                    continue;
                }
                // Resolve within each line so a soft-wrap boundary belongs to the preceding
                // underline's end and the next underline's start.
                const auto begin = line.caret_for_source(composition_visual_begin_);
                const auto end =
                    line.caret_for_source(composition_visual_end_, text::TextAffinity::upstream);
                if (begin.x == end.x) {
                    continue;
                }
                const float y = position.get_y() + ctx.logical_to_screen(line_bottom - caret_width);
                ctx.device().draw_line(
                    foundation::NanPoint(position.get_x() + ctx.logical_to_screen(begin.x), y),
                    foundation::NanPoint(position.get_x() + ctx.logical_to_screen(end.x), y),
                    ctx.logical_to_screen(caret_width),
                    color
                );
            }
        }

        draw_caret(ctx, position);
    }

    void
    EditableText::draw_caret_at(render::DrawContext& ctx, const foundation::NanPoint position) {
        if (focused_) {
            draw_caret(ctx, position);
        }
    }

    void EditableText::draw_caret(render::DrawContext& ctx, const foundation::NanPoint position) {
        if (!caret_blink_visible()) {
            return;
        }
        const auto geometry = caret_geometry();
        if (geometry.height <= 0.0F) {
            return;
        }
        const auto color = text_.color().with_alpha(text_.color().alpha() * ctx.opacity());
        const float thickness = std::max(ctx.logical_to_screen(caret_width), 1.0F);
        const float x = position.get_x() + ctx.logical_to_screen(geometry.x);
        const float top = position.get_y() + ctx.logical_to_screen(geometry.top);
        switch (caret_style_.shape) {
            case CaretShape::bar: {
                // `draw_line` 按中心线向两侧各扩半个线宽；把中心线右移半个线宽，
                // 让竖线完整落在 `[x, x + thickness]` 内（与 `outline`/`block` 以及
                // `TextField`/`TextArea` 的内容裁剪左缘对齐，避免 offset 0 或空值时
                // 左半被裁剪、右半在 top-left 规则下零像素覆盖）。
                const float center_x = x + thickness * 0.5F;
                ctx.device().draw_line(
                    foundation::NanPoint(center_x, top),
                    foundation::NanPoint(
                        center_x,
                        position.get_y() + ctx.logical_to_screen(geometry.top + geometry.height)
                    ),
                    thickness,
                    color
                );
                break;
            }
            case CaretShape::outline: {
                const auto rect = foundation::NanRect::from_xywh(
                    x,
                    top,
                    std::max(ctx.logical_to_screen(geometry.width), thickness),
                    ctx.logical_to_screen(geometry.height)
                );
                ctx.device().draw_rect_outline(rect, thickness, color);
                break;
            }
            case CaretShape::block: {
                const auto rect = foundation::NanRect::from_xywh(
                    x,
                    top,
                    std::max(ctx.logical_to_screen(geometry.width), thickness),
                    ctx.logical_to_screen(geometry.height)
                );
                ctx.device().draw_rect(rect, color);
                break;
            }
        }
    }

    void EditableText::set_caret_style(CaretStyle style) {
        caret_style_ = normalized_caret_style(style);
        reset_caret_blink_phase();
        mark_paint_dirty();
    }

    auto EditableText::caret_style() const -> CaretStyle {
        return caret_style_;
    }

    auto EditableText::normalized_caret_style(CaretStyle style) noexcept -> CaretStyle {
        if (!std::isfinite(style.blink_interval) || style.blink_interval <= 0.0F) {
            style.blink_interval = CaretStyle {}.blink_interval;
        }
        else {
            // 病态小间隔会让相位计数溢出整型且视觉上无意义，收敛到 20 ms 下限。
            style.blink_interval = std::max(style.blink_interval, 0.02F);
        }
        return style;
    }

    void EditableText::reset_caret_blink_phase() {
        caret_blink_elapsed_ = 0.0F;
        caret_blink_visible_ = true;
    }

    auto EditableText::advance_caret_blink(const float dt) -> bool {
        if (!caret_style_.blink || reduced_motion_ || !focused_ || !std::isfinite(dt) || dt <= 0.0F)
        {
            return false;
        }
        caret_blink_elapsed_ += dt;
        const auto phases =
            static_cast<std::uint64_t>(caret_blink_elapsed_ / caret_style_.blink_interval);
        if (phases == 0) {
            return false;
        }
        caret_blink_elapsed_ -= static_cast<float>(phases) * caret_style_.blink_interval;
        if ((phases % 2U) != 0U) {
            caret_blink_visible_ = !caret_blink_visible_;
            mark_paint_dirty();
            return true;
        }
        return false;
    }

    auto EditableText::ms_until_next_caret_blink() const noexcept -> std::optional<int> {
        if (!caret_style_.blink || reduced_motion_ || !focused_
            || !std::isfinite(caret_style_.blink_interval) || caret_style_.blink_interval <= 0.0F)
        {
            return std::nullopt;
        }
        const float remaining = std::max(0.0F, caret_style_.blink_interval - caret_blink_elapsed_);
        return std::max(1, static_cast<int>(std::ceil(remaining * 1000.0F)));
    }

    auto EditableText::caret_blink_visible() const noexcept -> bool {
        return !caret_style_.blink || reduced_motion_ || caret_blink_visible_;
    }

    auto EditableText::set_reduced_motion(const bool reduced_motion) -> bool {
        if (reduced_motion_ == reduced_motion) {
            return false;
        }
        const bool was_visible = caret_blink_visible();
        reduced_motion_ = reduced_motion;
        if (reduced_motion_) {
            reset_caret_blink_phase();
        }
        if (caret_blink_visible() != was_visible) {
            mark_paint_dirty();
            return true;
        }
        return false;
    }

    void EditableText::on_process(const float dt) {
        (void)advance_caret_blink(dt);
        if (const auto ms = ms_until_next_caret_blink()) {
            request_wakeup_after_ms(*ms);
        }
    }

    auto EditableText::is_focusable() const -> bool {
        return true;
    }

    auto EditableText::text_input_target() -> scene::ITextInputTarget* {
        return this;
    }

    auto EditableText::text_input_purpose() const -> scene::TextInputPurpose {
        return text_input_purpose_;
    }

    void EditableText::set_on_input_purpose_changed(std::function<void()> callback) {
        on_input_purpose_changed_ = std::move(callback);
    }

    auto EditableText::text_input_multiline() const -> bool {
        return text_input_multiline_;
    }

    auto EditableText::text_input_read_only() const -> bool {
        return read_only_;
    }

    auto EditableText::text_input_caret_area() const -> foundation::NanRect {
        // Local logical coordinates; the scene converts them once a platform advertises the
        // input_area capability. Keeping this local avoids duplicating the layout mapping here.
        const auto geometry = caret_geometry();
        return foundation::NanRect::from_xywh(geometry.x, geometry.top, 1.0F, geometry.height);
    }

    void EditableText::text_input_set_composition(
        const std::string_view text,
        const std::size_t selection_start,
        const std::size_t selection_end
    ) {
        set_composition(
            TextComposition {
                .text = std::string(text),
                .selection_start =
                    foundation::utf8::byte_offset_for_codepoints(text, selection_start),
                .selection_end = foundation::utf8::byte_offset_for_codepoints(text, selection_end),
            }
        );
    }

    void EditableText::text_input_commit(const std::string_view text) {
        if (read_only_ || text.empty()) {
            clear_composition();
            return;
        }
        // insert_text clears the old preedit before notifying listeners. A listener may
        // already have started the next one when it returns.
        insert_text(text);
    }

    void EditableText::text_input_cancel_composition() {
        clear_composition();
    }

    auto EditableText::masked_value() const -> std::string {
        if (!masked()) {
            return value_;
        }
        return map_text(value_, true).text;
    }

    void EditableText::set_text_input_purpose(const scene::TextInputPurpose purpose) {
        if (text_input_purpose_ == purpose) {
            return;
        }
        text_input_purpose_ = purpose;
        sync_text();
        notify_text_input_config_changed();
        // 密码掩码会改变上层 facade 的无障碍 `value`；EditableText 自身是 detached
        // 成员，没有场景树可标脏，因此把刷新责任交给 facade 注册的回调。
        if (auto callback = on_input_purpose_changed_) {
            callback();
        }
    }

    void EditableText::set_text_input_multiline(const bool multiline) {
        if (text_input_multiline_ == multiline) {
            return;
        }
        text_input_multiline_ = multiline;
        notify_text_input_config_changed();
    }

    auto EditableText::focus_hint_requirement() const -> scene::FocusHintRequirement {
        return scene::FocusHintRequirement::always_required;
    }

    auto EditableText::handle_input(scene::InputEvent& event, scene::IClipboard* clipboard)
        -> bool {
        switch (event.type()) {
            case scene::EventType::focus_enter:
                focused_ = true;
                reset_caret_blink_phase();
                return false;
            case scene::EventType::focus_leave:
                focused_ = false;
                reset_caret_blink_phase();
                return false;
            case scene::EventType::text_input: {
                if (read_only_) {
                    event.accept();
                    return true;
                }
                auto& text_event = static_cast<scene::TextInputEvent&>(event);
                insert_text(text_event.text());
                event.accept();
                return true;
            }
            case scene::EventType::key: {
                auto& key_event = static_cast<scene::KeyEvent&>(event);
                const auto modifiers = key_event.modifiers();
                // 桌面编辑命令按主修饰键（Linux 上为 Ctrl）匹配；AltGr 的 Alt 聚合
                // 不能让普通字符键入变成命令，Super 组合留给桌面环境。
                const bool primary = modifiers.ctrl && !modifiers.alt && !modifiers.super;
                if (key_event.is_pressed() && primary) {
                    std::optional<scene::EditCommand> command;
                    switch (key_event.logical_key()) {
                        case foundation::LogicalKey::a:
                            command = scene::EditCommand::select_all;
                            break;
                        case foundation::LogicalKey::c:
                            command = scene::EditCommand::copy;
                            break;
                        case foundation::LogicalKey::x:
                            command = scene::EditCommand::cut;
                            break;
                        case foundation::LogicalKey::v:
                            command = scene::EditCommand::paste;
                            break;
                        case foundation::LogicalKey::y:
                            command = scene::EditCommand::redo;
                            break;
                        case foundation::LogicalKey::z:
                            command = modifiers.shift ? scene::EditCommand::redo
                                                      : scene::EditCommand::undo;
                            break;
                        default:
                            break;
                    }
                    if (command) {
                        (void)execute_edit_command(*command, clipboard);
                        event.accept();
                        return true;
                    }
                }
                // 删除与光标移动允许自动重复；命令、撤销重做只在初次按下执行。
                if (key_event.logical_key() == foundation::LogicalKey::backspace
                    && key_event.is_press_or_repeat())
                {
                    if (!read_only_) {
                        if (has_selection()) {
                            erase_selection();
                        }
                        else if (primary) {
                            erase_word_before_caret();
                        }
                        else {
                            erase_before_caret();
                        }
                    }
                    event.accept();
                    return true;
                }
                if (!key_event.is_press_or_repeat()) {
                    return false;
                }
                const bool extend = key_event.modifiers().shift;
                switch (key_event.logical_key()) {
                    case foundation::LogicalKey::delete_key:
                        if (!read_only_) {
                            if (has_selection()) {
                                erase_selection();
                            }
                            else if (primary) {
                                erase_word_after_caret();
                            }
                            else {
                                erase_after_caret();
                            }
                        }
                        break;
                    case foundation::LogicalKey::left:
                        if (primary) {
                            move_caret_word(-1, extend);
                        }
                        else {
                            move_caret_visual(-1, extend);
                        }
                        break;
                    case foundation::LogicalKey::right:
                        if (primary) {
                            move_caret_word(1, extend);
                        }
                        else {
                            move_caret_visual(1, extend);
                        }
                        break;
                    case foundation::LogicalKey::up:
                        move_caret_vertical(-1, extend);
                        break;
                    case foundation::LogicalKey::down:
                        move_caret_vertical(1, extend);
                        break;
                    case foundation::LogicalKey::home:
                        if (primary) {
                            move_caret_to_document_edge(false, extend);
                        }
                        else {
                            move_caret_to_visual_edge(false, extend);
                        }
                        break;
                    case foundation::LogicalKey::end:
                        if (primary) {
                            move_caret_to_document_edge(true, extend);
                        }
                        else {
                            move_caret_to_visual_edge(true, extend);
                        }
                        break;
                    default:
                        return false;
                }
                event.accept();
                return true;
            }
            case scene::EventType::mouse_button:
            case scene::EventType::mouse_move:
            case scene::EventType::mouse_enter:
            case scene::EventType::mouse_leave:
            case scene::EventType::mouse_wheel:
                return false;
        }
        return false;
    }

    auto EditableText::on_input(scene::InputEvent& event) -> bool {
        auto* clipboard = is_inside_tree() ? get_tree()->clipboard() : nullptr;
        return handle_input(event, clipboard);
    }

    void EditableText::on_draw(render::DrawContext& ctx) {
        const auto pos = ctx.world_transform().transform_point(foundation::NanPoint::zero());
        draw_at(ctx, pos);
    }

    auto EditableText::on_measure(foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto measured = text_.measure_layout(constraints);
        set_size(measured);
        return measured;
    }

    auto EditableText::snapshot() const -> EditSnapshot {
        return EditSnapshot {
            .value = value_,
            .caret = caret_,
            .caret_affinity = caret_affinity_,
            .selection = selection_,
        };
    }

    void EditableText::record_undo() {
        if (undo_stack_.size() == history_limit) {
            undo_stack_.erase(undo_stack_.begin());
        }
        undo_stack_.push_back(snapshot());
        redo_stack_.clear();
    }

    void EditableText::restore(EditSnapshot state) {
        value_ = std::move(state.value);
        caret_ = state.caret;
        caret_affinity_ = state.caret_affinity;
        selection_ = state.selection;
        composition_.reset();
        sync_text();
        emit_change();
    }

    void EditableText::undo() {
        if (undo_stack_.empty()) {
            return;
        }
        redo_stack_.push_back(snapshot());
        auto previous = std::move(undo_stack_.back());
        undo_stack_.pop_back();
        restore(std::move(previous));
    }

    void EditableText::redo() {
        if (redo_stack_.empty()) {
            return;
        }
        if (undo_stack_.size() == history_limit) {
            undo_stack_.erase(undo_stack_.begin());
        }
        undo_stack_.push_back(snapshot());
        auto next = std::move(redo_stack_.back());
        redo_stack_.pop_back();
        restore(std::move(next));
    }

    void EditableText::insert_text(std::string_view text) {
        if (read_only_ || text.empty()) {
            return;
        }
        record_undo();
        if (has_selection()) {
            const auto lower = std::min(selection_.anchor, selection_.focus);
            const auto upper = std::max(selection_.anchor, selection_.focus);
            value_.erase(lower, upper - lower);
            caret_ = lower;
            caret_affinity_ = text::TextAffinity::downstream;
            clear_selection();
        }
        value_.insert(caret_, text);
        composition_.reset();
        finish_edit(caret_ + text.size());
    }

    void EditableText::finish_edit(const std::size_t offset) {
        // An edit can join the surrounding text into one cluster (e.g. a flag).
        // Resolve against the new value before exposing the selection to listeners.
        caret_ = grapheme_boundary_at_or_after(value_, offset);
        caret_affinity_ = text::TextAffinity::downstream;
        clear_selection();
        sync_text();
        emit_change();
    }

    void EditableText::erase_before_caret() {
        if (caret_ == 0 || value_.empty()) {
            return;
        }
        const auto graphemes = foundation::utf8::grapheme_ranges(value_);
        const foundation::utf8::ByteRange* previous = nullptr;
        for (const auto& grapheme: graphemes) {
            if (grapheme.offset + grapheme.length <= caret_) {
                previous = &grapheme;
            }
        }
        if (previous == nullptr) {
            return;
        }
        record_undo();
        value_.erase(previous->offset, previous->length);
        finish_edit(previous->offset);
    }

    void EditableText::erase_after_caret() {
        if (caret_ >= value_.size()) {
            return;
        }
        const auto end = foundation::utf8::next_grapheme_boundary(value_, caret_);
        record_undo();
        value_.erase(caret_, end - caret_);
        finish_edit(caret_);
    }

    auto EditableText::word_range_at(const std::size_t offset) const
        -> std::pair<std::size_t, std::size_t> {
        if (value_.empty()) {
            return {0, 0};
        }
        if (masked()) {
            return {0, value_.size()};
        }
        const auto graphemes = foundation::utf8::grapheme_ranges(value_);
        if (graphemes.empty()) {
            return {0, 0};
        }
        const auto clamped = std::min(offset, value_.size());
        std::size_t index = graphemes.size() - 1;
        for (std::size_t i = 0; i < graphemes.size(); ++i) {
            if (clamped < graphemes[i].offset + graphemes[i].length) {
                index = i;
                break;
            }
        }
        const auto target = grapheme_class(value_, graphemes[index]);
        if (target == WordClass::newline) {
            return {graphemes[index].offset, graphemes[index].offset + graphemes[index].length};
        }
        std::size_t first = index;
        while (first > 0 && grapheme_class(value_, graphemes[first - 1]) == target) {
            --first;
        }
        std::size_t last = index + 1;
        while (last < graphemes.size() && grapheme_class(value_, graphemes[last]) == target) {
            ++last;
        }
        const std::size_t begin = graphemes[first].offset;
        const std::size_t end = last < graphemes.size() ? graphemes[last].offset : value_.size();
        return {begin, end};
    }

    auto EditableText::line_range_at(const std::size_t offset) const
        -> std::pair<std::size_t, std::size_t> {
        if (value_.empty()) {
            return {0, 0};
        }
        const auto clamped = std::min(offset, value_.size());
        std::size_t begin = clamped;
        while (begin > 0 && value_[begin - 1] != '\n') {
            --begin;
        }
        std::size_t end = clamped;
        while (end < value_.size() && value_[end] != '\n') {
            ++end;
        }
        return {begin, end};
    }

    void EditableText::select_word_at(const std::size_t offset) {
        const auto [begin, end] = word_range_at(offset);
        set_selection(
            TextSelection {
                .anchor = begin,
                .anchor_affinity = text::TextAffinity::downstream,
                .focus = end,
                .focus_affinity = text::TextAffinity::downstream,
            }
        );
    }

    void EditableText::select_line_at(const std::size_t offset) {
        const auto [begin, end] = line_range_at(offset);
        set_selection(
            TextSelection {
                .anchor = begin,
                .anchor_affinity = text::TextAffinity::downstream,
                .focus = end,
                .focus_affinity = text::TextAffinity::downstream,
            }
        );
    }

    void EditableText::move_caret_word(const int direction, const bool extend) {
        if (direction == 0) {
            return;
        }
        const std::size_t target = direction < 0 ? previous_word_boundary(value_, caret_, masked())
                                                 : next_word_boundary(value_, caret_, masked());
        update_selection_focus(
            text::TextCaretStop {
                .source_offset = target,
                .affinity = text::TextAffinity::downstream,
            },
            extend
        );
    }

    void EditableText::move_caret_to_document_edge(const bool end, const bool extend) {
        update_selection_focus(
            text::TextCaretStop {
                .source_offset = end ? value_.size() : 0U,
                .affinity = text::TextAffinity::downstream,
            },
            extend
        );
    }

    void EditableText::erase_word_before_caret() {
        if (read_only_ || caret_ == 0 || value_.empty()) {
            return;
        }
        const auto begin = previous_word_boundary(value_, caret_, masked());
        if (begin >= caret_) {
            return;
        }
        record_undo();
        value_.erase(begin, caret_ - begin);
        finish_edit(begin);
    }

    void EditableText::erase_word_after_caret() {
        if (read_only_ || caret_ >= value_.size()) {
            return;
        }
        const auto end = next_word_boundary(value_, caret_, masked());
        if (end <= caret_) {
            return;
        }
        record_undo();
        value_.erase(caret_, end - caret_);
        finish_edit(caret_);
    }

    void EditableText::erase_selection() {
        if (!has_selection()) {
            return;
        }
        record_undo();
        const auto lower = std::min(selection_.anchor, selection_.focus);
        const auto upper = std::max(selection_.anchor, selection_.focus);
        value_.erase(lower, upper - lower);
        composition_.reset();
        finish_edit(lower);
    }

    auto
    EditableText::line_stop_for(const std::size_t offset, const text::TextAffinity affinity) const
        -> LineStop {
        return line_stop_for_visual(visual_offset(offset), affinity);
    }

    auto EditableText::line_stop_for_visual(
        const std::size_t offset,
        const text::TextAffinity affinity
    ) const -> LineStop {
        const auto& layout = text_.layout_result();
        if (layout.lines.empty()) {
            return {};
        }
        for (std::size_t index = 0; index < layout.lines.size(); ++index) {
            const auto& line = layout.lines[index];
            const auto end = line.text_offset + line.text_length;
            if (offset < line.text_offset) {
                const auto previous = index == 0 ? 0 : index - 1;
                const auto& source = layout.lines[previous];
                return {.line_index = previous, .stop = source.caret_for_source(offset, affinity)};
            }
            if (offset > end) {
                continue;
            }
            // 软换行边界上同一个偏移同时属于前一行的行尾与后一行的行首：
            // downstream 归属后一行行首，upstream 归属前一行行尾。
            if (offset == end && affinity == text::TextAffinity::downstream
                && index + 1 < layout.lines.size() && layout.lines[index + 1].text_offset == end)
            {
                return {
                    .line_index = index + 1,
                    .stop = layout.lines[index + 1].caret_for_source(offset, affinity),
                };
            }
            return {.line_index = index, .stop = line.caret_for_source(offset, affinity)};
        }
        const auto last = layout.lines.size() - 1;
        return {
            .line_index = last,
            .stop = layout.lines[last].caret_for_source(offset, affinity),
        };
    }

    auto EditableText::caret_geometry() const -> TextCaretGeometry {
        const auto& layout = text_.layout_result();
        if (layout.lines.empty()) {
            return {};
        }
        const auto located = line_stop_for_visual(visual_caret(), caret_affinity_);
        float top = 0.0F;
        for (std::size_t index = 0; index < located.line_index; ++index) {
            top += layout.lines[index].size.get_height();
        }
        const auto& line = layout.lines[located.line_index];
        // 插入点右侧一个字素单元的宽度：取同行中位于 `located.stop.x` 右侧最近的视觉
        // 停靠点差值（兼容 LTR/RTL/BiDi，不把整行宽当作单格宽）；行尾或空行退化为
        // 半个字号兜底，使空输入框也能画出可见的空心/实心方块。
        float cell_width = 0.0F;
        for (const auto& stop: line.caret_stops) {
            const float delta = stop.x - located.stop.x;
            if (delta > 0.01F && (cell_width <= 0.0F || delta < cell_width)) {
                cell_width = delta;
            }
        }
        if (cell_width <= 0.0F) {
            cell_width = std::max(1.0F, layout.font_size * 0.5F);
        }
        return {
            .line_index = located.line_index,
            .x = located.stop.x,
            .top = top,
            .height = line.size.get_height(),
            .width = cell_width,
        };
    }

    void EditableText::move_caret_visual(const int direction, const bool extend) {
        const auto& layout = text_.layout_result();
        if (layout.lines.empty() || direction == 0) {
            return;
        }
        const auto current = line_stop_for(caret_, caret_affinity_);
        const auto& line = layout.lines[current.line_index];
        if (line.caret_stops.empty()) {
            return;
        }

        if (has_selection() && !extend) {
            const auto anchor = line_stop_for(selection_.anchor, selection_.anchor_affinity);
            const auto focus = line_stop_for(selection_.focus, selection_.focus_affinity);
            const auto visual_less = [](const LineStop& lhs, const LineStop& rhs) {
                if (lhs.line_index != rhs.line_index) {
                    return lhs.line_index < rhs.line_index;
                }
                return lhs.stop.x < rhs.stop.x;
            };
            const bool anchor_first = visual_less(anchor, focus);
            const LineStop& target =
                direction < 0 ? (anchor_first ? anchor : focus) : (anchor_first ? focus : anchor);
            update_selection_focus(target.stop, false);
            return;
        }

        auto current_index = std::size_t {0};
        float nearest = std::numeric_limits<float>::infinity();
        for (std::size_t index = 0; index < line.caret_stops.size(); ++index) {
            const auto& stop = line.caret_stops[index];
            if (stop.source_offset != current.stop.source_offset) {
                continue;
            }
            const float distance = std::abs(stop.x - current.stop.x);
            if (distance < nearest) {
                current_index = index;
                nearest = distance;
            }
        }

        if (direction < 0) {
            if (current_index > 0) {
                update_selection_focus(line.caret_stops[current_index - 1], extend);
                return;
            }
            if (current.line_index == 0) {
                return;
            }
            const auto& previous = layout.lines[current.line_index - 1];
            if (!previous.caret_stops.empty()) {
                update_selection_focus(previous.caret_stops.back(), extend);
            }
            return;
        }

        if (current_index + 1 < line.caret_stops.size()) {
            update_selection_focus(line.caret_stops[current_index + 1], extend);
            return;
        }
        if (current.line_index + 1 >= layout.lines.size()) {
            return;
        }
        const auto& next = layout.lines[current.line_index + 1];
        if (!next.caret_stops.empty()) {
            update_selection_focus(next.caret_stops.front(), extend);
        }
    }

    void EditableText::move_caret_vertical(const int direction, const bool extend) {
        const auto& layout = text_.layout_result();
        if (layout.lines.empty() || direction == 0) {
            return;
        }
        const auto current = line_stop_for(caret_, caret_affinity_);
        if (direction < 0) {
            if (current.line_index == 0) {
                return;
            }
        }
        else if (current.line_index + 1 >= layout.lines.size()) {
            return;
        }
        const auto target_index = direction < 0 ? current.line_index - 1 : current.line_index + 1;
        const auto& target_line = layout.lines[target_index];
        if (target_line.caret_stops.empty()) {
            return;
        }
        update_selection_focus(target_line.caret_for_x(current.stop.x), extend);
    }

    void EditableText::move_caret_to_visual_edge(const bool end, const bool extend) {
        const auto& layout = text_.layout_result();
        if (layout.lines.empty()) {
            return;
        }
        const auto current = line_stop_for(caret_, caret_affinity_);
        const auto& stops = layout.lines[current.line_index].caret_stops;
        if (stops.empty()) {
            return;
        }
        update_selection_focus(end ? stops.back() : stops.front(), extend);
    }

    void EditableText::update_selection_focus(const text::TextCaretStop stop, const bool extend) {
        const auto resolved = value_offset(stop.source_offset);
        if (!extend) {
            selection_.anchor = resolved;
            selection_.anchor_affinity = stop.affinity;
        }
        selection_.focus = resolved;
        selection_.focus_affinity = stop.affinity;
        caret_ = resolved;
        caret_affinity_ = stop.affinity;
        reset_caret_blink_phase();
        mark_paint_dirty();
    }

    void EditableText::sync_text() {
        rebuild_visual();
        text_.set_text(visual_text_);
        mark_layout_dirty();
        (void)text_.measure_layout(last_layout_constraints());
        set_size(text_.size());
        reset_caret_blink_phase();
    }

    auto EditableText::masked() const noexcept -> bool {
        return text_input_purpose_ == scene::TextInputPurpose::password;
    }

    auto EditableText::visual_offset(const std::size_t value_offset) const -> std::size_t {
        if (value_to_visual_.empty()) {
            return 0;
        }
        return value_to_visual_[std::min(value_offset, value_to_visual_.size() - 1)];
    }

    auto EditableText::value_offset(const std::size_t visual_offset) const -> std::size_t {
        if (visual_to_value_.empty()) {
            return 0;
        }
        return visual_to_value_[std::min(visual_offset, visual_to_value_.size() - 1)];
    }

    auto EditableText::visual_caret() const -> std::size_t {
        return composing_ ? composition_visual_caret_ : visual_offset(caret_);
    }

    auto EditableText::visual_selection() const -> TextSelection {
        return TextSelection {
            .anchor = visual_offset(selection_.anchor),
            .anchor_affinity = selection_.anchor_affinity,
            .focus = visual_offset(selection_.focus),
            .focus_affinity = selection_.focus_affinity,
        };
    }

    void EditableText::rebuild_visual() {
        const bool mask = masked();
        const auto caret = std::min(caret_, value_.size());
        const auto prefix = map_text(std::string_view(value_).substr(0, caret), mask);
        const auto suffix = map_text(std::string_view(value_).substr(caret), mask);

        const bool has_composition = composition_ && !composition_->text.empty();
        const auto composition = has_composition
            ? map_text(composition_->text, mask)
            : MappedText {.text = {}, .from_source = {0}, .to_source = {0}};

        visual_text_ = prefix.text + composition.text + suffix.text;
        value_to_visual_.assign(value_.size() + 1, 0);
        for (std::size_t index = 0; index < prefix.from_source.size(); ++index) {
            value_to_visual_[index] = prefix.from_source[index];
        }

        const auto composition_begin = prefix.text.size();
        const auto composition_end = composition_begin + composition.text.size();
        value_to_visual_[caret] = composition_begin;
        for (std::size_t index = 1; index < suffix.from_source.size(); ++index) {
            value_to_visual_[caret + index] = composition_end + suffix.from_source[index];
        }

        visual_to_value_.assign(visual_text_.size() + 1, caret);
        for (std::size_t index = 0; index < prefix.to_source.size(); ++index) {
            visual_to_value_[index] = prefix.to_source[index];
        }
        for (std::size_t index = 0; index < composition.to_source.size(); ++index) {
            visual_to_value_[composition_begin + index] = caret;
        }
        for (std::size_t index = 1; index < suffix.to_source.size(); ++index) {
            visual_to_value_[composition_end + index] = caret + suffix.to_source[index];
        }

        composition_visual_begin_ = composition_begin;
        composition_visual_end_ = composition_end;
        composing_ = has_composition;
        composition_visual_caret_ = composition_begin;
        if (has_composition) {
            const auto selection =
                std::min(composition_->selection_start, composition_->text.size());
            composition_visual_caret_ = composition_begin + composition.from_source[selection];
        }
    }

    void EditableText::emit_change() {
        if (on_change_) {
            // A listener can format the field with set_value() before later listeners run.
            const auto committed = value_;
            on_change_(committed);
        }
    }

} // namespace nandina::widget::primitives
