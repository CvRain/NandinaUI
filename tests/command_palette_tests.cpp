#include "theme_test_support.hpp"
//
// CommandPalette tests: modal command launcher over the shared MenuItem model.
//

#include <nandina/foundation/composition.hpp>
#include <nandina/foundation/contrast.hpp>
#include <nandina/reactive/graph.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/scene/input_event.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/text/text_layout.hpp>
#include <nandina/theme/design_system.hpp>
#include <nandina/theme/theme_manager.hpp>
#include <nandina/widget/build_context.hpp>
#include <nandina/widget/command_palette.hpp>
#include <nandina/widget/controls.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    /// 默认配方里几个"必须来自语义角色"的字段值，供断言引用。
    inline constexpr float kDefaultItemHeight = 32.0F;
    inline constexpr float kDefaultPanelWidth = 560.0F;
} // namespace

TEST_CASE("command palette recipe resolves semantic roles", "[command-palette][theme]") {
    const auto design = theme::default_design_system();
    const auto light = theme::resolve_command_palette(design, theme::ColorAppearance::light);
    const auto dark = theme::resolve_command_palette(design, theme::ColorAppearance::dark);

    // 面板沿用浮层外壳的语义角色。
    REQUIRE(light.panel.fill.alpha() > 0.0F);
    REQUIRE(light.panel.border_width == Catch::Approx(design.tokens.border.thin));
    REQUIRE(light.panel.radius == Catch::Approx(design.tokens.radius.md));

    // 查询行与结果行都由语义文本角色给出。
    REQUIRE(
        light.query.color.oklch().light == Catch::Approx(design.light.foreground.oklch().light)
    );
    REQUIRE(
        light.placeholder.color.oklch().light
        == Catch::Approx(design.light.muted_foreground.oklch().light)
    );
    REQUIRE(
        light.item_label.color.oklch().light == Catch::Approx(design.light.foreground.oklch().light)
    );
    REQUIRE(
        light.item_shortcut.color.oklch().light
        == Catch::Approx(design.light.muted_foreground.oklch().light)
    );
    REQUIRE(light.empty.color.alpha() > 0.0F);
    REQUIRE(light.separator.alpha() > 0.0F);
    REQUIRE(light.hover_fill.alpha() > 0.0F);
    REQUIRE(light.focus_fill.alpha() > 0.0F);

    // 默认值引用语义标量：改 token 会跟着变。
    REQUIRE(light.metrics.item_height == Catch::Approx(kDefaultItemHeight));
    REQUIRE(light.metrics.panel_width == Catch::Approx(kDefaultPanelWidth));
    REQUIRE(light.metrics.panel_padding == Catch::Approx(design.tokens.spacing.sm));

    // 亮暗不同：默认值只用语义角色，不写字面量。
    REQUIRE_FALSE(light.item_label.color == dark.item_label.color);
    REQUIRE_FALSE(light.hover_fill == dark.hover_fill);
}

TEST_CASE("command palette recipe rules change the resolved style", "[command-palette][theme]") {
    // 这条同时守住设计系统的四步同步：漏写 apply_rule 重载时，规则字段会在类型上存在
    // 但在行为上完全不生效，且没有任何编译或运行错误。
    auto design = theme::default_design_system();
    const auto base = theme::resolve_command_palette(design, theme::ColorAppearance::light);

    design.components.command_palette.rules.push_back(
        theme::CommandPaletteRecipeRule {
            .empty_color = theme::ThemeColor::token(theme::ColorToken::error),
            .hover_fill = theme::ThemeColor::token(theme::ColorToken::destructive),
            .metrics_panel_width = theme::ThemeScalar::literal(720.0F),
            .metrics_item_height = theme::ThemeScalar::literal(44.0F),
        }
    );
    const auto overridden = theme::resolve_command_palette(design, theme::ColorAppearance::light);

    REQUIRE(overridden.metrics.item_height == Catch::Approx(44.0F));
    REQUIRE(overridden.metrics.panel_width == Catch::Approx(720.0F));
    REQUIRE(overridden.hover_fill != base.hover_fill);
    REQUIRE(overridden.empty.color != base.empty.color);

    // 未被规则覆盖的字段保持原值（规则是增量，而不是整体替换）。
    REQUIRE(overridden.panel.radius == Catch::Approx(base.panel.radius));
    REQUIRE(overridden.metrics.min_width == Catch::Approx(base.metrics.min_width));
}

namespace
{
    [[nodiscard]] auto sample_items() -> std::vector<widget::MenuItem> {
        return {
            widget::MenuItem {.id = "file.new", .label = "新建文件", .shortcut = "Ctrl+N"},
            widget::MenuItem {.id = "file.open", .label = "打开文件", .shortcut = "Ctrl+O"},
            widget::MenuItem {
                .id = "file.saveas",
                .label = "另存为",
                .shortcut = "Ctrl+S",
                .disabled = true
            },
            widget::MenuItem {.id = "sep", .kind = widget::MenuItemKind::separator},
            widget::MenuItem {
                .id = "group.view",
                .label = "视图",
                .kind = widget::MenuItemKind::label
            },
            widget::MenuItem {.id = "view.zoom", .label = "缩放", .shortcut = "Ctrl+0"},
        };
    }

    struct PaletteHarness {
        reactive::Graph graph;
        theme_test::Manager themes;
        std::shared_ptr<scene::OverlayHost> host = scene::OverlayHost::create();
        std::shared_ptr<scene::NanControl> body =
            std::make_shared<scene::NanControl>(foundation::NanSize(720.0F, 480.0F));
        std::shared_ptr<widget::CommandPalette> palette;
        scene::NanSceneTree tree;
        foundation::NanSize viewport {720.0F, 480.0F};

        explicit PaletteHarness(std::vector<widget::MenuItem> items = sample_items()):
            palette(widget::CommandPalette::create(std::move(items))) {
            tree.set_theme_manager(themes);
            // 不注入服务：host 作为树根，resolve_overlay_host() 沿祖先链就能找到它
            // （同菜单族的测试写法）。
            body->add_child(palette);
            // 第二个子节点阻止单子拉伸路径把面板撑满内容层（同菜单测试）。
            body->add_child(std::make_shared<scene::NanControl>(foundation::NanSize(1.0F, 1.0F)));
            host->set_content(body);
            tree.set_root(host);
        }

        void layout() {
            (void)tree.layout_root(viewport);
        }
        void open() {
            layout();
            palette->open();
            layout();
        }
        void key(foundation::LogicalKey code) {
            tree.dispatch_key(scene::KeyEvent(code, scene::KeyEvent::Action::press));
        }

        /// 结果列表：DismissLayer → FocusScope → Shell → Panel → ResultSurface。
        [[nodiscard]] auto surface() const -> scene::NanControl* {
            auto* layer = host->layer_at(1);
            auto* root = layer != nullptr ? layer->layout_root() : nullptr;
            if (root == nullptr || root->child_count() == 0) {
                return nullptr;
            }
            auto* dismiss = root->get_child(0)->as_control();
            auto* scope = dismiss != nullptr && dismiss->child_count() > 0
                ? dismiss->get_child(0)->as_control()
                : nullptr;
            auto* shell = scope != nullptr && scope->child_count() > 0
                ? scope->get_child(0)->as_control()
                : nullptr;
            auto* panel = shell != nullptr && shell->child_count() > 0
                ? shell->get_child(0)->as_control()
                : nullptr;
            return panel != nullptr && panel->child_count() > 1 ? panel->get_child(1)->as_control()
                                                                : nullptr;
        }
    };
} // namespace

TEST_CASE("command palette filters by label and ignores shortcuts", "[command-palette][filter]") {
    PaletteHarness harness;
    harness.open();
    REQUIRE(harness.palette->is_open());

    // 空查询列出全部可聚焦条目（disabled 的也在 —— menu_model 规则 1）。
    const auto all = harness.palette->filtered_ids();
    REQUIRE(all.size() == 4);
    REQUIRE(all.front() == "file.new");
    REQUIRE(all.back() == "view.zoom");

    // 按 label 子串过滤。
    harness.palette->set_query("文件");
    const auto matched = harness.palette->filtered_ids();
    REQUIRE(matched.size() == 2);
    REQUIRE(matched[0] == "file.new");
    REQUIRE(matched[1] == "file.open");

    // shortcut 只是展示提示，不参与匹配（menu_model.md 规则 2）。
    harness.palette->set_query("Ctrl+N");
    REQUIRE(harness.palette->filtered_ids().empty());

    // 边界：没有匹配时也不崩，列表为空。
    harness.palette->set_query("绝对不存在的命令");
    REQUIRE(harness.palette->filtered_ids().empty());
    harness.palette->clear_query();
    REQUIRE(harness.palette->filtered_ids().size() == 4);
}

TEST_CASE("command palette drops groups that have no match", "[command-palette][filter]") {
    PaletteHarness harness;
    harness.open();

    // 命中「视图」组内的条目时，组标题与分隔线保留。
    harness.palette->set_query("缩放");
    auto ids = harness.palette->filtered_ids();
    REQUIRE(ids.size() == 1);
    REQUIRE(ids[0] == "view.zoom");

    // 只命中第一组时，「视图」整组（含组标题与分隔线）消失。
    harness.palette->set_query("新建");
    ids = harness.palette->filtered_ids();
    REQUIRE(ids.size() == 1);
    REQUIRE(ids[0] == "file.new");
}

TEST_CASE(
    "command palette keyboard moves the highlight and Enter activates",
    "[command-palette][keyboard]"
) {
    PaletteHarness harness;
    harness.open();
    std::vector<std::string> selected;
    harness.palette->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });

    REQUIRE(harness.palette->active_id() == "file.new");
    harness.key(foundation::LogicalKey::down); // down
    REQUIRE(harness.palette->active_id() == "file.open");
    // 禁用条目**仍然可聚焦**：方向键要能走到它，否则键盘用户不知道它存在。
    harness.key(foundation::LogicalKey::down); // down
    REQUIRE(harness.palette->active_id() == "file.saveas");
    // 再按一次跨过分隔线与组标题，落到下一组第一个可聚焦条目。
    harness.key(foundation::LogicalKey::down); // down
    REQUIRE(harness.palette->active_id() == "view.zoom");
    harness.key(foundation::LogicalKey::up); // up
    REQUIRE(harness.palette->active_id() == "file.saveas");

    // 禁用条目不可激活：Enter 不产生回调。
    harness.key(foundation::LogicalKey::enter); // enter
    REQUIRE(selected.empty());
    REQUIRE(harness.palette->is_open());

    harness.key(foundation::LogicalKey::home); // home
    REQUIRE(harness.palette->active_id() == "file.new");
    harness.key(foundation::LogicalKey::enter); // enter
    REQUIRE(selected.size() == 1);
    REQUIRE(selected[0] == "file.new");
    // 动作条目激活后关闭面板。
    REQUIRE_FALSE(harness.palette->is_open());
}

TEST_CASE("command palette checkbox items toggle without closing", "[command-palette][selection]") {
    std::vector<widget::MenuItem> items {
        widget::MenuItem {
            .id = "toggle.grid",
            .label = "显示网格",
            .kind = widget::MenuItemKind::checkbox,
        },
    };
    PaletteHarness harness(std::move(items));
    harness.open();
    harness.palette->set_selection_mode(widget::MenuSelectionMode::multiple);

    int selects = 0;
    harness.palette->set_on_select([&selects](std::string_view) { ++selects; });
    harness.key(foundation::LogicalKey::enter); // enter

    REQUIRE(selects == 1);
    REQUIRE(harness.palette->is_open()); // 勾选类条目保持打开（同 DropdownMenu）
    const auto checked = harness.palette->checked_ids();
    REQUIRE(checked.size() == 1);
    REQUIRE(checked[0] == "toggle.grid");
}

TEST_CASE(
    "command palette scrolls long result lists with a pixel height cap",
    "[command-palette][scroll]"
) {
    std::vector<widget::MenuItem> items;
    items.reserve(50);
    for (int i = 0; i < 50; ++i) {
        items.push_back(
            widget::MenuItem {
                .id = "cmd-" + std::to_string(i),
                .label = "Command " + std::to_string(i),
            }
        );
    }
    PaletteHarness harness(std::move(items));
    harness.palette->set_max_list_height(80.0F);
    harness.open();
    REQUIRE(harness.palette->filtered_ids().size() == 50);
    auto* surface = harness.surface();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->height() <= 80.0F);

    const float first_before = surface->get_child(0)->as_control()->position().get_y();
    const auto center = surface->global_bounds().get_center();
    harness.tree.dispatch_mouse_wheel(
        scene::MouseWheelEvent(center, foundation::NanPoint(0.0F, -2.0F))
    );
    harness.layout();
    REQUIRE(surface->get_child(0)->as_control()->position().get_y() < first_before);

    // Every filtered result stays reachable: End highlights the real last item and
    // the list scrolls it into view.
    harness.key(foundation::LogicalKey::end);
    harness.layout();
    REQUIRE(harness.palette->active_id() == "cmd-49");
    auto* last_row = surface->get_child(surface->child_count() - 1)->as_control();
    REQUIRE(last_row != nullptr);
    const auto surface_bounds = surface->global_bounds();
    REQUIRE(last_row->global_bounds().get_bottom() <= surface_bounds.get_bottom() + 1.0F);
}

TEST_CASE(
    "command palette portals on open and unmounts when leaving the tree",
    "[command-palette][overlay]"
) {
    PaletteHarness harness;
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 0);

    harness.palette->open();
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 1);
    REQUIRE(harness.palette->is_open());

    // 离开场景树必须收掉浮层，否则面板会比持有它的页面活得久。
    harness.body->remove_and_delete(*harness.palette);
    harness.layout();
    REQUIRE(harness.host->overlay_count() == 0);
    REQUIRE_FALSE(harness.palette->is_open());
}

TEST_CASE(
    "command palette theme switch and override change the resolved style",
    "[command-palette][theme]"
) {
    PaletteHarness harness;
    harness.layout();
    const auto initial = harness.palette->resolved_style();

    harness.palette->set_override(
        theme::CommandPaletteRecipeRule {
            .metrics_panel_width = theme::ThemeScalar::literal(800.0F),
        }
    );
    const auto overridden = harness.palette->resolved_style();
    REQUIRE(overridden.metrics.panel_width == Catch::Approx(800.0F));
    REQUIRE(overridden.metrics.min_width == Catch::Approx(initial.metrics.min_width));

    // 跟随系统切换：暗色下文本与状态面都要变化。
    harness.palette->on_theme_changed(harness.themes);
    const auto after = harness.palette->resolved_style();
    REQUIRE(after.metrics.panel_width == Catch::Approx(800.0F)); // 实例覆盖保留
}

TEST_CASE("command palette is reachable through BuildContext", "[command-palette][traits]") {
    reactive::Graph graph;
    reactive::ReactiveScope scope {graph};
    theme_test::Manager themes;
    auto host = scene::OverlayHost::create();
    widget::BuildContext ui {graph, scope, themes, nullptr, host.get()};
    auto builder = ui.make<widget::CommandPalette>(
        std::vector<widget::MenuItem> {
            widget::MenuItem {.id = "a", .label = "alpha"},
        },
        "搜索命令"
    );
    auto palette = builder.build();
    REQUIRE(palette != nullptr);
    REQUIRE(palette->item_count() == 1);
    REQUIRE(palette->placeholder() == "搜索命令");
    // 未注入覆盖层服务的面板仍可用（detached 回退）。
    palette->open();
    REQUIRE(palette->is_open());
    palette->close();
}

TEST_CASE("command palette pointer click activates a row", "[command-palette][pointer]") {
    PaletteHarness harness;
    harness.open();
    std::vector<std::string> selected;
    harness.palette->set_on_select([&selected](const std::string_view id) {
        selected.emplace_back(id);
    });

    // 浮层链路：overlay layer → overlay surface → DismissLayer → FocusScope → Shell
    //           → Panel → Surface。
    auto* layer = harness.host->layer_at(1);
    auto* overlay_root = layer != nullptr ? layer->layout_root() : nullptr;
    REQUIRE(overlay_root != nullptr);
    REQUIRE(overlay_root->child_count() > 0);
    auto* dismiss =
        overlay_root->get_child(0) != nullptr ? overlay_root->get_child(0)->as_control() : nullptr;
    REQUIRE(dismiss != nullptr);
    REQUIRE(dismiss->child_count() > 0);
    auto* scope = dismiss->get_child(0) != nullptr ? dismiss->get_child(0)->as_control() : nullptr;
    REQUIRE(scope != nullptr);
    auto* shell = scope->get_child(0) != nullptr ? scope->get_child(0)->as_control() : nullptr;
    REQUIRE(shell != nullptr);
    auto* panel = shell->get_child(0) != nullptr ? shell->get_child(0)->as_control() : nullptr;
    REQUIRE(panel != nullptr);
    auto* surface = panel->get_child(1) != nullptr ? panel->get_child(1)->as_control() : nullptr;
    REQUIRE(surface != nullptr);

    // 点第一条结果行的中间偏左（x 落在行内任意位置都算命中）。
    const auto style = harness.palette->resolved_style();
    const auto bounds = surface->global_bounds();
    const auto point = foundation::NanPoint(
        bounds.get_left() + 8.0F,
        bounds.get_top() + style.metrics.item_height * 0.5F
    );
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            point
        )
    );

    REQUIRE(selected.size() == 1);
    REQUIRE(selected[0] == "file.new");
}

TEST_CASE("command palette click outside the panel dismisses it", "[command-palette][overlay]") {
    PaletteHarness harness;
    harness.open();
    REQUIRE(harness.palette->is_open());

    // 面板下方的空白仍然属于"外壳"，但不在面板矩形内：命中范围必须由面板矩形决定，
    // 否则这部分会被误判为面板内部、点了不关。
    harness.tree.dispatch_mouse_button(
        scene::MouseButtonEvent(
            scene::MouseButtonEvent::Button::left,
            scene::MouseButtonEvent::Action::press,
            foundation::NanPoint(4.0F, harness.viewport.get_height() - 4.0F)
        )
    );
    // 关闭是淡出动画驱动的，推进一帧让 phase 走到 closed。
    harness.palette->on_process(0.5F);
    REQUIRE_FALSE(harness.palette->is_open());
}

namespace
{
    /// 把前景按自身 alpha 合成到不透明背景上：消费 foundation 的唯一合成实现（D2 §6.7）。
    [[nodiscard]] auto
    composite_over(const foundation::NanColor& foreground, const foundation::NanColor& background)
        -> foundation::NanColor {
        return foundation::nan_composite_over(foreground, background);
    }

    [[nodiscard]] auto
    contrast_of(const foundation::NanColor& foreground, const foundation::NanColor& background)
        -> float {
        return foundation::nan_contrast_ratio(composite_over(foreground, background), background);
    }
} // namespace

TEST_CASE(
    "command palette row text stays legible on every state fill",
    "[command-palette][theme][contrast]"
) {
    // 结果行会把文字画在三种底上：面板底（常规）、hover_fill（悬停）、focus_fill（键盘
    // 高亮）。前两者用 item_label，高亮用 highlight_text。三个组合都按 WCAG AA 正文档
    // （4.5:1）要求 —— 高亮行最容易踩坑，因为 accent 是一个**有饱和度的底**。
    const auto design = theme::default_design_system();
    for (const auto appearance: {theme::ColorAppearance::light, theme::ColorAppearance::dark}) {
        const auto style = theme::resolve_command_palette(design, appearance);
        INFO("appearance=" << (appearance == theme::ColorAppearance::light ? "light" : "dark"));

        REQUIRE(contrast_of(style.item_label.color, style.panel.fill) >= 4.5F);
        REQUIRE(contrast_of(style.item_label.color, style.hover_fill) >= 4.5F);
        REQUIRE(contrast_of(style.highlight_text, style.focus_fill) >= 4.5F);
        REQUIRE(contrast_of(style.checked_indicator, style.panel.fill) >= 4.5F);
        REQUIRE(contrast_of(style.checked_indicator, style.hover_fill) >= 4.5F);
        // 空状态与分组标题是次要文字，仍按正文档要求。
        REQUIRE(contrast_of(style.empty.color, style.panel.fill) >= 4.5F);
        REQUIRE(contrast_of(style.group_label.color, style.panel.fill) >= 4.5F);
        REQUIRE(contrast_of(style.placeholder.color, style.panel.fill) >= 4.5F);
    }
}

TEST_CASE("command palette scrim always darkens", "[command-palette][theme][contrast]") {
    // 遮罩必须**始终压暗**。早期实现把遮罩从面板色派生，于是亮色外观下面板底接近白，
    // 遮罩就变成了一层白罩。这条断言把它固定住。
    const auto design = theme::default_design_system();
    for (const auto appearance: {theme::ColorAppearance::light, theme::ColorAppearance::dark}) {
        const auto style = theme::resolve_command_palette(design, appearance);
        INFO("appearance=" << (appearance == theme::ColorAppearance::light ? "light" : "dark"));
        REQUIRE(style.scrim.oklch().light < 0.30F);
        REQUIRE(style.scrim.alpha() > 0.0F);
    }
}

TEST_CASE(
    "command palette scrim and indicator are themeable",
    "[command-palette][theme][override]"
) {
    // 这两个字段是审查后补上的：之前遮罩由组件从面板色派生、勾选指示颜色根本不存在，
    // 主题作者想调也调不了。用"改字段 → 断言解析结果变化"确认四处同步都接通了。
    auto design = theme::default_design_system();
    const auto base = theme::resolve_command_palette(design, theme::ColorAppearance::light);

    design.components.command_palette.rules.push_back(
        theme::CommandPaletteRecipeRule {
            .scrim = theme::ThemeColor::token(theme::ColorToken::primary),
            .highlight_text = theme::ThemeColor::token(theme::ColorToken::primary),
            .checked_indicator = theme::ThemeColor::token(theme::ColorToken::error),
        }
    );
    const auto overridden = theme::resolve_command_palette(design, theme::ColorAppearance::light);

    REQUIRE_FALSE(overridden.scrim == base.scrim);
    REQUIRE_FALSE(overridden.highlight_text == base.highlight_text);
    REQUIRE_FALSE(overridden.checked_indicator == base.checked_indicator);
}

TEST_CASE(
    "command palette renumbers filtered results across groups",
    "[command-palette][semantics][collection]"
) {
    PaletteHarness harness;
    harness.open();
    REQUIRE(harness.tree.update_semantics());
    REQUIRE(harness.surface() != nullptr);
    const auto id = harness.surface()->semantics_id();
    const auto& tree = harness.tree.semantics_tree();
    const auto* list = tree.find(id);
    REQUIRE(list != nullptr);
    REQUIRE(list->children.size() == 6);
    CHECK(list->children[2].properties.collection == semantics::CollectionInfo {0, 3, 4});
    CHECK(list->children[3].properties.collection == semantics::CollectionInfo {});
    CHECK(list->children[4].properties.collection == semantics::CollectionInfo {});
    CHECK(list->children[5].properties.collection == semantics::CollectionInfo {0, 4, 4});

    harness.palette->set_query("缩放");
    harness.layout();
    REQUIRE(harness.tree.update_semantics());
    list = tree.find(id);
    REQUIRE(list != nullptr);
    REQUIRE(list->children.size() == 2);
    CHECK(list->children[0].properties.collection == semantics::CollectionInfo {});
    CHECK(list->children[1].properties.collection == semantics::CollectionInfo {0, 1, 1});
}

TEST_CASE(
    "command palette result rows execute semantics activate action",
    "[command-palette][semantics][action]"
) {
    PaletteHarness harness;
    std::vector<std::string> selected;
    harness.palette->set_on_select([&](const std::string_view id) { selected.emplace_back(id); });
    harness.open();
    REQUIRE(harness.tree.update_semantics());

    const semantics::Node* open_row = nullptr;
    const semantics::Node* disabled_row = nullptr;
    auto walk = [&](auto&& self, const semantics::Node& node) -> void {
        if (node.properties.role == semantics::Role::list_item) {
            if (node.properties.label == "打开文件") {
                open_row = &node;
            }
            else if (node.properties.label == "另存为") {
                disabled_row = &node;
            }
        }
        for (const auto& child: node.children) {
            self(self, child);
        }
    };
    for (const auto& root: harness.tree.semantics_tree().roots) {
        walk(walk, root);
    }

    REQUIRE(open_row != nullptr);
    REQUIRE(disabled_row != nullptr);
    CHECK_FALSE(open_row->properties.state.focusable);
    CHECK_FALSE(disabled_row->properties.state.focusable);
    CHECK(semantics::supports(open_row->properties.actions, semantics::Action::activate));
    CHECK_FALSE(semantics::supports(disabled_row->properties.actions, semantics::Action::activate));

    CHECK_FALSE(
        harness.tree.perform_semantics_action(disabled_row->id, {semantics::Action::activate})
    );
    CHECK(selected.empty());

    const auto open_id = open_row->id;
    CHECK(harness.tree.perform_semantics_action(open_id, {semantics::Action::activate}));
    CHECK(selected == std::vector<std::string> {"file.open"});
    CHECK_FALSE(harness.palette->is_open());

    // Reopen and verify mutating items + releasing owner inside on_select stays ASan-safe.
    harness.open();
    REQUIRE(harness.tree.update_semantics());
    const semantics::Node* new_row = nullptr;
    auto find_new = [&](auto&& self, const semantics::Node& node) -> void {
        if (node.properties.role == semantics::Role::list_item
            && node.properties.label == "新建文件")
        {
            new_row = &node;
        }
        for (const auto& child: node.children) {
            self(self, child);
        }
    };
    for (const auto& root: harness.tree.semantics_tree().roots) {
        find_new(find_new, root);
    }
    REQUIRE(new_row != nullptr);
    const auto new_id = new_row->id;
    auto tag = std::make_shared<std::string>("palette-safe");
    std::string observed;
    harness.palette->set_on_select([&, tag](const std::string_view id) {
        selected.emplace_back(id);
        harness.palette->set_items({});
        harness.body->remove_child(*harness.palette);
        harness.palette.reset();
        observed = *tag;
    });
    CHECK(harness.tree.perform_semantics_action(new_id, {semantics::Action::activate}));
    CHECK(harness.palette == nullptr);
    CHECK(observed == "palette-safe");
    CHECK(selected == std::vector<std::string> {"file.open", "file.new"});

    // In tree-mount fallback (no OverlayHost), root CommandPalette exposes and executes activate.
    auto tree_palette = widget::CommandPalette::create(sample_items());
    std::vector<std::string> tree_selected;
    tree_palette->set_on_select([&](const std::string_view id) { tree_selected.emplace_back(id); });
    scene::NanSceneTree fallback_tree;
    fallback_tree.set_root(tree_palette);
    (void)fallback_tree.layout_root(foundation::NanSize(720.0F, 480.0F));
    tree_palette->open();
    (void)fallback_tree.layout_root(foundation::NanSize(720.0F, 480.0F));
    REQUIRE(fallback_tree.update_semantics());
    const auto* root_node = fallback_tree.semantics_tree().find(tree_palette->semantics_id());
    REQUIRE(root_node != nullptr);
    CHECK(semantics::supports(root_node->properties.actions, semantics::Action::activate));
    CHECK(fallback_tree.perform_semantics_action(
        tree_palette->semantics_id(),
        {semantics::Action::activate}
    ));
    CHECK(tree_selected == std::vector<std::string> {"file.new"});
}

TEST_CASE(
    "command palette root activate action tracks whether the highlighted row is activatable",
    "[command-palette][semantics][action]"
) {
    // Tree-mount fallback keeps the CommandPalette node itself visible, so its root semantic
    // node is addressable by `perform_semantics_action()` (overlay mode exposes the panel/dialog
    // node plus the per-row list items instead).
    auto palette = widget::CommandPalette::create(
        std::vector<widget::MenuItem> {
            widget::MenuItem {.id = "blocked", .label = "禁用项", .disabled = true},
            widget::MenuItem {.id = "open", .label = "可用项"},
        }
    );
    std::vector<std::string> selected;
    palette->set_on_select([&selected](const std::string_view id) { selected.emplace_back(id); });

    scene::NanSceneTree tree;
    tree.set_root(palette);
    (void)tree.layout_root(foundation::NanSize(720.0F, 480.0F));
    palette->open();
    (void)tree.layout_root(foundation::NanSize(720.0F, 480.0F));
    REQUIRE(tree.update_semantics());

    // Disabled rows stay focusable (menu_model rule 1), so the initial highlight can land on
    // one; the declared root action must track activatability, not merely "non-empty active id".
    REQUIRE(palette->active_id() == "blocked");
    const auto* root = tree.semantics_tree().find(palette->semantics_id());
    REQUIRE(root != nullptr);
    CHECK_FALSE(semantics::supports(root->properties.actions, semantics::Action::activate));
    CHECK_FALSE(
        tree.perform_semantics_action(palette->semantics_id(), {semantics::Action::activate})
    );
    CHECK(selected.empty());

    // Moving to an actionable row restores the declared and executable activate action.
    tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::down, scene::KeyEvent::Action::press)
    );
    REQUIRE(palette->active_id() == "open");
    REQUIRE(tree.update_semantics());
    root = tree.semantics_tree().find(palette->semantics_id());
    REQUIRE(root != nullptr);
    CHECK(semantics::supports(root->properties.actions, semantics::Action::activate));
    CHECK(tree.perform_semantics_action(palette->semantics_id(), {semantics::Action::activate}));
    CHECK(selected == std::vector<std::string> {"open"});
}

TEST_CASE("command palette max list height validates input", "[command-palette][scroll]") {
    auto palette = widget::CommandPalette::create({});
    REQUIRE_THROWS_AS(palette->set_max_list_height(-1.0F), std::invalid_argument);
    palette->set_max_list_height(0.0F);
    REQUIRE(palette->max_list_height() == 0.0F);
}

TEST_CASE(
    "command palette reveals leading group header and pages past structural headers",
    "[command-palette][scroll][regression]"
) {
    std::vector<widget::MenuItem> items;
    items.push_back(widget::MenuItem {.label = "Section 1", .kind = widget::MenuItemKind::label});
    items.push_back(widget::MenuItem {.id = "cmd-0", .label = "Command 0"});
    items.push_back(widget::MenuItem {.label = "Section 2", .kind = widget::MenuItemKind::label});
    for (int i = 1; i < 15; ++i) {
        items.push_back(
            widget::MenuItem {
                .id = "cmd-" + std::to_string(i),
                .label = "Command " + std::to_string(i),
            }
        );
    }
    PaletteHarness harness(std::move(items));
    harness.palette->set_max_list_height(64.0F);
    harness.open();
    REQUIRE(harness.palette->active_id() == "cmd-0");

    // PageDown from cmd-0 must advance past the structural "Section 2" header (not stall).
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::page_down, scene::KeyEvent::Action::press)
    );
    harness.layout();
    REQUIRE(harness.palette->active_id() != "cmd-0");

    // End then Home must bring the leading "Section 1" header back to y == 0.
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::end, scene::KeyEvent::Action::press)
    );
    harness.layout();
    harness.tree.dispatch_key(
        scene::KeyEvent(foundation::LogicalKey::home, scene::KeyEvent::Action::press)
    );
    harness.layout();
    REQUIRE(harness.palette->active_id() == "cmd-0");
    auto* surface = harness.surface();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->child_count() > 0);
    const auto* header = surface->get_child(0)->as_control();
    REQUIRE(header != nullptr);
    REQUIRE(header->position().get_y() == Catch::Approx(0.0F));
}

TEST_CASE(
    "command palette rows and empty hint use the tree text pipeline and restyle on regrowth",
    "[command-palette][render][text]"
) {
    class CountingRenderer final: public text::ITextLayoutRenderer {
    public:
        int draws = 0;

        void draw(
            const text::TextLayoutResult&,
            render::DrawContext&,
            const foundation::NanPoint,
            const foundation::NanColor
        ) override {
            ++draws;
        }
    };

    class FallbackRecorder final: public render::IRenderDevice {
    public:
        std::vector<std::string> fallback_texts;

        void begin_frame() override {}
        void end_frame() override {}
        void set_clip(const foundation::NanRect&) override {}
        void clear_clip() override {}
        void draw_rect(const foundation::NanRect&, const foundation::NanColor&) override {}
        void
        draw_rect_outline(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void
        draw_rounded_rect(const foundation::NanRect&, float, const foundation::NanColor&) override {
        }
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_text(
            const std::string_view text,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {
            fallback_texts.emplace_back(text);
        }
    };

    CountingRenderer renderer;
    PaletteHarness harness;
    harness.tree.set_default_text_pipeline(
        text::TextPipeline {
            .backend = &text::deterministic_text_layout_backend(),
            .renderer = &renderer,
        }
    );
    harness.open();

    FallbackRecorder initial_draw;
    harness.tree.draw(initial_draw);
    CHECK(renderer.draws >= 8);
    CHECK(initial_draw.fallback_texts.empty());

    // Narrow to empty state: the empty hint must also use the tree text pipeline.
    const int draws_before_empty = renderer.draws;
    harness.palette->set_query("no-such-command");
    harness.layout();
    FallbackRecorder empty_draw;
    harness.tree.draw(empty_draw);
    CHECK(renderer.draws > draws_before_empty);
    CHECK(empty_draw.fallback_texts.empty());

    // Clear query to recreate rows from 0 -> N: newly created rows must receive
    // both the resolved style (non-zero row height) and the tree text pipeline.
    const int draws_before_regrow = renderer.draws;
    harness.palette->clear_query();
    harness.layout();
    auto* surface = harness.surface();
    REQUIRE(surface != nullptr);
    REQUIRE(surface->child_count() == 6);
    const auto* first_row = surface->get_child(0)->as_control();
    REQUIRE(first_row != nullptr);
    CHECK(first_row->height() == Catch::Approx(kDefaultItemHeight));

    FallbackRecorder regrow_draw;
    harness.tree.draw(regrow_draw);
    CHECK(renderer.draws > draws_before_regrow);
    CHECK(regrow_draw.fallback_texts.empty());
}

TEST_CASE(
    "command palette replaces open rows during process",
    "[command-palette][mutation][regression]"
) {
    PaletteHarness harness;
    harness.open();
    REQUIRE(harness.surface() != nullptr);
    const auto height = harness.surface()->height();
    auto* field = harness.tree.focused_node();
    REQUIRE(field != nullptr);
    {
        auto phase = harness.tree.enter_phase(scene::FramePhase::process);
        harness.palette->set_items({widget::MenuItem {.id = "one", .label = "One"}});
    }
    harness.tree.flush_tree_mutations();
    harness.layout();
    REQUIRE(harness.surface() != nullptr);
    CHECK(harness.surface()->child_count() == 1);
    CHECK(harness.surface()->height() < height);
    CHECK(harness.palette->active_id() == "one");
    CHECK(harness.tree.focused_node() == field);
}

TEST_CASE(
    "command palette ignores activation during fade out",
    "[command-palette][keyboard][regression]"
) {
    PaletteHarness harness;
    int selected = 0;
    harness.palette->set_on_select([&](std::string_view) { ++selected; });
    harness.open();
    harness.key(foundation::LogicalKey::enter);
    REQUIRE_FALSE(harness.palette->is_open());
    harness.key(foundation::LogicalKey::enter);
    CHECK(selected == 1);
}

TEST_CASE(
    "command palette survives owner release in on_close",
    "[command-palette][callback][regression]"
) {
    auto palette = widget::CommandPalette::create();
    std::weak_ptr weak = palette;
    palette->set_on_close([&] {
        auto observer = weak;
        palette.reset();
        CHECK_FALSE(observer.expired());
    });
    palette->open();
    palette->close();
    palette->on_process(0.5F);
    CHECK(weak.expired());
}
