#include "theme_test_support.hpp"

#include <nandina/app/nan_router.hpp>
#include <nandina/app/shell_context.hpp>
#include <nandina/reactive/graph.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/render/draw_context.hpp>
#include <nandina/render/image_decoder.hpp>
#include <nandina/render/render_device.hpp>
#include <nandina/render/texture_cache.hpp>
#include <nandina/resource/backends/memory_backend.hpp>
#include <nandina/resource/resource_manager.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <nandina/semantics/semantics.hpp>
#include <nandina/theme/builtin_themes.hpp>
#include <nandina/widget/accordion.hpp>
#include <nandina/widget/alert.hpp>
#include <nandina/widget/alert_dialog.hpp>
#include <nandina/widget/aspect_ratio.hpp>
#include <nandina/widget/avatar.hpp>
#include <nandina/widget/breadcrumb.hpp>
#include <nandina/widget/button.hpp>
#include <nandina/widget/checkbox.hpp>
#include <nandina/widget/chip.hpp>
#include <nandina/widget/collapsible.hpp>
#include <nandina/widget/combobox.hpp>
#include <nandina/widget/command_palette.hpp>
#include <nandina/widget/context_menu.hpp>
#include <nandina/widget/data_table.hpp>
#include <nandina/widget/dialog.hpp>
#include <nandina/widget/dropdown_menu.hpp>
#include <nandina/widget/gesture_area.hpp>
#include <nandina/widget/image.hpp>
#include <nandina/widget/label.hpp>
#include <nandina/widget/list_view.hpp>
#include <nandina/widget/pagination.hpp>
#include <nandina/widget/pointer_area.hpp>
#include <nandina/widget/popover.hpp>
#include <nandina/widget/progress_bar.hpp>
#include <nandina/widget/resizable.hpp>
#include <nandina/widget/select.hpp>
#include <nandina/widget/sheet.hpp>
#include <nandina/widget/skeleton.hpp>
#include <nandina/widget/slider.hpp>
#include <nandina/widget/spinner.hpp>
#include <nandina/widget/switch.hpp>
#include <nandina/widget/table.hpp>
#include <nandina/widget/tabs.hpp>
#include <nandina/widget/text_field.hpp>
#include <nandina/widget/toggle.hpp>
#include <nandina/widget/tree_view.hpp>
#include <showcase/component_catalog.hpp>
#include <showcase/components/lab_chrome.hpp>
#include <showcase/components/lab_shell.hpp>
#include <showcase/page_registry.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

using namespace nandina;

namespace
{
    [[nodiscard]] auto find_named(scene::NanNode* node, const std::string_view name)
        -> scene::NanControl* {
        if (node == nullptr) {
            return nullptr;
        }
        if (node->name() == name) {
            return node->as_control();
        }
        for (std::size_t i = 0; i < node->child_count(); ++i) {
            if (auto* found = find_named(node->get_child(i), name); found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }
} // namespace

TEST_CASE(
    "showcase Stage 2 page registry covers all 46 public catalog components uniquely",
    "[showcase][registry][coverage]"
) {
    const auto v2 = showcase::v2_pages();
    REQUIRE(v2.size() == 13);
    REQUIRE(showcase::all_pages().size() == v2.size());

    std::set<std::string> keys;
    std::set<std::string> v2_addresses;
    std::array<bool, static_cast<std::size_t>(showcase::ComponentId::count)> covered {};

    for (const auto& page: v2) {
        CHECK_FALSE(page.legacy);
        CHECK(page.golden);
        CHECK(page.deterministic);
        CHECK_FALSE(page.key.empty());
        CHECK_FALSE(page.route_address.empty());
        CHECK_FALSE(page.title.empty());
        CHECK_FALSE(page.english_title.empty());
        CHECK_FALSE(page.nav_group.empty());
        CHECK(keys.insert(std::string(page.key)).second);
        CHECK(v2_addresses.insert(std::string(page.route_address)).second);
        REQUIRE(page.page_key_fn != nullptr);
        REQUIRE(page.route_fn != nullptr);
        REQUIRE(page.start_fn != nullptr);
        CHECK(showcase::find_page_by_id(page.id) == &page);
        CHECK(showcase::find_page_by_key(page.key) == &page);
        CHECK(showcase::find_page_by_page_key(page.page_key_fn()) == &page);

        for (const auto comp: page.components) {
            const auto idx = static_cast<std::size_t>(comp);
            REQUIRE(idx < covered.size());
            covered[idx] = true;
        }
    }

    for (const auto& info: showcase::kComponentCatalog) {
        const auto idx = static_cast<std::size_t>(info.id);
        INFO("Uncovered component in Stage 2 page_registry: " << info.name);
        CHECK(covered[idx]);
    }
}

TEST_CASE(
    "showcase Stage 2 pages mount in LabShell with compact header and centered wide layout",
    "[showcase][registry][layout]"
) {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto overlay_host = scene::OverlayHost::create();
    app::NanRouter router {
        graph,
        themes,
        nullptr,
        {},
        nullptr,
        nullptr,
        nullptr,
        overlay_host.get(),
    };
    const auto routes = showcase::build_v2_routes();
    REQUIRE(router.configure(routes).has_value());

    reactive::ReactiveScope shell_scope {graph};
    const app::ShellContext shell_context {
        graph,
        shell_scope,
        themes,
        nullptr,
        overlay_host.get(),
        nullptr,
        router.navigation(),
        router.outlet(),
        routes,
        router.current_page(),
    };
    const showcase::LabShell lab_shell {shell_context};
    auto shell_view = lab_shell.build_shell();
    REQUIRE(shell_view != nullptr);
    auto* shell_control = shell_view->as_control();
    REQUIRE(shell_control != nullptr);
    overlay_host->set_content(std::shared_ptr<scene::NanControl>(shell_view, shell_control));

    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(overlay_host);

    for (const auto& page: showcase::v2_pages()) {
        INFO("Stage 2 page: " << page.key);
        REQUIRE(page.start_fn(router));
        CHECK(router.current_page_key() == page.page_key_fn());
        REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

        auto* header = find_named(router.outlet().get(), "lab_page_header");
        REQUIRE(header != nullptr);
        CHECK(header->height() > 0.0F);
        CHECK(header->height() <= showcase::kLabHeaderMaxHeight);
    }

    // 宽屏/全屏弹性居中检验：阅读列 max_width=1040 在 1920 宽视口下应左右对称居中。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::actions)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1920.0F, 1080.0F)) >= 1);
    auto* wide_header = find_named(router.outlet().get(), "lab_page_header");
    REQUIRE(wide_header != nullptr);
    const auto outlet_rect = router.outlet()->global_bounds();
    const auto header_rect = wide_header->global_bounds();
    const float left_margin = header_rect.get_left() - outlet_rect.get_left();
    const float right_margin = outlet_rect.get_right() - header_rect.get_right();
    CHECK(header_rect.get_width() <= showcase::kLabContentMaxWidth + 1.0F);
    CHECK(std::abs(left_margin - right_margin) <= 2.0F);
    CHECK(left_margin > 100.0F);
}

TEST_CASE(
    "Stage 2 Actions, Inputs, and Display pages wire live playgrounds and varied switchers",
    "[showcase][v2][batch-c1]"
) {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto overlay_host = scene::OverlayHost::create();
    app::NanRouter router {
        graph,
        themes,
        nullptr,
        {},
        nullptr,
        nullptr,
        nullptr,
        overlay_host.get(),
    };
    const auto routes = showcase::build_v2_routes();
    REQUIRE(router.configure(routes).has_value());

    overlay_host->set_content(router.outlet());
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(overlay_host);

    // 1. ActionsPage: 顶部 Tabs 切换 + Button 实时响应式属性台 + Chip 移除/恢复。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::actions)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* hero_btn =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "actions-hero-button"));
    auto* disabled_sw =
        static_cast<widget::Switch*>(find_named(router.outlet().get(), "actions-disabled-switch"));
    auto* actions_tabs =
        static_cast<widget::Tabs*>(find_named(router.outlet().get(), "actions-tabs"));
    REQUIRE(hero_btn != nullptr);
    REQUIRE(disabled_sw != nullptr);
    REQUIRE(actions_tabs != nullptr);

    CHECK_FALSE(hero_btn->disabled());
    disabled_sw->toggle();
    graph.flush();
    CHECK(hero_btn->disabled());

    // 切到 Tab 3（Chip 标签），验证真实移除与恢复。
    actions_tabs->select(3);
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* chip_wrap = find_named(router.outlet().get(), "actions-chip-wrap");
    auto* cpp_chip =
        static_cast<widget::Chip*>(find_named(router.outlet().get(), "actions-chip-C++26"));
    auto* reset_btn =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "actions-chip-reset"));
    REQUIRE(chip_wrap != nullptr);
    REQUIRE(cpp_chip != nullptr);
    REQUIRE(reset_btn != nullptr);
    const std::size_t initial_chips = chip_wrap->child_count();
    REQUIRE(initial_chips == 7);
    REQUIRE(tree.perform_semantics_action(
        cpp_chip->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    CHECK(chip_wrap->child_count() == initial_chips - 1);
    REQUIRE(tree.perform_semantics_action(
        reset_btn->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    CHECK(chip_wrap->child_count() == initial_chips);

    // 2. InputsPage: 左侧纵向分类栏切换 + TextField 实时 invalid + Checkbox 父子半选联动。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::inputs)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* hero_field = static_cast<widget::TextField*>(
        find_named(router.outlet().get(), "inputs-hero-text-field")
    );
    auto* invalid_sw =
        static_cast<widget::Switch*>(find_named(router.outlet().get(), "inputs-invalid-switch"));
    auto* cat_boolean =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "inputs-cat-2"));
    REQUIRE(hero_field != nullptr);
    REQUIRE(invalid_sw != nullptr);
    REQUIRE(cat_boolean != nullptr);

    CHECK_FALSE(hero_field->invalid());
    invalid_sw->toggle();
    graph.flush();
    CHECK(hero_field->invalid());

    REQUIRE(tree.perform_semantics_action(
        cat_boolean->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* master_cb = static_cast<widget::Checkbox*>(
        find_named(router.outlet().get(), "inputs-checkbox-indeterminate")
    );
    REQUIRE(master_cb != nullptr);
    CHECK(master_cb->indeterminate());
    master_cb->toggle();
    CHECK_FALSE(master_cb->indeterminate());
    CHECK(master_cb->checked());

    // 3. DisplayPage: 分段 ToggleGroup 切换（图片画廊 → 排版实验室 → 头像与徽章）。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::display)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* hero_img =
        static_cast<widget::Image*>(find_named(router.outlet().get(), "display-image-hero"));
    auto* mode_typo =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "display-mode-1"));
    auto* mode_prim =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "display-mode-2"));
    REQUIRE(hero_img != nullptr);
    REQUIRE(mode_typo != nullptr);
    REQUIRE(mode_prim != nullptr);
    CHECK(hero_img->scale_mode() == widget::ImageScale::cover);
    CHECK(hero_img->height() == 232.0F);

    mode_typo->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* wrap_label =
        static_cast<widget::Label*>(find_named(router.outlet().get(), "display-wrap-demo-label"));
    REQUIRE(wrap_label != nullptr);
    CHECK(wrap_label->wrap() == theme::TextWrap::wrap);
    CHECK(wrap_label->overflow() == theme::TextOverflow::ellipsis);

    mode_prim->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* live_avatar =
        static_cast<widget::Avatar*>(find_named(router.outlet().get(), "display-live-avatar"));
    REQUIRE(live_avatar != nullptr);
    CHECK(live_avatar->initials() == "南");
}

TEST_CASE(
    "Stage 2 Feedback, DataViews, and Navigation pages wire virtualization and interactive flows",
    "[showcase][v2][batch-c2]"
) {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto overlay_host = scene::OverlayHost::create();
    app::NanRouter router {
        graph,
        themes,
        nullptr,
        {},
        nullptr,
        nullptr,
        nullptr,
        overlay_host.get(),
    };
    const auto routes = showcase::build_v2_routes();
    REQUIRE(router.configure(routes).has_value());

    overlay_host->set_content(router.outlet());
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(overlay_host);

    // 1. FeedbackPage: Alert / ProgressBar / Skeleton+EmptyState 切换验证。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::feedback)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* hero_alert =
        static_cast<widget::Alert*>(find_named(router.outlet().get(), "feedback-hero-alert"));
    auto* mode_progress =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "feedback-mode-1"));
    auto* mode_loading =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "feedback-mode-2"));
    REQUIRE(hero_alert != nullptr);
    REQUIRE(mode_progress != nullptr);
    REQUIRE(mode_loading != nullptr);
    CHECK(hero_alert->tone() == theme::AlertTone::info);
    CHECK(hero_alert->dismissible());

    mode_progress->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* progress_bar = static_cast<widget::ProgressBar*>(
        find_named(router.outlet().get(), "feedback-progress-bar")
    );
    REQUIRE(progress_bar != nullptr);
    CHECK(progress_bar->value() > 0.6F);

    mode_loading->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* skel_text =
        static_cast<widget::Skeleton*>(find_named(router.outlet().get(), "feedback-skeleton-text"));
    REQUIRE(skel_text != nullptr);
    CHECK(skel_text->lines() == 3);

    // 2. DataViewsPage: 500 行 DataTable 窗口化物化 + 1000 行 ListView + TreeView + Table。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::data_views)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* data_table =
        static_cast<widget::DataTable*>(find_named(router.outlet().get(), "data-views-table"));
    auto* data_tabs =
        static_cast<widget::Tabs*>(find_named(router.outlet().get(), "data-views-tabs"));
    REQUIRE(data_table != nullptr);
    REQUIRE(data_tabs != nullptr);
    CHECK(data_table->row_count() == 500);
    // 窗口化物化：可见单元格数量远小于 500 * 4 = 2000。
    CHECK(data_table->item_count() > 0);
    CHECK(data_table->item_count() < 200);

    data_tabs->select(1);
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* list_view =
        static_cast<widget::ListView*>(find_named(router.outlet().get(), "data-views-list"));
    REQUIRE(list_view != nullptr);
    CHECK(list_view->row_count() == 1000);
    CHECK(list_view->item_count() > 0);
    CHECK(list_view->item_count() < 50);

    data_tabs->select(2);
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* tree_view =
        static_cast<widget::TreeView*>(find_named(router.outlet().get(), "data-views-tree"));
    REQUIRE(tree_view != nullptr);
    CHECK(tree_view->node_count() == 12);
    CHECK(tree_view->is_expanded(widget::RowId {1}));
    CHECK(tree_view->is_expanded(widget::RowId {3}));

    data_tabs->select(3);
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* static_table =
        static_cast<widget::Table*>(find_named(router.outlet().get(), "data-views-static-table"));
    REQUIRE(static_table != nullptr);
    CHECK(static_table->row_count() == 4);

    // 3. NavigationPage: Breadcrumb + Pagination + Collapsible + Accordion 模式切换。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::navigation)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* breadcrumb =
        static_cast<widget::Breadcrumb*>(find_named(router.outlet().get(), "nav-breadcrumb"));
    auto* pagination =
        static_cast<widget::Pagination*>(find_named(router.outlet().get(), "nav-pagination"));
    auto* nav_cat_acc =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "nav-cat-3"));
    REQUIRE(breadcrumb != nullptr);
    REQUIRE(pagination != nullptr);
    REQUIRE(nav_cat_acc != nullptr);
    CHECK(breadcrumb->item_count() == 4);
    CHECK(pagination->page_count() == 18);
    CHECK(pagination->current_page() == 5);
    pagination->go_to_page(6);
    CHECK(pagination->current_page() == 6);

    REQUIRE(tree.perform_semantics_action(
        nav_cat_acc->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* accordion =
        static_cast<widget::Accordion*>(find_named(router.outlet().get(), "nav-accordion"));
    auto* acc_mode =
        static_cast<widget::Switch*>(find_named(router.outlet().get(), "nav-accordion-mode"));
    REQUIRE(accordion != nullptr);
    REQUIRE(acc_mode != nullptr);
    CHECK(accordion->mode() == widget::AccordionMode::single);
    CHECK(accordion->is_open("reactive"));
    acc_mode->toggle();
    graph.flush();
    CHECK(accordion->mode() == widget::AccordionMode::multiple);
    CHECK(accordion->toggle("tokens"));
    CHECK(accordion->is_open("reactive"));
    CHECK(accordion->is_open("tokens"));
}

TEST_CASE(
    "Stage 2 Overlays, Dialogs, and Layout pages wire portals, modals, and split layout",
    "[showcase][v2][batch-c3]"
) {
    reactive::Graph graph;
    theme_test::Manager themes;
    auto overlay_host = scene::OverlayHost::create();
    app::NanRouter router {
        graph,
        themes,
        nullptr,
        {},
        nullptr,
        nullptr,
        nullptr,
        overlay_host.get(),
    };
    const auto routes = showcase::build_v2_routes();
    REQUIRE(router.configure(routes).has_value());

    overlay_host->set_content(router.outlet());
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_root(overlay_host);

    // 1. OverlaysPage: Popover 打开/关闭 + DropdownMenu + ContextMenu disabled 切换。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::overlays)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* popover =
        static_cast<widget::Popover*>(find_named(router.outlet().get(), "overlays-popover"));
    auto* overlays_tabs =
        static_cast<widget::Tabs*>(find_named(router.outlet().get(), "overlays-tabs"));
    REQUIRE(popover != nullptr);
    REQUIRE(overlays_tabs != nullptr);
    CHECK_FALSE(popover->is_open());
    popover->open();
    CHECK(popover->is_open());
    popover->close();
    CHECK_FALSE(popover->is_open());

    overlays_tabs->select(2);
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* ctx_menu = static_cast<widget::ContextMenu*>(
        find_named(router.outlet().get(), "overlays-context-menu")
    );
    auto* ctx_disabled =
        static_cast<widget::Switch*>(find_named(router.outlet().get(), "overlays-ctx-disabled"));
    REQUIRE(ctx_menu != nullptr);
    REQUIRE(ctx_disabled != nullptr);
    CHECK_FALSE(ctx_menu->disabled());
    ctx_disabled->toggle();
    graph.flush();
    CHECK(ctx_menu->disabled());

    // 2. DialogsPage: Dialog / AlertDialog / Sheet / CommandPalette 真实打开关闭。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::dialogs)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* dialog =
        static_cast<widget::Dialog*>(find_named(router.outlet().get(), "dialogs-standard"));
    auto* alert_dialog =
        static_cast<widget::AlertDialog*>(find_named(router.outlet().get(), "dialogs-alert"));
    auto* mode_sheet =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "dialogs-mode-1"));
    auto* mode_palette =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "dialogs-mode-2"));
    REQUIRE(dialog != nullptr);
    REQUIRE(alert_dialog != nullptr);
    REQUIRE(mode_sheet != nullptr);
    REQUIRE(mode_palette != nullptr);

    dialog->open();
    CHECK(dialog->is_open());
    dialog->close();
    CHECK_FALSE(dialog->is_open());

    alert_dialog->open();
    CHECK(alert_dialog->is_open());
    alert_dialog->close();
    CHECK_FALSE(alert_dialog->is_open());

    mode_sheet->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* sheet = static_cast<widget::Sheet*>(find_named(router.outlet().get(), "dialogs-sheet"));
    REQUIRE(sheet != nullptr);
    sheet->open();
    CHECK(sheet->is_open());
    sheet->close();
    CHECK_FALSE(sheet->is_open());

    mode_palette->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* palette = static_cast<widget::CommandPalette*>(
        find_named(router.outlet().get(), "dialogs-command-palette")
    );
    REQUIRE(palette != nullptr);
    palette->open();
    CHECK(palette->is_open());
    palette->close();
    CHECK_FALSE(palette->is_open());

    // 3. LayoutPage: Resizable + AspectRatio + AnchorCanvas。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::layout)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* resizable =
        static_cast<widget::Resizable*>(find_named(router.outlet().get(), "layout-resizable"));
    auto* cat_aspect =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "layout-cat-1"));
    auto* cat_anchor =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "layout-cat-2"));
    REQUIRE(resizable != nullptr);
    REQUIRE(cat_aspect != nullptr);
    REQUIRE(cat_anchor != nullptr);
    CHECK(resizable->first_pane_rect().get_width() >= 120.0F);
    CHECK(resizable->second_pane_rect().get_width() >= 160.0F);

    // 切到垂直分栏后，高度与最小面板高度应留出充足拖拽区间，不能被最小约束锁死。
    auto* vert_toggle =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "layout-resizable-vert"));
    REQUIRE(vert_toggle != nullptr);
    vert_toggle->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    CHECK(resizable->axis() == widget::LayoutAxis::vertical);
    resizable->set_ratio(0.30F);
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    const float top_at_30 = resizable->first_pane_rect().get_height();
    resizable->set_ratio(0.65F);
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    const float top_at_65 = resizable->first_pane_rect().get_height();
    CHECK(top_at_30 >= 80.0F);
    CHECK(top_at_65 > top_at_30 + 80.0F);
    CHECK(resizable->second_pane_rect().get_height() >= 96.0F);

    REQUIRE(tree.perform_semantics_action(
        cat_aspect->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* aspect =
        static_cast<widget::AspectRatio*>(find_named(router.outlet().get(), "layout-aspect-ratio"));
    REQUIRE(aspect != nullptr);
    const auto cr = aspect->content_rect();
    REQUIRE(cr.get_height() > 0.0F);
    CHECK(std::abs((cr.get_width() / cr.get_height()) - (16.0F / 9.0F)) < 0.05F);

    REQUIRE(tree.perform_semantics_action(
        cat_anchor->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* anchor_canvas = find_named(router.outlet().get(), "layout-anchor-canvas");
    REQUIRE(anchor_canvas != nullptr);
    CHECK(anchor_canvas->child_count() == 4);
}

TEST_CASE(
    "Stage 2 S2-D pages (Overview, Foundations, Interaction, ThemeMotion) work end-to-end",
    "[showcase][v2][batch-d]"
) {
    reactive::Graph graph;
    theme_test::Manager themes;
    theme::register_default_theme_families(themes);
    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);

    auto host = scene::OverlayHost::create();
    app::NanRouter router {
        graph,
        themes,
        nullptr,
        {},
        nullptr,
        nullptr,
        nullptr,
        host.get(),
    };
    const auto routes = showcase::build_v2_routes();
    REQUIRE(router.configure(routes).has_value());
    host->set_content(router.outlet());
    tree.set_root(host);

    // 1. OverviewPage: 筛选分组 + 点击跳转至 ActionsPage。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::overview)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    auto* filter_core =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "overview-filter-1"));
    auto* cta_actions =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "overview-cta-actions"));
    REQUIRE(filter_core != nullptr);
    REQUIRE(cta_actions != nullptr);
    CHECK(find_named(router.outlet().get(), "overview-jump-actions") != nullptr);
    CHECK(find_named(router.outlet().get(), "overview-jump-theme_motion") != nullptr);

    filter_core->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    CHECK(find_named(router.outlet().get(), "overview-jump-actions") != nullptr);
    CHECK(find_named(router.outlet().get(), "overview-jump-theme_motion") == nullptr);

    REQUIRE(tree.perform_semantics_action(
        cta_actions->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    CHECK(
        router.current_page().peek()
        == showcase::find_page_by_id(showcase::PageId::actions)->page_key_fn()
    );

    // 2. FoundationsPage: Tabs 切换色板 / 排版阶梯 + 滑块 / 间距圆角。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::foundations)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* f_tabs =
        static_cast<widget::Tabs*>(find_named(router.outlet().get(), "foundations-tabs"));
    REQUIRE(f_tabs != nullptr);
    CHECK(f_tabs->selected_index() == 0);

    f_tabs->select(1);
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* width_slider = static_cast<widget::Slider*>(
        find_named(router.outlet().get(), "foundations-wrap-width-slider")
    );
    REQUIRE(width_slider != nullptr);
    REQUIRE(tree.perform_semantics_action(
        width_slider->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::decrement}
    ));
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    f_tabs->select(2);
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);

    // 3. InteractionPage: PointerArea / GestureArea + 键盘焦点禁用跳过 + 实时语义树抽样。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::interaction)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    CHECK(find_named(router.outlet().get(), "interaction-pointer-area") != nullptr);
    CHECK(find_named(router.outlet().get(), "interaction-gesture-area") != nullptr);

    auto* mode_focus =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "interaction-mode-1"));
    auto* mode_sem =
        static_cast<widget::Toggle*>(find_named(router.outlet().get(), "interaction-mode-2"));
    REQUIRE(mode_focus != nullptr);
    REQUIRE(mode_sem != nullptr);

    mode_focus->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* focus_1 =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "interaction-focus-1"));
    auto* focus_3 =
        static_cast<widget::Checkbox*>(find_named(router.outlet().get(), "interaction-focus-3"));
    auto* focus_trigger = static_cast<widget::Button*>(
        find_named(router.outlet().get(), "interaction-focus-trigger")
    );
    REQUIRE(focus_1 != nullptr);
    REQUIRE(focus_3 != nullptr);
    REQUIRE(focus_trigger != nullptr);
    CHECK(focus_3->disabled());
    REQUIRE(tree.perform_semantics_action(
        focus_trigger->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    CHECK(tree.focused_node() == focus_1);

    mode_sem->toggle();
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* sem_sample = static_cast<widget::Button*>(
        find_named(router.outlet().get(), "interaction-semantics-sample")
    );
    auto* sem_status = static_cast<widget::Label*>(
        find_named(router.outlet().get(), "interaction-semantics-status")
    );
    REQUIRE(sem_sample != nullptr);
    REQUIRE(sem_status != nullptr);
    REQUIRE(tree.perform_semantics_action(
        sem_sample->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    CHECK(sem_status->text().find("节点总数") != std::string_view::npos);

    // 4. ThemeMotionPage: 4 主题族预览 + 应用到全局 + 外观偏好 + Reduced Motion。
    REQUIRE(showcase::find_page_by_id(showcase::PageId::theme_motion)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* apply_fluent =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "theme-apply-fluent"));
    auto* cat_appearance =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "theme-cat-1"));
    auto* cat_motion =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "theme-cat-2"));
    REQUIRE(apply_fluent != nullptr);
    REQUIRE(cat_appearance != nullptr);
    REQUIRE(cat_motion != nullptr);

    REQUIRE(tree.perform_semantics_action(
        apply_fluent->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    const auto* pair = std::get_if<theme::AppearanceThemeSelection>(&themes.selection());
    REQUIRE(pair != nullptr);
    CHECK(pair->light == *theme::ThemeSchemeId::parse("nandina:fluent/light"));

    REQUIRE(tree.perform_semantics_action(
        cat_appearance->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* pref_dark =
        static_cast<widget::Button*>(find_named(router.outlet().get(), "theme-pref-dark"));
    REQUIRE(pref_dark != nullptr);
    REQUIRE(tree.perform_semantics_action(
        pref_dark->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    CHECK(themes.appearance() == theme::ColorAppearance::dark);

    REQUIRE(tree.perform_semantics_action(
        cat_motion->semantics_id(),
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    graph.flush();
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 800.0F)) >= 1);
    auto* motion_sw = static_cast<widget::Switch*>(
        find_named(router.outlet().get(), "theme-reduced-motion-switch")
    );
    auto* motion_spinner =
        static_cast<widget::Spinner*>(find_named(router.outlet().get(), "theme-motion-spinner"));
    REQUIRE(motion_sw != nullptr);
    REQUIRE(motion_spinner != nullptr);
    motion_sw->toggle();
    CHECK(themes.system_preferences().reduced_motion);
}

TEST_CASE(
    "Stage 2 DisplayPage shares TextureCache uploads across multiple Image views and LabShell syncs external theme changes",
    "[showcase][v2][assets][shell]"
) {
    class ImageProbeDevice final: public render::IRenderDevice {
    public:
        std::uint64_t next_id = 1;
        std::size_t uploads = 0;
        std::size_t texture_draws = 0;
        std::unordered_map<std::uint64_t, foundation::NanSize> sizes;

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
        void draw_circle(const foundation::NanPoint&, float, const foundation::NanColor&) override {
        }
        void draw_line(
            const foundation::NanPoint&,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        void draw_text(
            std::string_view,
            const foundation::NanPoint&,
            float,
            const foundation::NanColor&
        ) override {}
        [[nodiscard]] auto supports_rgba_texture_upload() const -> bool override {
            return true;
        }
        [[nodiscard]] auto
        create_rgba_texture(const int width, const int height, std::span<const std::uint8_t> rgba)
            -> render::TextureHandle override {
            if (width <= 0 || height <= 0
                || rgba.size() != static_cast<std::size_t>(width) * height * 4U)
            {
                return {};
            }
            const auto id = next_id++;
            ++uploads;
            sizes.emplace(
                id,
                foundation::NanSize(static_cast<float>(width), static_cast<float>(height))
            );
            return render::TextureHandle {.value = id};
        }
        void destroy_texture(const render::TextureHandle handle) override {
            sizes.erase(handle.value);
        }
        [[nodiscard]] auto texture_size(const render::TextureHandle handle)
            -> foundation::NanSize override {
            const auto found = sizes.find(handle.value);
            return found != sizes.end() ? found->second : foundation::NanSize {};
        }
        void draw_texture_region(
            const render::TextureHandle,
            const foundation::NanRect&,
            const foundation::NanRect&,
            const foundation::NanColor&
        ) override {
            ++texture_draws;
        }
    };

    resource::ResourceManager resources;
    const std::filesystem::path root(NANDINA_SHOWCASE_ASSETS_DIR);
    REQUIRE(std::filesystem::is_directory(root));
    std::vector<std::pair<std::string, std::filesystem::path>> files;
    for (const auto& entry: std::filesystem::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        const auto relative = std::filesystem::relative(entry.path(), root);
        const auto key = relative.generic_string();
        std::string ext = entry.path().extension().string();
        for (char& ch: ext) {
            ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? (ch - 'A' + 'a') : ch);
        }
        if (!key.empty() && key.front() != '.' && (ext == ".jpg" || ext == ".jpeg")) {
            files.emplace_back(key, entry.path());
        }
    }
    std::ranges::sort(files, {}, &std::pair<std::string, std::filesystem::path>::first);
    REQUIRE(files.size() == 4);

    auto backend = std::make_shared<resource::MemoryBackend>("showcase-assets");
    std::uint64_t next_id = 1;
    for (const auto& [key, path]: files) {
        std::ifstream input(path, std::ios::binary);
        REQUIRE(input.good());
        std::vector<std::uint8_t> bytes(
            (std::istreambuf_iterator<char>(input)),
            std::istreambuf_iterator<char>()
        );
        resource::ResourceId::Bytes id_bytes {};
        const std::uint64_t current = next_id++;
        for (int shift = 0; shift < 8; ++shift) {
            id_bytes[15 - shift] = static_cast<std::uint8_t>((current >> (shift * 8)) & 0xFFU);
        }
        REQUIRE(backend
                    ->insert(
                        resource::ResourceId(id_bytes),
                        resource::ResourceKey(key),
                        "image/jpeg",
                        std::move(bytes)
                    )
                    .has_value());
    }
    (void)resources.mount(std::move(backend), 0);

    ImageProbeDevice device;
    render::TextureCache textures(
        device,
        render::TextureCacheLimits {},
        render::TextureCacheAsyncServices {.decoder = render::make_cpu_image_decoder()}
    );

    reactive::Graph graph;
    reactive::ReactiveScope shell_scope {graph};
    theme_test::Manager themes;
    theme::register_default_theme_families(themes);
    auto host = scene::OverlayHost::create();
    app::NanRouter router {
        graph,
        themes,
        nullptr,
        {},
        &resources,
        nullptr,
        nullptr,
        host.get(),
    };
    const auto routes = showcase::build_v2_routes();
    REQUIRE(router.configure(routes).has_value());

    app::ShellContext shell_ctx {
        graph,
        shell_scope,
        themes,
        &resources,
        host.get(),
        nullptr,
        router.navigation(),
        router.outlet(),
        routes,
        router.current_page(),
    };
    auto shell_view = showcase::LabShell(shell_ctx).build_shell();
    auto shell_root = std::shared_ptr<scene::NanControl>(shell_view, shell_view->as_control());
    host->set_content(std::move(shell_root));

    scene::NanSceneTree tree;
    tree.set_theme_manager(themes);
    tree.set_texture_cache(textures);
    tree.set_root(host);

    REQUIRE(showcase::find_page_by_id(showcase::PageId::display)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 1600.0F)) >= 1);

    textures.begin_frame();
    render::DrawContext draw_ctx {device};
    tree.render(draw_ctx);

    // DisplayPage renders 1 hero cover + 3 square scale comparisons reusing the cached texture.
    CHECK(device.uploads >= 2);
    CHECK(device.uploads <= 4);
    CHECK(device.texture_draws == 4);
    CHECK(textures.retained_entries() == device.uploads);

    // External ThemeManager appearance switch must sync LabShell's dark-mode Switch.
    auto* dark_sw = static_cast<widget::Switch*>(find_named(host.get(), "lab-shell-dark-mode"));
    auto* family_sel =
        static_cast<widget::Select*>(find_named(host.get(), "lab-shell-theme-family"));
    auto* motion_sw =
        static_cast<widget::Switch*>(find_named(host.get(), "lab-shell-reduced-motion"));
    REQUIRE(dark_sw != nullptr);
    REQUIRE(family_sel != nullptr);
    REQUIRE(motion_sw != nullptr);
    CHECK_FALSE(dark_sw->checked());
    CHECK(family_sel->selected_index() == 0);
    CHECK_FALSE(motion_sw->checked());

    REQUIRE(themes.select(
        theme::AppearanceThemeSelection {
            *theme::ThemeSchemeId::parse("nandina:default/light"),
            *theme::ThemeSchemeId::parse("nandina:default/dark"),
            theme::ThemePreference::dark,
        }
    ));
    graph.flush();
    CHECK(dark_sw->checked());
    CHECK(family_sel->selected_index() == 0);

    // External ThemeManager family switch (e.g. from ThemeMotionPage's "应用到全局")
    // must sync LabShell's theme-family Select.
    REQUIRE(themes.select(
        theme::AppearanceThemeSelection {
            *theme::ThemeSchemeId::parse("nandina:fluent/light"),
            *theme::ThemeSchemeId::parse("nandina:fluent/dark"),
            theme::ThemePreference::dark,
        }
    ));
    graph.flush();
    CHECK(family_sel->selected_index() == 2);

    // FixedThemeSelection matching a known family scheme must also sync the Select.
    REQUIRE(themes.select(
        theme::FixedThemeSelection {*theme::ThemeSchemeId::parse("nandina:butter/light")}
    ));
    graph.flush();
    CHECK(family_sel->selected_index() == 1);
    CHECK_FALSE(dark_sw->checked());

    // External reduced_motion change must sync LabShell's reduced-motion Switch.
    auto prefs = themes.system_preferences();
    prefs.reduced_motion = true;
    themes.set_system_preferences(prefs);
    graph.flush();
    CHECK(motion_sw->checked());

    prefs.reduced_motion = false;
    themes.set_system_preferences(prefs);
    graph.flush();
    CHECK_FALSE(motion_sw->checked());

    // Navigating to ThemeMotionPage and activating "应用到全局" must sync LabShell's Select.
    REQUIRE(showcase::find_page_by_id(showcase::PageId::theme_motion)->start_fn(router));
    REQUIRE(tree.layout_root(foundation::NanSize(1200.0F, 1600.0F)) >= 1);
    auto* apply_material = find_named(router.outlet().get(), "theme-apply-material");
    REQUIRE(apply_material != nullptr);
    REQUIRE(apply_material->on_semantics_action(
        semantics::ActionRequest {.action = semantics::Action::activate}
    ));
    graph.flush();
    CHECK(family_sel->selected_index() == 3);

    router.clear();
    host->clear_content();
    tree.set_root(nullptr);
    tree.clear_texture_cache();
    textures.clear();
    CHECK(device.sizes.empty());
}
