//
// widget/avatar - circular initials badge (pure display; image later).
//

#include "avatar.hpp"

#include "internal/text_style_bridge.hpp"

#include "../foundation/utf8.hpp"
#include "../render/draw_context.hpp"
#include "../theme/theme_manager.hpp"
#include "primitives/box_painter.hpp"

#include <utility>

namespace nandina::widget
{
    namespace
    {
        // Unicode White_Space, independent of the process locale.
        [[nodiscard]] auto is_word_space(char32_t cp) -> bool {
            return (cp >= U'\t' && cp <= U'\r') || cp == U' ' || cp == 0x85 || cp == 0xA0
                || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 || cp == 0x2029
                || cp == 0x202F || cp == 0x205F || cp == 0x3000;
        }

        [[nodiscard]] auto uppercase_initial(char32_t cp) -> std::string {
            return foundation::utf8::encode(cp >= U'a' && cp <= U'z' ? cp - U'a' + U'A' : cp);
        }
    } // namespace

    Avatar::Avatar(std::string name, theme::NanTheme theme): name_(std::move(name)) {
        system_ = theme::design_system_shared_from_theme(theme);
        theme_view_ = theme;
        text_.set_text(initials());
        apply_text_style();
        const auto style = resolved_style();
        set_size(foundation::NanSize(style.metrics.box_size, style.metrics.box_size));
    }

    auto Avatar::create(std::string name, theme::NanTheme theme) -> std::shared_ptr<Avatar> {
        return std::make_shared<Avatar>(std::move(name), theme);
    }

    void Avatar::set_name(std::string name) {
        name_ = std::move(name);
        text_.set_text(initials());
        mark_layout_dirty();
        mark_semantics_dirty();
    }

    auto Avatar::name() const -> std::string_view {
        return name_;
    }

    void Avatar::set_initials_mode(const AvatarInitials mode) {
        if (initials_mode_ == mode) {
            return;
        }
        initials_mode_ = mode;
        text_.set_text(initials());
        mark_dirty(scene::DirtyFlags::paint);
    }

    auto Avatar::initials_mode() const -> AvatarInitials {
        return initials_mode_;
    }

    auto Avatar::initials() const -> std::string {
        const auto decoded = foundation::utf8::decode(name_);
        if (initials_mode_ == AvatarInitials::first) {
            return decoded.empty() ? std::string {} : uppercase_initial(decoded.front().value);
        }

        std::string result;
        bool word_start = true;
        int words = 0;
        for (const auto& cp: decoded) {
            if (is_word_space(cp.value)) {
                word_start = true;
                continue;
            }
            if (!word_start) {
                continue;
            }
            word_start = false;
            const auto end = foundation::utf8::next_grapheme_boundary(name_, cp.byte_offset);
            const auto tail = cp.byte_offset + cp.byte_length;
            result += uppercase_initial(cp.value);
            result.append(name_, tail, end - tail);
            if (++words == 2) {
                break;
            }
        }
        return result;
    }

    void Avatar::set_theme(theme::NanTheme theme) {
        system_ = theme::design_system_shared_from_theme(theme);
        system_explicit_ = true;
        theme_view_ = theme;
        apply_text_style();
        mark_layout_dirty();
    }

    auto Avatar::theme_ref() const -> const theme::NanTheme& {
        return theme_view_;
    }

    void Avatar::set_override(theme::AvatarRecipeRule rule) {
        override_ = std::move(rule);
        apply_text_style();
        mark_dirty(scene::DirtyFlags::paint | scene::DirtyFlags::layout);
    }

    auto Avatar::resolved_style() const -> theme::ResolvedAvatarStyle {
        auto style = theme::resolve_avatar(*system_, appearance_);
        if (override_) {
            theme::apply_rule(*system_, appearance_, style, *override_);
        }
        return style;
    }

    void Avatar::set_text_pipeline(text::TextPipeline pipeline) {
        text_.set_text_pipeline(std::move(pipeline));
        mark_layout_dirty();
    }

    void Avatar::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        text_.apply_default_text_pipeline(pipeline);
        mark_layout_dirty();
    }

    void Avatar::apply_font_context(text::FontContext& context) {
        text_.apply_font_context(context);
        mark_layout_dirty();
    }

    void Avatar::on_style_context_changed(const theme::ResolvedStyleContext&) {
        apply_text_style();
        mark_layout_dirty();
    }

    void Avatar::on_theme_changed(const theme::ThemeManager& manager) {
        appearance_ = manager.appearance();
        if (!system_explicit_) {
            system_ = manager.design_system_shared();
            theme_view_ = theme::NanTheme {system_->tokens, system_->palette(appearance_)};
        }
        apply_text_style();
        mark_layout_dirty();
    }

    void Avatar::on_draw(render::DrawContext& context) {
        const auto style = resolved_style();
        const auto world = render::world_bounds_from_local(context.world_transform(), local_rect());
        primitives::BoxPainter::paint(context, world, style.container, context.opacity());

        apply_text_style();
        (void)text_.measure_layout(foundation::NanLayoutConstraints::loose());
        const float text_height = context.logical_to_screen(text_.measured_text_height());
        const float text_width = context.logical_to_screen(text_.measured_text_width());
        const auto text_position = foundation::NanPoint(
            world.get_left() + (world.get_width() - text_width) * 0.5F,
            world.get_top() + (world.get_height() - text_height) * 0.5F
        );
        text_.draw_at(context, text_position);
    }

    auto Avatar::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        const auto style = resolved_style();
        const float size = style.metrics.box_size;
        return constraints.constrain(foundation::NanSize(size, size));
    }

    auto Avatar::semantics_properties() const -> semantics::Properties {
        return {
            .role = semantics::Role::generic,
            .label = name_,
        };
    }

    void Avatar::apply_text_style() {
        const auto style = resolved_style();
        const auto& context = resolved_style_context();
        text::TextStyle text_style {
            .color = context.text_color_from_context ? context.text_color : style.label.color,
            .font_size = context.font_size_from_context ? context.font_size : style.label.font_size,
            .font = context.font_from_context ? context.font : text_.font(),
            .overflow = theme::TextOverflow::clip,
            .max_lines = 1,
        };
        internal::apply_type_metrics(text_style, style.label, context.font_from_context);
        if (!text_.style().approx_equals(text_style)) {
            text_.set_style(text_style);
        }
    }
} // namespace nandina::widget
