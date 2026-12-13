//
// widget/alert_dialog - modal dialog constrained to "the user must choose".
//

#include "alert_dialog.hpp"

#include "internal/text_style_bridge.hpp"

#include "button.hpp"
#include "dialog.hpp"
#include "layout.hpp"
#include "primitives/text.hpp"

#include "../render/draw_context.hpp"
#include "../scene/scene_tree.hpp"
#include "../theme/theme_manager.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace nandina::widget
{
    namespace
    {
        void require_non_empty(const std::string_view value, const char* what) {
            if (value.empty()) {
                throw std::invalid_argument(std::string {"AlertDialog: "} + what + " is required");
            }
        }

        void require_positive_finite(const float value, const char* what) {
            if (!std::isfinite(value) || value <= 0.0F) {
                throw std::invalid_argument(
                    std::string {"AlertDialog: "} + what + " must be finite and positive"
                );
            }
        }

        [[nodiscard]] constexpr auto to_dialog_overflow(const text::TextOverflow overflow) noexcept
            -> theme::DialogDescriptionOverflow {
            return overflow == text::TextOverflow::ellipsis
                ? theme::DialogDescriptionOverflow::ellipsis
                : theme::DialogDescriptionOverflow::clip;
        }

        [[nodiscard]] constexpr auto
        to_text_overflow(const theme::DialogDescriptionOverflow overflow) noexcept
            -> text::TextOverflow {
            return overflow == theme::DialogDescriptionOverflow::ellipsis
                ? text::TextOverflow::ellipsis
                : text::TextOverflow::clip;
        }
    } // namespace

    // Keep the normal Text pipeline and semantics. DialogPanel measures the title first,
    // but passes the entire panel height to each slot, including this one.
    class AlertDialog::DescriptionSlot final: public primitives::Text {
    public:
        DescriptionSlot(std::string text, std::shared_ptr<Flex> footer):
            Text(std::move(text)),
            footer_(std::move(footer)) {}

        void set_metrics(const theme::ResolvedDialogMetrics& metrics) {
            padding_y_ = metrics.padding_y;
            gap_ = metrics.gap;
        }

        void on_draw(render::DrawContext& context) override {
            if (width() <= 0.0F || height() <= 0.0F) {
                return;
            }
            // The text backend retains one ellipsized line even for a partial line box.
            if (overflow() == text::TextOverflow::ellipsis && measured_text_height() > height()) {
                const auto world =
                    render::world_bounds_from_local(context.world_transform(), local_rect());
                const float overhang =
                    context.logical_to_screen(text::glyph_overhang_allowance(laid_out_font_size()));
                const auto clip_rect = foundation::NanRect::from_xywh(
                    world.get_left(),
                    world.get_top(),
                    world.get_width() + overhang,
                    world.get_height()
                );
                auto clip = context.clip().push(clip_rect);
                draw_in(context, world);
                return;
            }
            Text::on_draw(context);
        }

    protected:
        [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override {
            if (overflow() != text::TextOverflow::ellipsis || !std::isfinite(constraints.max_height)
                || parent() == nullptr || parent()->child_count() == 0 || footer_ == nullptr)
            {
                return Text::on_measure(constraints);
            }
            // AlertDialog always installs title, description and action row in that order.
            const auto* header_node = parent()->get_child(0);
            const auto* header =
                header_node != nullptr && header_node != this ? header_node->as_control() : nullptr;
            const float header_height =
                header != nullptr ? header->measured_size().get_height() : 0.0F;
            const float footer_height = footer_->measure_layout(constraints).get_height();
            const float gaps = header_height > 0.0F ? 2.0F * gap_ : gap_;
            const float used = 2.0F * padding_y_ + header_height + gaps + footer_height;
            const float available = std::max(0.0F, constraints.max_height - used);
            if (available == 0.0F) {
                set_size(foundation::NanSize::zero());
                return foundation::NanSize::zero();
            }
            // Avoid losing an exact-fit line to rounding after subtracting the chrome, while
            // staying strictly below scene::layout_size_epsilon (0.001F) to prevent size ping-pong.
            constexpr float kHeightTolerance = 5.0e-4F;
            constraints.max_height = available + kHeightTolerance;
            const auto measured = Text::on_measure(constraints);
            return foundation::NanSize(
                measured.get_width(),
                std::min(measured_text_height(), available)
            );
        }

    private:
        std::shared_ptr<Flex> footer_;
        float padding_y_ = 0.0F;
        float gap_ = 0.0F;
    };

    AlertDialog::AlertDialog(std::string title, std::string description, theme::NanTheme theme):
        title_(std::move(title)),
        description_(std::move(description)) {
        // 约束 1：alertdialog 的读屏契约要求有描述（见文件头）。
        require_non_empty(description_, "description");

        dialog_ = std::make_shared<Dialog>(theme);
        // 约束 3：不可被外部点击 / Escape 关闭 —— 这是本组件与 Dialog 的全部差别。
        dialog_->set_dismissible(false);
        dialog_->set_alert_semantics(true);
        dialog_->set_title(title_);

        cancel_button_ = Button::create(cancel_text_, theme);
        cancel_button_->set_tone(theme::ButtonTone::neutral);
        cancel_button_->set_on_click([this] {
            if (!is_open()) {
                return;
            }
            const auto keep_alive = weak_from_this().lock();
            if (auto callback = on_cancel_) {
                callback();
            }
            close();
        });

        confirm_button_ = Button::create(confirm_text_, theme);
        confirm_button_->set_tone(confirm_tone_);
        confirm_button_->set_on_click([this] {
            if (!is_open()) {
                return;
            }
            const auto keep_alive = weak_from_this().lock();
            if (auto callback = on_confirm_) {
                callback();
            }
            close();
        });

        actions_ = std::make_shared<Flex>(LayoutAxis::horizontal);
        actions_->set_gap(8.0F);
        actions_->set_main_alignment(LayoutAlignment::end);
        actions_->set_cross_alignment(LayoutAlignment::center);
        actions_->add(cancel_button_);
        actions_->add(confirm_button_);

        description_text_ = std::make_shared<DescriptionSlot>(description_, actions_);
        (void)dialog_->set_content(description_text_);
        (void)dialog_->set_footer(actions_);

        add_child(dialog_);
        apply_text_styles();
        set_visible(true);
    }

    AlertDialog::~AlertDialog() = default;

    auto AlertDialog::create(std::string title, std::string description, theme::NanTheme theme)
        -> std::shared_ptr<AlertDialog> {
        return std::make_shared<AlertDialog>(std::move(title), std::move(description), theme);
    }

    // ─── 文本 ────────────────────────────────────────────────────────────

    void AlertDialog::set_title(std::string title) {
        title_ = std::move(title);
        dialog_->set_title(title_);
    }

    auto AlertDialog::title() const -> std::string_view {
        return title_;
    }

    void AlertDialog::set_description(std::string description) {
        require_non_empty(description, "description");
        description_ = std::move(description);
        description_text_->set_text(description_);
        mark_layout_dirty();
    }

    auto AlertDialog::description() const -> std::string_view {
        return description_;
    }

    // ─── 动作 ────────────────────────────────────────────────────────────

    void AlertDialog::set_cancel_text(std::string text) {
        cancel_text_ = std::move(text);
        rebuild_actions();
    }

    auto AlertDialog::cancel_text() const -> std::string_view {
        return cancel_text_;
    }

    void AlertDialog::set_confirm_text(std::string text) {
        // 约束 2：它不可关闭，没有确认动作就会把用户困在模态里（见文件头）。
        require_non_empty(text, "confirm text");
        confirm_text_ = std::move(text);
        rebuild_actions();
    }

    auto AlertDialog::confirm_text() const -> std::string_view {
        return confirm_text_;
    }

    void AlertDialog::set_confirm_tone(const theme::ButtonTone tone) {
        confirm_tone_ = tone;
        confirm_button_->set_tone(tone);
    }

    auto AlertDialog::confirm_tone() const -> theme::ButtonTone {
        return confirm_tone_;
    }

    void AlertDialog::set_on_confirm(std::function<void()> callback) {
        on_confirm_ = std::move(callback);
    }

    void AlertDialog::set_on_cancel(std::function<void()> callback) {
        on_cancel_ = std::move(callback);
    }

    void AlertDialog::set_on_close(std::function<void()> callback) {
        dialog_->set_on_close(std::move(callback));
    }

    // ─── 状态 ────────────────────────────────────────────────────────────

    void AlertDialog::open() {
        apply_text_styles();
        dialog_->open();
    }

    void AlertDialog::close() {
        dialog_->close();
    }

    auto AlertDialog::is_open() const -> bool {
        return dialog_->is_open();
    }

    // ─── 描述溢出与面板宽度 ──────────────────────────────────────────────

    void AlertDialog::set_description_max_lines(const int lines) {
        const int clamped = std::max(0, lines);
        if (description_max_lines_.has_value() && *description_max_lines_ == clamped) {
            return;
        }
        description_max_lines_ = clamped;
        sync_dialog_override();
    }

    void AlertDialog::clear_description_max_lines() {
        if (!description_max_lines_.has_value()) {
            return;
        }
        description_max_lines_.reset();
        sync_dialog_override();
    }

    auto AlertDialog::description_max_lines() const -> int {
        return resolved_style().description_max_lines;
    }

    void AlertDialog::set_description_overflow(const text::TextOverflow overflow) {
        const auto mapped = to_dialog_overflow(overflow);
        if (description_overflow_.has_value() && *description_overflow_ == mapped) {
            return;
        }
        description_overflow_ = mapped;
        sync_dialog_override();
    }

    void AlertDialog::clear_description_overflow() {
        if (!description_overflow_.has_value()) {
            return;
        }
        description_overflow_.reset();
        sync_dialog_override();
    }

    auto AlertDialog::description_overflow() const -> text::TextOverflow {
        return to_text_overflow(resolved_style().description_overflow);
    }

    void AlertDialog::set_panel_width(const float width) {
        require_positive_finite(width, "panel_width");
        if (panel_width_.has_value() && *panel_width_ == width) {
            return;
        }
        panel_width_ = width;
        sync_dialog_override();
        mark_layout_dirty();
    }

    void AlertDialog::clear_panel_width() {
        if (!panel_width_.has_value()) {
            return;
        }
        panel_width_.reset();
        sync_dialog_override();
        mark_layout_dirty();
    }

    auto AlertDialog::has_panel_width_override() const noexcept -> bool {
        return panel_width_.has_value();
    }

    auto AlertDialog::panel_width() const -> float {
        return resolved_style().metrics.panel_width;
    }

    void AlertDialog::set_panel_max_width(const float width) {
        require_positive_finite(width, "panel_max_width");
        if (panel_max_width_.has_value() && *panel_max_width_ == width) {
            return;
        }
        panel_max_width_ = width;
        sync_dialog_override();
        mark_layout_dirty();
    }

    void AlertDialog::clear_panel_max_width() {
        if (!panel_max_width_.has_value()) {
            return;
        }
        panel_max_width_.reset();
        sync_dialog_override();
        mark_layout_dirty();
    }

    auto AlertDialog::panel_max_width() const noexcept -> std::optional<float> {
        return panel_max_width_;
    }

    // ─── 主题 ────────────────────────────────────────────────────────────

    void AlertDialog::set_theme(theme::NanTheme theme) {
        dialog_->set_theme(theme);
        cancel_button_->set_theme(theme);
        confirm_button_->set_theme(theme);
        sync_dialog_override();
    }

    auto AlertDialog::theme_ref() const -> const theme::NanTheme& {
        return dialog_->theme_ref();
    }

    void AlertDialog::set_override(theme::DialogRecipeRule rule) {
        override_ = std::move(rule);
        sync_dialog_override();
    }

    auto AlertDialog::resolved_style() const -> theme::ResolvedDialogStyle {
        return dialog_->resolved_style();
    }

    void AlertDialog::apply_default_text_pipeline(const text::TextPipeline& pipeline) {
        dialog_->apply_default_text_pipeline(pipeline);
        description_text_->apply_default_text_pipeline(pipeline);
        cancel_button_->apply_default_text_pipeline(pipeline);
        confirm_button_->apply_default_text_pipeline(pipeline);
    }

    void AlertDialog::apply_font_context(text::FontContext& context) {
        dialog_->apply_font_context(context);
        description_text_->apply_font_context(context);
        cancel_button_->apply_font_context(context);
        confirm_button_->apply_font_context(context);
    }

    void AlertDialog::on_style_context_changed(const theme::ResolvedStyleContext& context) {
        dialog_->on_style_context_changed(context);
        apply_text_styles();
    }

    void AlertDialog::on_theme_changed(const theme::ThemeManager& manager) {
        dialog_->on_theme_changed(manager);
        cancel_button_->on_theme_changed(manager);
        confirm_button_->on_theme_changed(manager);
        sync_dialog_override();
    }

    void AlertDialog::on_theme_motion_changed(const theme::ThemeManager& manager) {
        dialog_->on_theme_motion_changed(manager);
        if (!cancel_button_->is_inside_tree()) {
            cancel_button_->on_theme_motion_changed(manager);
        }
        if (!confirm_button_->is_inside_tree()) {
            confirm_button_->on_theme_motion_changed(manager);
        }
    }

    void AlertDialog::on_theme_context_removed() {
        dialog_->on_theme_context_removed();
        if (!cancel_button_->is_inside_tree()) {
            cancel_button_->on_theme_context_removed();
        }
        if (!confirm_button_->is_inside_tree()) {
            confirm_button_->on_theme_context_removed();
        }
    }

    // ─── 生命周期 ────────────────────────────────────────────────────────

    auto AlertDialog::z_index_hint() const -> int {
        return dialog_->z_index_hint();
    }

    void AlertDialog::on_exit_tree() {
        dialog_->on_exit_tree();
    }

    auto AlertDialog::on_measure(const foundation::NanLayoutConstraints constraints)
        -> foundation::NanSize {
        // 本节点只是内部 Dialog 在布局里的占位（与 Popover 之于触发控件同理）。
        return constraints.constrain(dialog_->measure_layout(constraints));
    }

    void AlertDialog::on_layout() {
        dialog_->layout_to(local_rect());
    }

    // ─── 内部 ────────────────────────────────────────────────────────────

    void AlertDialog::set_overlay_service(scene::OverlayHost* host) noexcept {
        dialog_->set_overlay_service(host);
    }

    void AlertDialog::sync_dialog_override() {
        auto effective = override_;
        if (panel_width_) {
            effective.metrics_panel_width = theme::ThemeScalar::literal(*panel_width_);
        }
        if (panel_max_width_) {
            auto style = theme::resolve_dialog(*dialog_->system_, dialog_->appearance_);
            theme::apply_rule(*dialog_->system_, dialog_->appearance_, style, effective);
            effective.metrics_panel_width =
                theme::ThemeScalar::literal(std::min(style.metrics.panel_width, *panel_max_width_));
        }
        if (description_max_lines_) {
            effective.description_max_lines = *description_max_lines_;
        }
        if (description_overflow_) {
            effective.description_overflow = *description_overflow_;
        }
        dialog_->set_override(std::move(effective));
        apply_text_styles();
    }

    void AlertDialog::apply_text_styles() {
        const auto style = resolved_style();
        description_text_->set_metrics(style.metrics);
        const auto& context = resolved_style_context();
        text::TextStyle text_style {
            .color = context.text_color_from_context ? context.text_color : style.description.color,
            .font_size =
                context.font_size_from_context ? context.font_size : style.description.font_size,
            .font = context.font_from_context ? context.font : description_text_->font(),
            .wrap = text::TextWrap::wrap,
            .overflow = to_text_overflow(style.description_overflow),
            .max_lines = style.description_max_lines,
        };
        internal::apply_type_metrics(text_style, style.description, context.font_from_context);
        if (!description_text_->style().approx_equals(text_style)) {
            description_text_->set_style(text_style);
            mark_layout_dirty();
        }
    }

    void AlertDialog::rebuild_actions() {
        cancel_button_->set_text(cancel_text_);
        confirm_button_->set_text(confirm_text_);
        // 取消文案留空表示"只留确认一条出路"：把按钮从动作行里摘掉，而不是显示一个空按钮。
        const bool want_cancel = !cancel_text_.empty();
        const bool has_cancel = actions_->child_count() > 1;
        if (want_cancel && !has_cancel) {
            (void)actions_->add(cancel_button_);
        }
        else if (!want_cancel && has_cancel) {
            actions_->remove_and_delete(*cancel_button_);
        }
        mark_layout_dirty();
    }
} // namespace nandina::widget
