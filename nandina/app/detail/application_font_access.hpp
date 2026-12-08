//
// app/detail/application_font_access — internal bridge to NanApplication's font services.
//
// Keeps experimental text engine types (`FontLoader`, `FontFamilyRegistry`) out of the
// public `app/nan_application.hpp` surface while letting framework internals (`NanWindow`,
// probes, and white-box tests) reach the underlying font services.
//

#ifndef NANDINA_EXPERIMENT_APP_DETAIL_APPLICATION_FONT_ACCESS_HPP
#define NANDINA_EXPERIMENT_APP_DETAIL_APPLICATION_FONT_ACCESS_HPP

#include "../nan_application.hpp"

namespace nandina::text
{
    class FontLoader;
    class FontFamilyRegistry;
} // namespace nandina::text

namespace nandina::app::detail
{

    struct ApplicationFontAccess {
        [[nodiscard]] static auto font_loader(NanApplication& app) -> text::FontLoader&;
        [[nodiscard]] static auto font_families(NanApplication& app) -> text::FontFamilyRegistry&;
    };

} // namespace nandina::app::detail

#endif // NANDINA_EXPERIMENT_APP_DETAIL_APPLICATION_FONT_ACCESS_HPP
