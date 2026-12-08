#include "theme_test_support.hpp"

#include <nandina/app/nan_router.hpp>
#include <nandina/app/shell_context.hpp>
#include <nandina/reactive/graph.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/scene/overlay_host.hpp>
#include <nandina/scene/scene_tree.hpp>
#include <showcase/component_catalog.hpp>
#include <showcase/components/lab_chrome.hpp>
#include <showcase/components/sidebar.hpp>
#include <showcase/page_registry.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <set>
#include <string>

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
    const auto legacy = showcase::legacy_pages();
    REQUIRE(v2.size() == 13);
    REQUIRE(legacy.size() == 9);
    REQUIRE(showcase::all_pages().size() == v2.size() + legacy.size());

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

    for (const auto& page: legacy) {
        CHECK(page.legacy);
        CHECK(keys.insert(std::string(page.key)).second);
        CHECK(showcase::find_page_by_key(page.key) == &page);
    }

    for (const auto& info: showcase::kComponentCatalog) {
        const auto idx = static_cast<std::size_t>(info.id);
        INFO("Uncovered component in Stage 2 page_registry: " << info.name);
        CHECK(covered[idx]);
    }
}

TEST_CASE(
    "showcase Stage 2 pages mount in router with Sidebar shell and compact <=84px header",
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
    const showcase::Sidebar sidebar {shell_context};
    auto shell_view = sidebar.build_shell();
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
}
