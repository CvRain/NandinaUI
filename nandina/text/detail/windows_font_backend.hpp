//
// text/detail/windows_font_backend — Windows DirectWrite runtime font discovery & planner.
//
// Zero compile-time/link-time dependency on dwrite.lib: loads `dwrite.dll` dynamically at runtime
// via `LoadLibraryW`, queries the desktop message font via `SystemParametersInfoW`, and exposes a
// small injectable interface so the full plan-assembly & fallback logic is unit-tested on all
// platforms without touching real OS fonts.
//

#ifndef NANDINA_EXPERIMENT_TEXT_DETAIL_WINDOWS_FONT_BACKEND_HPP
#define NANDINA_EXPERIMENT_TEXT_DETAIL_WINDOWS_FONT_BACKEND_HPP

#include "../../theme/font_request.hpp"
#include "../system_fonts.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace nandina::text::detail
{
    struct WindowsFontFaceMatch {
        std::filesystem::path file;
        std::uint32_t face_index = 0;
        std::string family;
        int weight = 400;
        theme::FontSlant slant = theme::FontSlant::normal;
        /// True when DirectWrite synthesized bold/oblique rather than matching a native face.
        bool simulated = false;
    };

    /// Runtime Windows font discovery abstraction (real DirectWrite `dwrite.dll` or test fake).
    class IWindowsFontBackend {
    public:
        virtual ~IWindowsFontBackend() = default;

        [[nodiscard]] virtual auto available() const -> bool = 0;

        /// Queries the active Windows desktop UI font family name (e.g. `Segoe UI` or
        /// `Microsoft YaHei UI` from `SPI_GETNONCLIENTMETRICS::lfMessageFont`).
        [[nodiscard]] virtual auto system_ui_family() const -> std::optional<std::string> = 0;

        /// Returns true if `family` exists in the system font collection.
        [[nodiscard]] virtual auto has_family(std::string_view family) const -> bool = 0;

        /// Resolves the best matching local font file and face index for `(family, weight, slant)`.
        [[nodiscard]] virtual auto
        match_face(std::string_view family, int weight, theme::FontSlant slant) const
            -> std::optional<WindowsFontFaceMatch> = 0;
    };

    /// Creates the runtime Windows DirectWrite backend on `_WIN32` (returns unavailable on other
    /// platforms or when `dwrite.dll` cannot be initialized).
    [[nodiscard]] auto create_runtime_windows_font_backend()
        -> std::unique_ptr<IWindowsFontBackend>;

    /// Reads optional `NANDINA_FONT_FAMILY` / `NANDINA_MONO_FONT_FAMILY` overrides into a hint.
    [[nodiscard]] auto query_windows_font_env_hint(
        const std::function<std::optional<std::string>(std::string_view)>& get_env = {}
    ) -> SystemFontHint;

    /// Injectable callbacks for deterministic unit testing of Windows system font plan assembly.
    struct WindowsSystemFontResolveCallbacks {
        std::function<FontResult<
            std::shared_ptr<FreeTypeFontFace>>(const std::filesystem::path&, std::uint32_t)>
            load_face;
        std::function<bool(const FreeTypeFontFace&, char32_t)> has_glyph;
        std::function<std::optional<std::filesystem::path>()> find_legacy_cjk;
    };

    /// Testable core of Windows `register_system_default_fonts()` using an injected backend.
    [[nodiscard]] auto register_windows_system_default_fonts_with_backend(
        FontFamilyRegistry& registry,
        FontLoader& loader,
        const IWindowsFontBackend& backend,
        const SystemFontHint& hint = {},
        const WindowsSystemFontResolveCallbacks& callbacks = {}
    ) -> FontResult<RegisteredSystemFonts>;
} // namespace nandina::text::detail

#endif // NANDINA_EXPERIMENT_TEXT_DETAIL_WINDOWS_FONT_BACKEND_HPP
