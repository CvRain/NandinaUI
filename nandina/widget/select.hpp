//
// widget/select - single-choice dropdown with a popup option list.
//

#ifndef NANDINA_EXPERIMENT_WIDGET_SELECT_HPP
#define NANDINA_EXPERIMENT_WIDGET_SELECT_HPP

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

namespace nandina::scene
{
    class OverlayHandle;
    class OverlayHost;
} // namespace nandina::scene

namespace nandina::widget
{
    template<typename Component>
    struct ComponentTraits;

    class Select: public scene::NanControl {
    public:
        explicit Select(
            std::vector<std::string> options = {},
            theme::NanTheme theme = theme::default_theme()
        );
        ~Select();

        [[nodiscard]] static auto create(
            std::vector<std::string> options = {},
            theme::NanTheme theme = theme::default_theme()
        ) -> std::shared_ptr<Select>;

        void set_options(std::vector<std::string> options);
        [[nodiscard]] auto option_count() const -> std::size_t;
        [[nodiscard]] auto option(std::size_t index) const -> std::string_view;

        /// 静默设置选中索引（越界钳制），不触发事件。
        void set_selected_index(int index);
        [[nodiscard]] auto selected_index() const -> int;
        [[nodiscard]] auto selected_label() const -> std::string_view;
        /// 用户激活：选中并触发事件、关闭弹窗。
        void select(int index);

        void open();
        void close();
        [[nodiscard]] auto is_open() const -> bool;

        void set_disabled(bool disabled);
        [[nodiscard]] auto disabled() const -> bool;

        void set_on_change(std::function<void(int)> callback);
        [[nodiscard]] auto selection_changed() const -> const reactive::Event<int>&;

        /// 高级接口：以完整 NanTheme 覆盖控件主题（不再跟随系统切换）。
        void set_theme(theme::NanTheme theme);
        [[nodiscard]] auto theme_ref() const -> const theme::NanTheme&;
        void set_override(theme::SelectRecipeRule rule);
        [[nodiscard]] auto visual_state() const -> theme::SelectVisualState;
        [[nodiscard]] auto resolved_style() const -> theme::ResolvedSelectStyle;

        void set_text_pipeline(text::TextPipeline pipeline);
        void apply_default_text_pipeline(const text::TextPipeline& pipeline) override;
        void apply_font_context(text::FontPipelineCache& context) override;
        void on_style_context_changed(const theme::ResolvedStyleContext& context) override;
        void on_theme_changed(const theme::ThemeManager& manager) override;

        /// 打开时提升 z 序，使弹出列表浮在后续兄弟之上。
        [[nodiscard]] auto z_index_hint() const -> int override;
        /// 打开时把弹出列表纳入包围盒（供命中测试与浮层排序）。
        [[nodiscard]] auto global_bounds() const -> foundation::NanRect override;
        [[nodiscard]] auto contains_point(foundation::NanPoint local_point) const -> bool override;
        [[nodiscard]] auto is_focusable() const -> bool override;
        auto on_input(scene::InputEvent& event) -> bool override;
        auto on_draw(render::DrawContext& context) -> void override;
        void on_process(float dt) override;
        /// 把选项列表同步给漫游设施（成员顺序 = 选项顺序 = typeahead 文本）。
        void sync_roving();
        void on_exit_tree() override;

    protected:
        [[nodiscard]] auto on_measure(foundation::NanLayoutConstraints constraints)
            -> foundation::NanSize override;
        [[nodiscard]] auto semantics_properties() const -> semantics::Properties override;
        auto on_semantics_action(const semantics::ActionRequest& request) -> bool override;

    private:
        friend struct ComponentTraits<Select>;

        void set_overlay_service(scene::OverlayHost* host) noexcept;
        [[nodiscard]] auto resolve_overlay_host() -> std::shared_ptr<scene::OverlayHost>;
        void sync_portal();
        void refresh_portal();
        void close_portal();
        void preview_selected_index(int index);

        void rebuild_texts();
        void apply_text_styles();
        [[nodiscard]] auto hit_option(float local_y) const -> int;

        std::vector<std::string> options_;
        // 弹出列表的键盘漫游（selection_only：焦点留在触发字段上）。
        RovingFocus focus_;
        primitives::Text value_text_;
        std::vector<std::shared_ptr<primitives::Text>> option_texts_;
        int selected_index_ = 0;
        /// 打开弹窗前已提交的索引：供键盘预览后确认补发事件，或在取消关闭时回退预览。
        std::optional<int> open_committed_index_;
        bool open_ = false;
        bool disabled_ = false;
        bool focused_ = false;
        std::function<void(int)> on_change_;
        reactive::Event<int> selection_changed_;
        /// 解析用的设计系统快照（树内 = ThemeManager 的有效快照；detached = 回退）。
        std::shared_ptr<const theme::DesignSystem> system_;
        theme::ColorAppearance appearance_ = theme::ColorAppearance::light;
        theme::NanTheme theme_view_;
        std::optional<theme::SelectRecipeRule> override_;
        bool system_explicit_ = false;
        std::weak_ptr<scene::OverlayHost> overlay_service_;
        std::unique_ptr<scene::OverlayHandle> portal_handle_;
        std::weak_ptr<scene::NanControl> portal_popup_;
        /// Moves the popup highlight in place; empty while no portal is mounted. Kept
        /// as a callback because the popup type is private to the implementation.
        std::function<void(int)> portal_set_selected_;
        foundation::NanRect portal_anchor_ {};
        foundation::NanSize portal_viewport_ {};
    };
} // namespace nandina::widget

#endif // NANDINA_EXPERIMENT_WIDGET_SELECT_HPP
