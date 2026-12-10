/// showcase/page_registry.hpp — Stage 2 单一页面注册表（MainWindow / page_probe / tests 共用）。
#pragma once

#include "component_catalog.hpp"

#include <nandina/app/nan_page.hpp>
#include <nandina/app/nan_router.hpp>

#include <span>
#include <string_view>

namespace nandina::showcase
{
    enum class PageId {
        // Stage 2 (13 pages, 46/46 catalog coverage)
        overview,
        foundations,
        actions,
        inputs,
        display,
        feedback,
        data_views,
        navigation,
        overlays,
        dialogs,
        layout,
        interaction,
        theme_motion,
    };

    struct PageDescriptor {
        PageId id = PageId::overview;
        std::string_view key;
        std::string_view route_address;
        std::string_view title;
        std::string_view english_title;
        std::string_view nav_group;
        bool legacy = false;
        bool golden = true;
        bool deterministic = true;
        bool needs_assets = false;
        std::span<const ComponentId> components;
        app::PageKey (*page_key_fn)() noexcept = nullptr;
        app::RouteEntry (*route_fn)(app::RouteOptions) = nullptr;
        bool (*start_fn)(app::NanRouter&) = nullptr;
    };

    /// 全部注册的 Stage 2 13 个官方组件实验室页面。
    [[nodiscard]] auto all_pages() noexcept -> std::span<const PageDescriptor>;
    /// 与 `all_pages()` 等价的语义别名（Stage 2 13 页，46/46 组件覆盖）。
    [[nodiscard]] auto v2_pages() noexcept -> std::span<const PageDescriptor>;

    [[nodiscard]] auto find_page_by_id(PageId id) noexcept -> const PageDescriptor*;
    [[nodiscard]] auto find_page_by_key(std::string_view key) noexcept -> const PageDescriptor*;
    [[nodiscard]] auto find_page_by_page_key(app::PageKey key) noexcept -> const PageDescriptor*;

    /// 构建 Stage 2 13 页路由表（MainWindow、page_probe 与 tests 共用）。
    [[nodiscard]] auto build_v2_routes() -> app::Routes;
} // namespace nandina::showcase
