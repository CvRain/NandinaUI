#ifndef NANDINA_EXPERIMENT_TEXT_FONT_FAMILY_HPP
#define NANDINA_EXPERIMENT_TEXT_FONT_FAMILY_HPP

#include "../resource/backends/builtin_backend.hpp"
#include "../theme/font_request.hpp"
#include "font_loader.hpp"

#include <cstdint>
#include <map>
#include <set>
#include <shared_mutex>
#include <span>

namespace nandina::text
{
    inline constexpr std::string_view builtin_default_font_family_key = "families/default-ui";
    inline constexpr std::string_view system_ui_font_family_key = "families/system-ui";
    inline constexpr std::string_view system_mono_font_family_key = "families/system-mono";

    struct FontFaceSpec {
        resource::ResourceKey resource;
        std::uint32_t face_index = 0;
        int weight = 400;
        theme::FontSlant slant = theme::FontSlant::normal;
        /// 直接持有已加载 face（文件导入）；否则走 resource。
        std::shared_ptr<FreeTypeFontFace> direct_face;
    };

    struct ResolvedFontFamily {
        std::vector<FontFaceSpec> specs;
        std::vector<std::shared_ptr<FreeTypeFontFace>> faces;
    };

    struct SystemFontFamilyPlan {
        resource::ResourceKey family;
        std::vector<FontFaceSpec> faces;
    };

    struct SystemFontPlan {
        std::vector<SystemFontFamilyPlan> families;
        resource::ResourceKey default_family;
        std::vector<resource::ResourceKey> default_fallbacks;
    };

    class FontFamilyRegistry {
    public:
        [[nodiscard]] auto
        register_family(resource::ResourceKey family, std::vector<FontFaceSpec> faces)
            -> FontResult<void>;
        /// 用已加载的 face 直接注册一个 family（文件导入；不走资源系统）。
        /// 若 family 已存在则追加该 face——同族可含 regular/bold/italic 等多个变体，
        /// resolve 按 weight/slant 匹配最近的一个。
        [[nodiscard]] auto register_face(
            resource::ResourceKey family,
            std::shared_ptr<FreeTypeFontFace> face,
            int weight = 400,
            theme::FontSlant slant = theme::FontSlant::normal
        ) -> FontResult<void>;
        [[nodiscard]] auto add_alias(resource::ResourceKey alias, resource::ResourceKey family)
            -> FontResult<void>;
        [[nodiscard]] auto
        set_fallbacks(resource::ResourceKey family, std::vector<resource::ResourceKey> fallbacks)
            -> FontResult<void>;
        [[nodiscard]] auto set_default_family(resource::ResourceKey family) -> FontResult<void>;
        [[nodiscard]] auto set_default_fallbacks(std::vector<resource::ResourceKey> families)
            -> FontResult<void>;
        /**
         * Resolve the requested family, its fallbacks, then the default family and default
         * fallbacks. Unknown families and individual face-load failures continue down that chain;
         * resolution fails only when the complete chain provides no usable face.
         */
        [[nodiscard]] auto resolve(const theme::FontRequest& request, FontLoader& loader) const
            -> FontResult<ResolvedFontFamily>;

        /// Atomically apply a batch of declarative font families. Validation (duplicates,
        /// faces, fallback references and default family) happens before any registry
        /// mutation, so a failed batch leaves the registry unchanged.
        [[nodiscard]] auto
        apply_declarations(std::span<const theme::FontFamilyDeclaration> declarations)
            -> FontResult<void>;

        /// Atomically validates and installs a pre-loaded system font plan (families, default
        /// family and default fallback chain). On any validation error, the registry is untouched.
        [[nodiscard]] auto apply_system_font_plan(SystemFontPlan plan) -> FontResult<void>;

        /// Returns true if a family key is registered (excluding aliases).
        [[nodiscard]] auto has_family(const resource::ResourceKey& family) const -> bool;

    private:
        friend class FontPipelineCache;
        [[nodiscard]] auto revision() const -> std::uint64_t;

        struct Family {
            std::vector<FontFaceSpec> faces;
            std::vector<resource::ResourceKey> fallbacks;
        };
        mutable std::shared_mutex mutex_;
        std::uint64_t revision_ = 0;
        std::map<resource::ResourceKey, Family> families_;
        std::map<resource::ResourceKey, resource::ResourceKey> aliases_;
        std::optional<resource::ResourceKey> default_family_;
        std::vector<resource::ResourceKey> default_fallbacks_;
    };

    [[nodiscard]] auto register_builtin_default_font_family(FontFamilyRegistry& registry)
        -> FontResult<void>;
    [[nodiscard]] auto register_optional_font_fallback(
        FontFamilyRegistry& registry,
        resource::ResourceManager& resources,
        resource::ResourceKey family,
        resource::ResourceKey font
    ) -> FontResult<bool>;
    [[nodiscard]] auto apply_font_declarations(
        FontFamilyRegistry& registry,
        std::span<const theme::FontFamilyDeclaration> declarations
    ) -> FontResult<void>;
} // namespace nandina::text
#endif
