//
// widget/text_area — semantic multi-line text input shell.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_TEXT_AREA_HPP
#define NANDINA_EXPERIMENT_WIDGET_TEXT_AREA_HPP

#include "../reactive/event.hpp"
#include "../scene/text_input_service.hpp"
#include "../theme/design_system.hpp"
#include "../theme/theme.hpp"
#include "primitives/editable_text.hpp"
#include "primitives/text.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nandina::widget::internal
{
    class ScrollbarOverlayController;
    struct ScrollbarViewportSpec;
} // namespace nandina::widget::internal

namespace nandina::widget
{
    class DropdownMenu;

    /**
     * 多行纯文本输入。
     *
     * 与 TextField 共享 `primitives::EditableText` 的值 / 插入符 / 选区 / 组合输入 /
     * 撤销重做 / 剪贴板 / 命中测试；自身只负责多行外壳：按宽度软换行、`\n` 硬换行、
     * 垂直滚动与行数驱动的默认高度。Enter 插入换行，不触发提交。
     */
    class TextArea: public scene::NanControl {
    public:
        explicit TextArea(std::string value = {}, theme::NanTheme theme = theme::default_theme());
        ~TextArea() override;

        [[nodiscard]] static auto
        create(std::string value = {}, theme::NanTheme theme = theme::default_theme())
            -> std::shared_ptr<TextArea>;

        void set_value(std::string value);
        [[nodiscard]] auto value() const -> std::string_view;

        void set_placeholder(std::string placeholder);
        [[nodiscard]] auto placeholder() const -> std::string_view;

        void set_read_only(bool value);
        [[nodiscard]] auto read_only() const -> bool;

        void set_disabled(bool value);
        [[nodiscard]] auto disabled() const -> bool;

        /// 可见行数：决定默认高度（行数 × 行高 + 垂直内边距），内容超出后垂直滚动。
        void set_rows(int rows);
        [[nodiscard]] auto rows() const -> int;

        void set_on_change(std::function<void(std::string_view)> callback);
        [[nodiscard]] auto value_changed() const -> const reactive::Event<std::string_view>&;

        void set_theme(theme::NanTheme theme);
        [[nodiscard]] auto theme_ref() const -> const theme::NanTheme&;
        /// 类型化字段覆盖：只覆盖明确指定的配方字段，系统切换后保留并跟随新快照重解析。
        void set_override(theme::TextAreaRecipeRule rule);

        [[nodiscard]] auto visual_state() const -> theme::TextAreaVisualState;
        [[nodiscard]] auto resolved_style() const -> theme::ResolvedTextAreaStyle;

        [[nodiscard]] auto editable_text() -> primitives::EditableText&;
        [[nodiscard]] auto editable_text() const -> const primitives::EditableText&;

        /// 当前垂直滚动偏移（逻辑像素，x 恒为 0）。与 ScrollView::scroll_offset 同口径。
        [[nodiscard]] auto scroll_offset() const -> foundation::NanPoint;
        void set_scrollbar_visibility(scene::ScrollbarVisibility visibility);
        [[nodiscard]] auto scrollbar_visibility() const noexcept -> scene::ScrollbarVisibility;
        void set_scroll_behavior(scene::ScrollBehavior behavior);
        [[nodiscard]] auto scroll_behavior() const noexcept -> scene::ScrollBehavior;

        void set_text_pipeline(text::TextPipeline pipeline);
        [[nodiscard]] auto text_pipeline() const -> text::TextPipeline;
        void apply_default_text_pipeline(const text::TextPipeline& pipeline) override;
        void apply_font_context(text::FontContext& context) override;
        void on_style_context_changed(const theme::ResolvedStyleContext& context) override;
        void on_theme_changed(const theme::ThemeManager& manager) override;
        void on_theme_motion_changed(const theme::ThemeManager& manager) override;
        void on_theme_context_removed() override;
        void set_font(theme::FontRequest request);
        void set_font_family(resource::ResourceKey family);
        void set_font_weight(int weight);
        void set_font_slant(theme::FontSlant slant);

        [[nodiscard]] auto is_focusable() const -> bool override;

        [[nodiscard]] auto text_input_target() -> scene::ITextInputTarget* override;
        [[nodiscard]] auto text_input_caret_rect() -> foundation::NanRect override;

        /// 会话启动时的输入法提示。密码用途同时掩码显示与语义值，value() 仍返回原文。
        void set_input_purpose(scene::TextInputPurpose purpose);
        [[nodiscard]] auto input_purpose() const -> scene::TextInputPurpose;

        /// 是否启用内置右键编辑菜单（撤销/重做/剪切/复制/粘贴/全选）；默认开启。
        void set_context_menu_enabled(bool enabled);
        [[nodiscard]] auto context_menu_enabled() const noexcept -> bool;
        [[nodiscard]] auto is_context_menu_open() const noexcept -> bool;

        /// 输入光标外观（形状/闪烁）：委托给内部 `primitives::EditableText`。
        /// 默认 `CaretShape::bar` + 不闪烁，保持历史静态竖线行为。
        void set_caret_style(CaretStyle style);
        [[nodiscard]] auto caret_style() const -> CaretStyle;
        void set_caret_shape(CaretShape shape);
        [[nodiscard]] auto caret_shape() const -> CaretShape;
        void set_caret_blink(bool enabled);
        [[nodiscard]] auto caret_blink() const -> bool;
        /// 单个闪烁相位（显示或隐藏）的持续秒数；`<= 0` 回退默认 `0.53`。
        void set_caret_blink_interval(float seconds);
        [[nodiscard]] auto caret_blink_interval() const -> float;

        /// Editable targets keep a visible hint even for pointer focus (D1 phase 1).
        [[nodiscard]] auto focus_hint_requirement() const -> scene::FocusHintRequirement override;
        auto on_input_capture(scene::InputEvent& event) -> bool override;
        auto on_input(scene::InputEvent& event) -> bool override;
        auto on_draw(render::DrawContext& ctx) -> void override;
        void on_draw_overlay(render::DrawContext& ctx) override;
        /// 光标闪烁相位推进（`primitives::EditableText` 是 detached 成员，不参与场景树 process）。
        void on_process(float dt) override;

    protected:
        void on_exit_tree() override;
        [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override;
        void on_layout() override;
        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override;
        auto on_semantics_action(const semantics::ActionRequest& request) -> bool override;

    private:
        enum class DragSelectionMode : std::uint8_t {
            character,
            word,
            line,
        };

        [[nodiscard]] auto scrollbar_spec() const -> internal::ScrollbarViewportSpec;
        void apply_theme();
        void place_caret(foundation::NanPoint screen_point, bool extend);
        void extend_drag_selection(foundation::NanPoint screen_point);
        void open_context_menu(foundation::NanPoint screen_point);
        void execute_context_menu_command(std::string_view command_id);
        void update_scroll(float viewport_height);
        [[nodiscard]] auto content_constraints(foundation::NanLayoutConstraints constraints) const
            -> foundation::NanLayoutConstraints;
        [[nodiscard]] auto content_height() const -> float;
        [[nodiscard]] auto viewport_height() const -> float;
        [[nodiscard]] auto maximum_scroll_y() const -> float;

        primitives::EditableText edit_;
        primitives::Text placeholder_;
        /// 解析用的设计系统快照（树内 = ThemeManager 的有效快照；detached = 回退）。
        std::shared_ptr<const theme::DesignSystem> system_;
        theme::ColorAppearance appearance_ = theme::ColorAppearance::light;
        /// theme_ref() 兼容视图（tokens + 当前外观 palette）。
        theme::NanTheme theme_view_;
        /// 类型化字段覆盖（每次解析时按当前系统重应用，不冻结）。
        std::optional<theme::TextAreaRecipeRule> override_;
        /// set_theme(NanTheme) 整份覆盖后不再跟随系统切换。
        bool system_explicit_ = false;
        bool font_explicit_ = false;
        /// set_rows 显式覆盖后不再跟随配方默认行数。
        bool rows_explicit_ = false;
        float padding_x_ = 0.0F;
        float padding_y_ = 0.0F;
        float line_height_ = 0.0F;
        int rows_ = 3;
        float scroll_y_ = 0.0F;
        std::optional<foundation::NanPoint> wheel_caret_;
        scene::ScrollbarVisibility scrollbar_visibility_ = scene::ScrollbarVisibility::automatic;
        scene::ScrollBehavior scroll_behavior_ = scene::ScrollBehavior::automatic;
        std::unique_ptr<internal::ScrollbarOverlayController> scrollbar_;
        bool focused_ = false;
        bool dragging_ = false;
        DragSelectionMode drag_mode_ = DragSelectionMode::character;
        std::pair<std::size_t, std::size_t> drag_origin_range_ {0, 0};
        foundation::NanPoint last_drag_screen_pos_ {};
        std::chrono::steady_clock::time_point last_click_time_ {};
        foundation::NanPoint last_click_pos_ {};
        int click_count_ = 0;
        bool context_menu_enabled_ = true;
        std::shared_ptr<DropdownMenu> context_menu_;
        bool read_only_ = false;
        bool disabled_ = false;
        std::function<void(std::string_view)> on_change_;
        reactive::Event<std::string_view> value_changed_;
    };

} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_TEXT_AREA_HPP
