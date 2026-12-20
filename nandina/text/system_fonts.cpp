//
// text/system_fonts - cross-platform system font discovery + CJK fallback.
//

#include "system_fonts.hpp"

#include "../resource/backends/directory_backend.hpp"
#if defined(__linux__)
    #include "detail/fontconfig_api.hpp"
#elif defined(_WIN32)
    #include "detail/windows_font_backend.hpp"
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nandina::text
{
    namespace
    {
        // 已知 CJK 字体文件名关键字（按优先级，小写子串匹配）。
        constexpr std::string_view cjk_hints[] = {
            "notosanscjk", // Noto Sans CJK（Linux 常见，.ttc 集合）
            "sourcehansans", // 思源黑体（adobe-source-han-sans）
            "sarasa", // Sarasa Gothic
            "pingfang", // macOS 苹方
            "hiragino", // macOS 冬青黑体
            "msyh", // Windows 微软雅黑
            "simsun", // Windows 宋体
            "meiryo", // Windows メイリオ
            "yugoth", // Windows Yu Gothic
            "wqy", // 文泉驿（Linux）
            "droidsansfallback", // Android
        };

        [[nodiscard]] auto ascii_lower(std::string_view input) -> std::string {
            std::string result(input);
            for (auto& ch: result) {
                if (ch >= 'A' && ch <= 'Z') {
                    ch = static_cast<char>(ch - 'A' + 'a');
                }
            }
            return result;
        }

        [[nodiscard]] auto env_path(const char* name) -> std::optional<std::filesystem::path> {
            const auto* value = std::getenv(name);
            if (value == nullptr || *value == '\0') {
                return std::nullopt;
            }
            return std::filesystem::path(value);
        }

        [[nodiscard]] auto is_font_file(const std::filesystem::path& path) -> bool {
            const auto extension = ascii_lower(path.extension().string());
            return extension == ".ttf" || extension == ".otf" || extension == ".ttc";
        }

        [[nodiscard]] auto media_type_for(const std::filesystem::path& path) -> std::string {
            const auto extension = ascii_lower(path.extension().string());
            if (extension == ".ttc") {
                return "font/collection";
            }
            if (extension == ".otf") {
                return "font/otf";
            }
            return "font/ttf";
        }
    } // namespace

    auto system_font_directories() -> std::vector<std::filesystem::path> {
        std::vector<std::filesystem::path> directories;
#if defined(_WIN32)
        if (const auto windows = env_path("WINDIR")) {
            directories.push_back(*windows / "Fonts");
        }
        else {
            directories.emplace_back("C:\\Windows\\Fonts");
        }
        if (const auto local = env_path("LOCALAPPDATA")) {
            directories.push_back(*local / "Microsoft" / "Windows" / "Fonts");
        }
#elif defined(__APPLE__)
        if (const auto home = env_path("HOME")) {
            directories.push_back(*home / "Library" / "Fonts");
        }
        directories.emplace_back("/Library/Fonts");
        directories.emplace_back("/System/Library/Fonts");
#else
        if (const auto home = env_path("HOME")) {
            directories.push_back(*home / ".local" / "share" / "fonts");
            directories.push_back(*home / ".fonts");
        }
        directories.emplace_back("/usr/local/share/fonts");
        directories.emplace_back("/usr/share/fonts");
#endif
        return directories;
    }

    auto find_cjk_font_in(const std::vector<std::filesystem::path>& directories)
        -> std::optional<std::filesystem::path> {
        std::optional<std::filesystem::path> best;
        std::size_t best_rank = std::size(cjk_hints);
        for (const auto& directory: directories) {
            std::error_code error;
            std::filesystem::recursive_directory_iterator iterator(
                directory,
                std::filesystem::directory_options::skip_permission_denied,
                error
            );
            if (error) {
                continue;
            }
            const std::filesystem::recursive_directory_iterator end;
            while (iterator != end) {
                const auto& entry = *iterator;
                if (entry.is_regular_file(error) && !error && is_font_file(entry.path())) {
                    const auto name = ascii_lower(entry.path().filename().string());
                    for (std::size_t rank = 0; rank < std::size(cjk_hints); ++rank) {
                        if (name.find(cjk_hints[rank]) != std::string::npos && rank < best_rank) {
                            best = entry.path();
                            best_rank = rank;
                            break;
                        }
                    }
                }
                iterator.increment(error);
                if (error) {
                    error.clear();
                }
            }
        }
        return best;
    }

    auto find_system_font_in(
        const std::vector<std::filesystem::path>& directories,
        std::string_view file_hint
    ) -> std::optional<std::filesystem::path> {
        const auto needle = ascii_lower(file_hint);
        if (needle.empty()) {
            return std::nullopt;
        }
        for (const auto& directory: directories) {
            std::error_code error;
            std::filesystem::recursive_directory_iterator iterator(
                directory,
                std::filesystem::directory_options::skip_permission_denied,
                error
            );
            if (error) {
                continue;
            }
            const std::filesystem::recursive_directory_iterator end;
            while (iterator != end) {
                const auto& entry = *iterator;
                if (entry.is_regular_file(error) && !error && is_font_file(entry.path())
                    && ascii_lower(entry.path().filename().string()).find(needle)
                        != std::string::npos)
                {
                    return entry.path();
                }
                iterator.increment(error);
                if (error) {
                    error.clear();
                }
            }
        }
        return std::nullopt;
    }

    auto find_system_cjk_font() -> std::optional<std::filesystem::path> {
        return find_cjk_font_in(system_font_directories());
    }

    auto find_system_font(std::string_view file_hint) -> std::optional<std::filesystem::path> {
        return find_system_font_in(system_font_directories(), file_hint);
    }

    auto
    register_system_cjk_fallback(resource::ResourceManager& resources, FontFamilyRegistry& registry)
        -> FontResult<bool> {
        const auto font_path = find_system_cjk_font();
        if (!font_path) {
            return false;
        }

        const resource::ResourceKey font_key("fonts/system-cjk");
        auto backend = resource::DirectoryBackend::open({
            .name = "system-fonts",
            .root = font_path->parent_path(),
            .resources = {{
                .id = resource::ResourceId::random(),
                .key = font_key,
                .relative_path = font_path->filename(),
                .media_type = media_type_for(*font_path),
            }},
            // System font discovery follows links in user font directories.
            .allow_symlinks = true,
        });
        if (!backend) {
            return std::unexpected(
                FontError {
                    .code = FontErrorCode::resource_failure,
                    .operation = "font.system.cjk",
                    .message = backend.error().message,
                    .cause = backend.error(),
                }
            );
        }
        (void)resources.mount(std::move(*backend), 1000);

        return register_optional_font_fallback(
            registry,
            resources,
            resource::ResourceKey("families/system-cjk"),
            font_key
        );
    }

#if defined(__linux__)
    namespace detail
    {
        namespace
        {
            constexpr std::size_t kMaxFallbackFaces = 6;
            constexpr std::array<char32_t, 3> kCjkProbeCodepoints = {
                U'\u4E2D', // 中
                U'\u95E8', // 门
                U'\u6587', // 文
            };

            struct FaceIdentity {
                std::string normalized_path;
                std::uint32_t face_index = 0;

                auto operator<=>(const FaceIdentity&) const = default;
            };

            [[nodiscard]] auto canonical_key(const std::filesystem::path& path) -> std::string {
                std::error_code ec;
                const auto canonical = std::filesystem::weakly_canonical(path, ec);
                if (!ec && !canonical.empty()) {
                    return canonical.string();
                }
                return path.lexically_normal().string();
            }

            [[nodiscard]] auto load_face_with_variable_fallback(
                const std::function<FontResult<std::shared_ptr<
                    FreeTypeFontFace>>(const std::filesystem::path&, std::uint32_t)>& load_face,
                const std::filesystem::path& file,
                const std::uint32_t requested_index,
                std::set<FaceIdentity>& seen,
                std::uint32_t& actual_index_out
            ) -> std::shared_ptr<FreeTypeFontFace> {
                const auto norm = canonical_key(file);
                if (seen.contains({norm, requested_index})) {
                    return nullptr;
                }
                if (auto loaded = load_face(file, requested_index); loaded && *loaded) {
                    seen.insert({norm, requested_index});
                    actual_index_out = requested_index;
                    return *loaded;
                }
                // Variable-font named instances encode the instance index in the upper 16 bits.
                // If FreeType rejects a non-zero face_index, retry index 0 so synthetic bold/oblique
                // can still provide the style cleanly without failing the family.
                if (requested_index != 0 && !seen.contains({norm, 0})) {
                    if (auto loaded = load_face(file, 0); loaded && *loaded) {
                        seen.insert({norm, 0});
                        actual_index_out = 0;
                        return *loaded;
                    }
                }
                return nullptr;
            }

            [[nodiscard]] auto face_covers_cjk(
                const FreeTypeFontFace& face,
                const std::function<bool(const FreeTypeFontFace&, char32_t)>& has_glyph
            ) -> bool {
                return has_glyph(face, U'\u4E2D') && has_glyph(face, U'\u95E8');
            }

            struct FamilyLoadResult {
                std::vector<FontFaceSpec> specs;
                std::string resolved_family;
                std::set<std::string> primary_files;
            };

            [[nodiscard]] auto load_multi_variant_family(
                const IFontconfigBackend& fontconfig,
                const std::string& query_family,
                const std::span<const std::pair<int, theme::FontSlant>> variants,
                const std::function<FontResult<std::shared_ptr<
                    FreeTypeFontFace>>(const std::filesystem::path&, std::uint32_t)>& load_face,
                std::set<FaceIdentity>& seen_identities
            ) -> FamilyLoadResult {
                FamilyLoadResult out {};
                std::string anchor_family_lower;

                for (std::size_t idx = 0; idx < variants.size(); ++idx) {
                    const auto [req_weight, req_slant] = variants[idx];
                    const auto matched = fontconfig.match({
                        .family = query_family,
                        .weight = req_weight,
                        .slant = req_slant,
                    });
                    if (!matched || !matched->scalable || is_bitmap_font_path(matched->file)) {
                        continue;
                    }
                    const auto matched_family_lower = ascii_lower(matched->family);
                    const auto norm_file = canonical_key(matched->file);
                    if (idx == 0) {
                        anchor_family_lower = matched_family_lower;
                        out.resolved_family = matched->family;
                    }
                    else if (
                        !anchor_family_lower.empty() && !matched_family_lower.empty()
                        && matched_family_lower != anchor_family_lower
                        && !out.primary_files.contains(norm_file)
                    )
                    {
                        // Do not pull an unrelated family into secondary style slots; let
                        // FreeType synthesis handle missing bold/italic for the primary family.
                        continue;
                    }

                    std::uint32_t actual_index = 0;
                    auto face = load_face_with_variable_fallback(
                        load_face,
                        matched->file,
                        matched->face_index,
                        seen_identities,
                        actual_index
                    );
                    if (!face) {
                        continue;
                    }
                    if (out.resolved_family.empty()) {
                        out.resolved_family = matched->family;
                        anchor_family_lower = matched_family_lower;
                    }
                    out.primary_files.insert(norm_file);
                    // When a non-zero variable instance fell back to index 0, mark the face as
                    // Regular/normal so FreeType synthesis knows to synthesize bold/oblique.
                    const bool fell_back_to_base = matched->face_index != 0 && actual_index == 0;
                    out.specs.push_back(
                        FontFaceSpec {
                            .resource = resource::ResourceKey(std::string("font/direct")),
                            .face_index = actual_index,
                            .weight =
                                fell_back_to_base ? 400 : std::clamp(matched->weight, 1, 1000),
                            .slant = fell_back_to_base ? theme::FontSlant::normal : matched->slant,
                            .direct_face = std::move(face),
                        }
                    );
                }
                return out;
            }
        } // namespace

        auto register_system_default_fonts_with_backend(
            FontFamilyRegistry& registry,
            FontLoader& loader,
            const IFontconfigBackend& fontconfig,
            const SystemFontHint& hint,
            const SystemFontResolveCallbacks& callbacks
        ) -> FontResult<RegisteredSystemFonts> {
            RegisteredSystemFonts summary {};
            if (!fontconfig.available()) {
                return summary;
            }

            const auto load_face = callbacks.load_face
                ? callbacks.load_face
                : [&](const std::filesystem::path& path, const std::uint32_t index) {
                      return loader.load_file(path, index);
                  };
            const auto has_glyph = callbacks.has_glyph
                ? callbacks.has_glyph
                : [](const FreeTypeFontFace& face, const char32_t cp) {
                      return face.glyph_index(cp) != 0;
                  };
            const auto find_legacy_cjk = callbacks.find_legacy_cjk
                ? callbacks.find_legacy_cjk
                : []() { return find_system_cjk_font(); };

            // 1. Parse desktop UI font preference (verified against Fontconfig known families).
            std::string ui_query_family = "sans-serif";
            if (hint.ui_raw && !hint.ui_raw->empty()) {
                const auto parsed = hint.ui_is_qt_format
                    ? parse_qt_font_spec(*hint.ui_raw, &fontconfig)
                    : parse_desktop_font_spec(*hint.ui_raw, &fontconfig);
                if (parsed && !parsed->family.empty()) {
                    ui_query_family = parsed->family;
                }
            }

            constexpr std::array<std::pair<int, theme::FontSlant>, 5> kUiVariants = {{
                {400, theme::FontSlant::normal},
                {500, theme::FontSlant::normal},
                {700, theme::FontSlant::normal},
                {400, theme::FontSlant::italic},
                {700, theme::FontSlant::italic},
            }};

            std::set<FaceIdentity> ui_seen;
            auto ui_loaded = load_multi_variant_family(
                fontconfig,
                ui_query_family,
                kUiVariants,
                load_face,
                ui_seen
            );
            if (ui_loaded.specs.empty() && ascii_lower(ui_query_family) != "sans-serif") {
                ui_query_family = "sans-serif";
                ui_loaded = load_multi_variant_family(
                    fontconfig,
                    ui_query_family,
                    kUiVariants,
                    load_face,
                    ui_seen
                );
            }
            if (ui_loaded.specs.empty()) {
                // Primary UI resolution failed: leave registry completely untouched.
                return summary;
            }

            bool has_cjk = false;
            for (const auto& spec: ui_loaded.specs) {
                if (spec.direct_face && face_covers_cjk(*spec.direct_face, has_glyph)) {
                    has_cjk = true;
                    break;
                }
            }

            // 2. Build bounded ordered fallback chain via Fontconfig FcFontSort(trim=true).
            const std::string sort_seed =
                !ui_loaded.resolved_family.empty() ? ui_loaded.resolved_family : ui_query_family;
            const auto sorted =
                fontconfig.sort_fallbacks(sort_seed, kCjkProbeCodepoints, kMaxFallbackFaces * 2);

            SystemFontPlan plan {
                .default_family = resource::ResourceKey(std::string(system_ui_font_family_key)),
            };
            plan.families.push_back(
                SystemFontFamilyPlan {
                    .family = resource::ResourceKey(std::string(system_ui_font_family_key)),
                    .faces = ui_loaded.specs,
                }
            );

            std::size_t fallback_index = 0;
            for (const auto& candidate: sorted) {
                if (fallback_index >= kMaxFallbackFaces) {
                    break;
                }
                if (!candidate.scalable || is_bitmap_font_path(candidate.file)) {
                    continue;
                }
                const auto norm = canonical_key(candidate.file);
                if (ui_loaded.primary_files.contains(norm) && candidate.face_index == 0) {
                    continue;
                }
                std::uint32_t actual_index = 0;
                auto face = load_face_with_variable_fallback(
                    load_face,
                    candidate.file,
                    candidate.face_index,
                    ui_seen,
                    actual_index
                );
                if (!face) {
                    continue;
                }
                if (!has_cjk && face_covers_cjk(*face, has_glyph)) {
                    has_cjk = true;
                }
                const auto key = resource::ResourceKey(
                    "families/system-fallback-" + std::to_string(fallback_index++)
                );
                plan.families.push_back(
                    SystemFontFamilyPlan {
                        .family = key,
                        .faces = {FontFaceSpec {
                            .resource = resource::ResourceKey(std::string("font/direct")),
                            .face_index = actual_index,
                            .weight = std::clamp(candidate.weight, 1, 1000),
                            .slant = candidate.slant,
                            .direct_face = std::move(face),
                        }},
                    }
                );
                plan.default_fallbacks.push_back(key);
            }

            // 3. Explicit CJK guarantee: if neither primary nor Fontconfig fallbacks cover
            //    representative CJK codepoints, append legacy directory-scanned CJK fallback.
            if (!has_cjk) {
                if (const auto legacy_cjk = find_legacy_cjk()) {
                    std::uint32_t actual_index = 0;
                    if (auto face = load_face_with_variable_fallback(
                            load_face,
                            *legacy_cjk,
                            0,
                            ui_seen,
                            actual_index
                        ))
                    {
                        if (face_covers_cjk(*face, has_glyph)) {
                            has_cjk = true;
                        }
                        const resource::ResourceKey cjk_key("families/system-fallback-cjk");
                        plan.families.push_back(
                            SystemFontFamilyPlan {
                                .family = cjk_key,
                                .faces = {FontFaceSpec {
                                    .resource = resource::ResourceKey(std::string("font/direct")),
                                    .face_index = actual_index,
                                    .weight = 400,
                                    .slant = theme::FontSlant::normal,
                                    .direct_face = std::move(face),
                                }},
                            }
                        );
                        plan.default_fallbacks.push_back(cjk_key);
                        ++fallback_index;
                    }
                }
            }

            // 4. Always keep bundled `families/default-ui` at the tail as guaranteed fallback.
            const auto builtin_key =
                resource::ResourceKey(std::string(builtin_default_font_family_key));
            if (registry.has_family(builtin_key)) {
                plan.default_fallbacks.push_back(builtin_key);
            }

            // 5. Optional monospace family (`families/system-mono`), never blocks UI registration.
            std::string mono_query_family = "monospace";
            if (hint.mono_raw && !hint.mono_raw->empty()) {
                const auto parsed = hint.mono_is_qt_format
                    ? parse_qt_font_spec(*hint.mono_raw, &fontconfig)
                    : parse_desktop_font_spec(*hint.mono_raw, &fontconfig);
                if (parsed && !parsed->family.empty()) {
                    mono_query_family = parsed->family;
                }
            }
            constexpr std::array<std::pair<int, theme::FontSlant>, 3> kMonoVariants = {{
                {400, theme::FontSlant::normal},
                {700, theme::FontSlant::normal},
                {400, theme::FontSlant::italic},
            }};
            std::set<FaceIdentity> mono_seen;
            auto mono_loaded = load_multi_variant_family(
                fontconfig,
                mono_query_family,
                kMonoVariants,
                load_face,
                mono_seen
            );
            if (mono_loaded.specs.empty() && ascii_lower(mono_query_family) != "monospace") {
                mono_loaded = load_multi_variant_family(
                    fontconfig,
                    "monospace",
                    kMonoVariants,
                    load_face,
                    mono_seen
                );
            }
            const bool has_mono = !mono_loaded.specs.empty();
            if (has_mono) {
                plan.families.push_back(
                    SystemFontFamilyPlan {
                        .family = resource::ResourceKey(std::string(system_mono_font_family_key)),
                        .faces = std::move(mono_loaded.specs),
                    }
                );
            }

            // 6. Transactional commit (all-or-nothing).
            const std::size_t ui_face_count = ui_loaded.specs.size();
            auto committed = registry.apply_system_font_plan(std::move(plan));
            if (!committed) {
                return std::unexpected(committed.error());
            }

            summary.installed_ui_family = true;
            summary.installed_mono_family = has_mono;
            summary.has_cjk_coverage = has_cjk;
            summary.resolved_ui_family = std::move(ui_loaded.resolved_family);
            summary.resolved_mono_family = std::move(mono_loaded.resolved_family);
            summary.ui_face_count = ui_face_count;
            summary.fallback_face_count = fallback_index;
            return summary;
        }
    } // namespace detail
#endif // __linux__

    auto register_system_default_fonts(
        resource::ResourceManager& /*resources*/,
        FontFamilyRegistry& registry,
        FontLoader& loader,
        const SystemFontHint& hint
    ) -> FontResult<RegisteredSystemFonts> {
#if defined(__linux__)
        const auto fontconfig = detail::create_runtime_fontconfig_backend();
        if (!fontconfig || !fontconfig->available()) {
            return RegisteredSystemFonts {};
        }
        return detail::register_system_default_fonts_with_backend(
            registry,
            loader,
            *fontconfig,
            hint
        );
#elif defined(_WIN32)
        const auto backend = detail::create_runtime_windows_font_backend();
        if (!backend || !backend->available()) {
            return RegisteredSystemFonts {};
        }
        return detail::register_windows_system_default_fonts_with_backend(
            registry,
            loader,
            *backend,
            hint
        );
#else
        (void)registry;
        (void)loader;
        (void)hint;
        return RegisteredSystemFonts {};
#endif
    }

} // namespace nandina::text
