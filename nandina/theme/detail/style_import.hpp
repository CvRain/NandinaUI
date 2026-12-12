#ifndef NANDINA_EXPERIMENT_THEME_DETAIL_STYLE_IMPORT_HPP
#define NANDINA_EXPERIMENT_THEME_DETAIL_STYLE_IMPORT_HPP

#include "../style_document.hpp"

#include <functional>

namespace nandina::theme::detail
{
    /// The application may register its fonts after validation and before theme publication.
    struct StyleImport {
        [[nodiscard]] static auto apply(
            const StyleDocument& document,
            ThemeManager& manager,
            const std::function<std::expected<void, std::string>()>& register_fonts = {}
        ) -> std::expected<void, std::string>;
    };
} // namespace nandina::theme::detail

#endif
