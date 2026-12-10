//
// text/detail/fontconfig_api — Linux Fontconfig dlopen thin ABI layer & font spec parser.
//
// Zero compile-time/link-time dependency on libfontconfig: loads `libfontconfig.so.1`
// dynamically at runtime, validates `FcGetVersion()` and required symbols, and exposes a
// small injectable interface for deterministic unit tests without system Fontconfig.
//

#ifndef NANDINA_EXPERIMENT_TEXT_DETAIL_FONTCONFIG_API_HPP
#define NANDINA_EXPERIMENT_TEXT_DETAIL_FONTCONFIG_API_HPP

#if defined(__linux__)

    #include "../../theme/font_request.hpp"
    #include "../system_fonts.hpp"

    #include <cstddef>
    #include <cstdint>
    #include <filesystem>
    #include <functional>
    #include <memory>
    #include <optional>
    #include <span>
    #include <string>
    #include <string_view>
    #include <vector>

namespace nandina::text::detail
{
    struct FontconfigFaceMatch {
        std::filesystem::path file;
        std::uint32_t face_index = 0;
        std::string family;
        int weight = 400;
        theme::FontSlant slant = theme::FontSlant::normal;
        bool scalable = true;
    };

    struct FontconfigMatchQuery {
        std::string family;
        int weight = 400;
        theme::FontSlant slant = theme::FontSlant::normal;
        std::vector<char32_t> required_codepoints;
    };

    /// Runtime Fontconfig abstraction (real `dlopen("libfontconfig.so.1")` or unit-test fake).
    class IFontconfigBackend {
    public:
        virtual ~IFontconfigBackend() = default;

        [[nodiscard]] virtual auto available() const -> bool = 0;
        [[nodiscard]] virtual auto version() const -> int = 0;

        /// Returns true if `family` is a known installed Fontconfig family or standard generic
        /// alias (`sans`, `sans-serif`, `serif`, `monospace`, `system-ui`, etc.).
        [[nodiscard]] virtual auto has_family(std::string_view family) const -> bool = 0;

        /// Resolves the single best match (`FcFontMatch`) for the query.
        [[nodiscard]] virtual auto match(const FontconfigMatchQuery& query) const
            -> std::optional<FontconfigFaceMatch> = 0;

        /// Returns the ordered fallback list (`FcFontSort(..., trim=true)`) seeded with `family`
        /// and optional `required_codepoints`, capped at `max_results`.
        [[nodiscard]] virtual auto sort_fallbacks(
            std::string_view family,
            std::span<const char32_t> required_codepoints,
            std::size_t max_results = 8
        ) const -> std::vector<FontconfigFaceMatch> = 0;
    };

    /// Creates the runtime `dlopen("libfontconfig.so.1")` backend.
    /// Gracefully reports `available() == false` if the library or required symbols are absent.
    [[nodiscard]] auto create_runtime_fontconfig_backend() -> std::unique_ptr<IFontconfigBackend>;

    /// Parsed desktop font preference string.
    /// `weight` / `slant` / `size_pt` are parsed metadata; they do NOT alter default FontRequest
    /// weight or theme typography sizes.
    struct ParsedDesktopFontSpec {
        std::string family;
        std::optional<int> weight;
        std::optional<theme::FontSlant> slant;
        std::optional<float> size_pt;
    };

    /// Parses GNOME/GTK/Pango font descriptions (`'Google Sans Flex Medium 11'`,
    /// `Google Sans Flex, Medium 11`, `'JetBrainsMono Nerd Font  11'`, `'Sans 11'`).
    /// When `fontconfig != nullptr && fontconfig->available()`, verifies candidate family prefixes
    /// from longest to shortest so style tokens like `Medium` are stripped only when they are not
    /// part of an installed family name.
    [[nodiscard]] auto
    parse_desktop_font_spec(std::string_view raw, const IFontconfigBackend* fontconfig = nullptr)
        -> std::optional<ParsedDesktopFontSpec>;

    /// Parses Qt5/Qt6 `QFont::toString()` serialized strings from KDE (`kdeglobals` /
    /// `kreadconfig6`, e.g. `"Google Sans Flex,11,-1,5,500,0,0,0,0,0,0,0,0,0,0,1,Medium"`).
    [[nodiscard]] auto
    parse_qt_font_spec(std::string_view raw, const IFontconfigBackend* fontconfig = nullptr)
        -> std::optional<ParsedDesktopFontSpec>;

    /// Helper: returns true if `path` has a known bitmap-only extension (`.pcf`, `.bdf`, `.pcf.gz`).
    [[nodiscard]] auto is_bitmap_font_path(const std::filesystem::path& path) -> bool;

    /// Helper: converts CSS font weight (1..1000) to Fontconfig weight integer.
    [[nodiscard]] auto css_weight_to_fontconfig(int css_weight) noexcept -> int;

    /// Helper: converts Fontconfig weight integer to CSS font weight (1..1000).
    [[nodiscard]] auto fontconfig_weight_to_css(int fc_weight) noexcept -> int;

    /// Injectable callbacks for deterministic unit testing of system font plan assembly &
    /// transactional registration without touching real OS fonts.
    struct SystemFontResolveCallbacks {
        std::function<FontResult<
            std::shared_ptr<FreeTypeFontFace>>(const std::filesystem::path&, std::uint32_t)>
            load_face;
        std::function<bool(const FreeTypeFontFace&, char32_t)> has_glyph;
        std::function<std::optional<std::filesystem::path>()> find_legacy_cjk;
    };

    /// Testable core of `register_system_default_fonts()` using an injected Fontconfig backend.
    [[nodiscard]] auto register_system_default_fonts_with_backend(
        FontFamilyRegistry& registry,
        FontLoader& loader,
        const IFontconfigBackend& fontconfig,
        const SystemFontHint& hint = {},
        const SystemFontResolveCallbacks& callbacks = {}
    ) -> FontResult<RegisteredSystemFonts>;
} // namespace nandina::text::detail

#endif // __linux__

#endif // NANDINA_EXPERIMENT_TEXT_DETAIL_FONTCONFIG_API_HPP
