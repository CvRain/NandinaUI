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

        // Legacy Stage 1 pages (parallel until S2-E cutover)
        legacy_home,
        legacy_anchors,
        legacy_label,
        legacy_typography,
        legacy_image,
        legacy_input_focus,
        legacy_table,
        legacy_collapsible,
        legacy_surface,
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

    /// 全部页面（13 个 Stage 2 页面 + 9 个 legacy 并行页面）。
    [[nodiscard]] auto all_pages() noexcept -> std::span<const PageDescriptor>;
    /// 仅 Stage 2 的 13 个目标页面。
    [[nodiscard]] auto v2_pages() noexcept -> std::span<const PageDescriptor>;
    /// 仅 Stage 1 的 9 个 legacy 页面（S2-E 切换后移除）。
    [[nodiscard]] auto legacy_pages() noexcept -> std::span<const PageDescriptor>;

    [[nodiscard]] auto find_page_by_id(PageId id) noexcept -> const PageDescriptor*;
    [[nodiscard]] auto find_page_by_key(std::string_view key) noexcept -> const PageDescriptor*;
    [[nodiscard]] auto find_page_by_page_key(app::PageKey key) noexcept -> const PageDescriptor*;

    /// 构建 Stage 2 13 页路由表。
    [[nodiscard]] auto build_v2_routes() -> app::Routes;
    /// 构建旧版 Showcase 主窗口路由表（S2-B..S2-D 过渡期使用）。
    [[nodiscard]] auto build_legacy_showcase_routes() -> app::Routes;
    /// 构建旧版 page_probe 历史基线路由表（保持旧 18 Linux / 14 Windows golden 0 差异）。
    [[nodiscard]] auto build_legacy_probe_routes(bool interaction_mode = false) -> app::Routes;
} // namespace nandina::showcase
