//
// widget/tabs - horizontal tab bar with single selection and roving keyboard focus.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_TABS_HPP
#define NANDINA_EXPERIMENT_WIDGET_TABS_HPP

#include "../foundation/motion/animated_property.hpp"
#include "../reactive/event.hpp"
#include "../scene/control.hpp"
#include "../theme/design_system.hpp"
#include "primitives/text.hpp"
#include "roving_focus.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nandina::widget
{
    class Tabs: public scene::NanControl {
    public:
        explicit Tabs(
            std::vector<std::string> labels = {},
            theme::NanTheme theme = theme::default_theme()
        );
        ~Tabs() override;

        [[nodiscard]] static auto
        create(std::vector<std::string> labels = {}, theme::NanTheme theme = theme::default_theme())
            -> std::shared_ptr<Tabs>;

        void set_labels(std::vector<std::string> labels);
        [[nodiscard]] auto label_count() const -> std::size_t;
        [[nodiscard]] auto label(std::size_t index) const -> std::string_view;

        /// 静默设置选中索引（越界钳制），不触发事件。
        void set_selected_index(int index);
        [[nodiscard]] auto selected_index() const -> int;
        [[nodiscard]] auto selected_label() const -> std::string_view;
        /// 用户激活：选中并触发事件。
        void select(int index);

        void set_disabled(bool disabled);
        [[nodiscard]] auto disabled() const -> bool;

        void set_on_change(std::function<void(int)> callback);
        [[nodiscard]] auto selection_changed() const -> const reactive::Event<int>&;

        /// 高级接口：以完整 NanTheme 覆盖控件主题（不再跟随系统切换）。
        void set_theme(theme::NanTheme theme);
        [[nodiscard]] auto theme_ref() const -> const theme::NanTheme&;
        void set_override(theme::TabsRecipeRule rule);
        [[nodiscard]] auto visual_state() const -> theme::TabsVisualState;
        [[nodiscard]] auto resolved_style() const -> theme::ResolvedTabsStyle;

        void set_text_pipeline(text::TextPipeline pipeline);
        void apply_default_text_pipeline(const text::TextPipeline& pipeline) override;
        void apply_font_context(text::FontContext& context) override;
        void on_style_context_changed(const theme::ResolvedStyleContext& context) override;
        void on_theme_changed(const theme::ThemeManager& manager) override;

        [[nodiscard]] auto is_focusable() const -> bool override;
        auto on_input(scene::InputEvent& event) -> bool override;
        auto on_draw(render::DrawContext& context) -> void override;

    protected:
        [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override;
        void on_layout() override;
        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override;
        auto on_semantics_action(const semantics::ActionRequest& request) -> bool override;

    private:
        class TabSemanticsNode;

        void on_process(float dt) override;
        void rebuild_texts();
        void sync_tab_semantics_nodes();
        void mark_tab_semantics_dirty();
        void layout_tab_semantics_nodes();
        /// 把标签列表同步给漫游设施（成员顺序 = 标签顺序 = typeahead 文本）。
        void sync_roving();
        void apply_text_styles();
        void measure_labels();
        void sync_indicator(bool animate);
        [[nodiscard]] auto hit_index(float local_x) const -> int;

        std::vector<std::string> labels_;
        // 标签条的键盘漫游（selection_only：焦点留在标签条上，方向键改选中）。
        RovingFocus focus_;
        std::vector<std::shared_ptr<primitives::Text>> label_texts_;
        std::vector<std::shared_ptr<TabSemanticsNode>> tab_nodes_;
        std::vector<float> tab_offsets_;
        motion::AnimatedProperty<float> indicator_x_ {0.0F};
        motion::AnimatedProperty<float> indicator_width_ {0.0F};
        int selected_index_ = 0;
        bool disabled_ = false;
        bool focused_ = false;
        bool hovered_ = false;
        std::function<void(int)> on_change_;
        reactive::Event<int> selection_changed_;
        /// 解析用的设计系统快照（树内 = ThemeManager 的有效快照；detached = 回退）。
        std::shared_ptr<const theme::DesignSystem> system_;
        theme::ColorAppearance appearance_ = theme::ColorAppearance::light;
        theme::NanTheme theme_view_;
        std::optional<theme::TabsRecipeRule> override_;
        bool system_explicit_ = false;
        /// 供后续 set_labels() 重建离树标签文本时继承管线与字体上下文。
        std::optional<text::TextPipeline> explicit_text_pipeline_;
        std::optional<text::TextPipeline> default_text_pipeline_;
        text::FontContext* font_context_ = nullptr;
    };
} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_TABS_HPP
