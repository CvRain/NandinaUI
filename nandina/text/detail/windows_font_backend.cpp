//
// text/detail/windows_font_backend — Windows DirectWrite runtime font discovery & planner.
//

#include "windows_font_backend.hpp"

#include "../font_loader.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
// clang-format off
    #include <windows.h>
    #include <dwrite.h>
// clang-format on
#endif

namespace nandina::text::detail
{
    namespace
    {
        constexpr std::size_t kMaxFallbackFaces = 6;

        [[nodiscard]] auto ascii_lower(std::string_view input) -> std::string {
            std::string result(input);
            for (char& ch: result) {
                if (ch >= 'A' && ch <= 'Z') {
                    ch = static_cast<char>(ch - 'A' + 'a');
                }
            }
            return result;
        }

        [[nodiscard]] auto trim(std::string_view input) -> std::string_view {
            while (!input.empty() && std::isspace(static_cast<unsigned char>(input.front())) != 0) {
                input.remove_prefix(1);
            }
            while (!input.empty() && std::isspace(static_cast<unsigned char>(input.back())) != 0) {
                input.remove_suffix(1);
            }
            return input;
        }

        [[nodiscard]] auto clean_font_env_value(std::string_view raw)
            -> std::optional<std::string> {
            auto value = trim(raw);
            if (value.size() >= 2
                && ((value.front() == '\'' && value.back() == '\'')
                    || (value.front() == '"' && value.back() == '"')))
            {
                value.remove_prefix(1);
                value.remove_suffix(1);
                value = trim(value);
            }
            if (value.empty()) {
                return std::nullopt;
            }
            return std::string(value);
        }

        struct FaceIdentity {
            std::string normalized_path;
            std::uint32_t face_index = 0;

            auto operator<=>(const FaceIdentity&) const = default;
        };

        [[nodiscard]] auto canonical_key(const std::filesystem::path& path) -> std::string {
            std::error_code ec;
            const auto canonical = std::filesystem::weakly_canonical(path, ec);
            auto text =
                (!ec && !canonical.empty()) ? canonical.string() : path.lexically_normal().string();
#if defined(_WIN32)
            text = ascii_lower(text);
#endif
            return text;
        }

        [[nodiscard]] auto load_face_with_fallback(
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
        };

        [[nodiscard]] auto load_windows_family_variants(
            const IWindowsFontBackend& backend,
            const std::string_view query_family,
            const std::span<const std::pair<int, theme::FontSlant>> variants,
            const std::function<FontResult<
                std::shared_ptr<FreeTypeFontFace>>(const std::filesystem::path&, std::uint32_t)>&
                load_face,
            std::set<FaceIdentity>& seen_identities
        ) -> FamilyLoadResult {
            FamilyLoadResult out {};
            if (query_family.empty() || !backend.has_family(query_family)) {
                return out;
            }

            for (std::size_t idx = 0; idx < variants.size(); ++idx) {
                const auto [req_weight, req_slant] = variants[idx];
                const auto matched = backend.match_face(query_family, req_weight, req_slant);
                if (!matched || matched->file.empty()) {
                    continue;
                }
                // Let FreeType/HarfBuzz synthesize missing bold/italic instead of duplicating the
                // Regular file under a DirectWrite-simulated slot.
                if (idx > 0 && matched->simulated) {
                    continue;
                }
                std::uint32_t actual_index = 0;
                auto face = load_face_with_fallback(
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
                    out.resolved_family =
                        matched->family.empty() ? std::string(query_family) : matched->family;
                }
                const bool fell_back_to_base = matched->face_index != 0 && actual_index == 0;
                out.specs.push_back(
                    FontFaceSpec {
                        .resource = resource::ResourceKey(std::string("font/direct")),
                        .face_index = actual_index,
                        .weight = fell_back_to_base ? 400 : std::clamp(matched->weight, 1, 1000),
                        .slant = fell_back_to_base ? theme::FontSlant::normal : matched->slant,
                        .direct_face = std::move(face),
                    }
                );
            }
            return out;
        }

        void push_unique_family(std::vector<std::string>& list, const std::string_view candidate) {
            const auto trimmed = trim(candidate);
            if (trimmed.empty()) {
                return;
            }
            const auto lower = ascii_lower(trimmed);
            const bool exists = std::ranges::any_of(list, [&](const std::string& item) {
                return ascii_lower(item) == lower;
            });
            if (!exists) {
                list.emplace_back(trimmed);
            }
        }

#if defined(_WIN32)
        [[nodiscard]] auto wide_to_utf8(const std::wstring_view wide) -> std::string {
            if (wide.empty()) {
                return {};
            }
            const int needed = ::WideCharToMultiByte(
                CP_UTF8,
                0,
                wide.data(),
                static_cast<int>(wide.size()),
                nullptr,
                0,
                nullptr,
                nullptr
            );
            if (needed <= 0) {
                return {};
            }
            std::string utf8(static_cast<std::size_t>(needed), '\0');
            const int written = ::WideCharToMultiByte(
                CP_UTF8,
                0,
                wide.data(),
                static_cast<int>(wide.size()),
                utf8.data(),
                needed,
                nullptr,
                nullptr
            );
            if (written <= 0) {
                return {};
            }
            return utf8;
        }

        [[nodiscard]] auto utf8_to_wide(const std::string_view utf8) -> std::wstring {
            if (utf8.empty()) {
                return {};
            }
            const int needed = ::MultiByteToWideChar(
                CP_UTF8,
                0,
                utf8.data(),
                static_cast<int>(utf8.size()),
                nullptr,
                0
            );
            if (needed <= 0) {
                return {};
            }
            std::wstring wide(static_cast<std::size_t>(needed), L'\0');
            const int written = ::MultiByteToWideChar(
                CP_UTF8,
                0,
                utf8.data(),
                static_cast<int>(utf8.size()),
                wide.data(),
                needed
            );
            if (written <= 0) {
                return {};
            }
            return wide;
        }

        [[nodiscard]] auto default_get_env(const std::string_view name)
            -> std::optional<std::string> {
            const auto wide_name = utf8_to_wide(name);
            if (wide_name.empty()) {
                return std::nullopt;
            }
            const DWORD needed = ::GetEnvironmentVariableW(wide_name.c_str(), nullptr, 0);
            if (needed <= 1) {
                return std::nullopt;
            }
            std::wstring value(static_cast<std::size_t>(needed), L'\0');
            const DWORD written =
                ::GetEnvironmentVariableW(wide_name.c_str(), value.data(), needed);
            if (written == 0 || written >= needed) {
                return std::nullopt;
            }
            value.resize(static_cast<std::size_t>(written));
            auto utf8 = wide_to_utf8(value);
            return utf8.empty() ? std::nullopt : std::optional<std::string>(std::move(utf8));
        }

        template<typename T>
        class ComPtr final {
        public:
            ComPtr() = default;
            ~ComPtr() {
                reset();
            }

            ComPtr(const ComPtr&) = delete;
            auto operator=(const ComPtr&) -> ComPtr& = delete;

            [[nodiscard]] auto get() const noexcept -> T* {
                return ptr_;
            }

            [[nodiscard]] auto operator->() const noexcept -> T* {
                return ptr_;
            }

            [[nodiscard]] explicit operator bool() const noexcept {
                return ptr_ != nullptr;
            }

            [[nodiscard]] auto put() noexcept -> T** {
                reset();
                return &ptr_;
            }

            void reset() noexcept {
                if (ptr_ != nullptr) {
                    ptr_->Release();
                    ptr_ = nullptr;
                }
            }

        private:
            T* ptr_ = nullptr;
        };

        // Explicit IIDs avoid relying on MSVC-specific __uuidof or linking -luuid under MinGW.
        constexpr GUID kIidIDWriteFactory {
            0xb859ee5aU,
            0xd838U,
            0x4b5bU,
            {0xa2U, 0xe8U, 0x1aU, 0xdcU, 0x7dU, 0x93U, 0xdbU, 0x48U},
        };
        constexpr GUID kIidIDWriteLocalFontFileLoader {
            0xb2d9f3ecU,
            0xc9feU,
            0x4a11U,
            {0xa2U, 0xecU, 0xd8U, 0x62U, 0x08U, 0xf7U, 0xc0U, 0xa2U},
        };

        using DWriteCreateFactoryFn = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);

        [[nodiscard]] auto slant_to_dwrite(const theme::FontSlant slant) noexcept
            -> DWRITE_FONT_STYLE {
            switch (slant) {
                case theme::FontSlant::italic:
                    return DWRITE_FONT_STYLE_ITALIC;
                case theme::FontSlant::oblique:
                    return DWRITE_FONT_STYLE_OBLIQUE;
                case theme::FontSlant::normal:
                default:
                    return DWRITE_FONT_STYLE_NORMAL;
            }
        }

        [[nodiscard]] auto dwrite_to_slant(const DWRITE_FONT_STYLE style) noexcept
            -> theme::FontSlant {
            switch (style) {
                case DWRITE_FONT_STYLE_ITALIC:
                    return theme::FontSlant::italic;
                case DWRITE_FONT_STYLE_OBLIQUE:
                    return theme::FontSlant::oblique;
                case DWRITE_FONT_STYLE_NORMAL:
                default:
                    return theme::FontSlant::normal;
            }
        }

        class RuntimeWindowsFontBackend final: public IWindowsFontBackend {
        public:
            RuntimeWindowsFontBackend() {
                module_ = ::LoadLibraryW(L"dwrite.dll");
                if (module_ == nullptr) {
                    return;
                }
                const auto create_factory = reinterpret_cast<DWriteCreateFactoryFn>(
                    ::GetProcAddress(module_, "DWriteCreateFactory")
                );
                if (create_factory == nullptr) {
                    return;
                }
                ComPtr<IUnknown> unknown;
                if (FAILED(create_factory(
                        DWRITE_FACTORY_TYPE_SHARED,
                        kIidIDWriteFactory,
                        unknown.put()
                    ))
                    || !unknown)
                {
                    return;
                }
                factory_ = static_cast<IDWriteFactory*>(unknown.get());
                factory_->AddRef();
                if (FAILED(factory_->GetSystemFontCollection(collection_.put(), FALSE))
                    || !collection_)
                {
                    collection_.reset();
                    factory_->Release();
                    factory_ = nullptr;
                }
            }

            ~RuntimeWindowsFontBackend() override {
                collection_.reset();
                if (factory_ != nullptr) {
                    factory_->Release();
                    factory_ = nullptr;
                }
                if (module_ != nullptr) {
                    ::FreeLibrary(module_);
                    module_ = nullptr;
                }
            }

            [[nodiscard]] auto available() const -> bool override {
                return factory_ != nullptr && static_cast<bool>(collection_);
            }

            [[nodiscard]] auto system_ui_family() const -> std::optional<std::string> override {
                NONCLIENTMETRICSW metrics {};
                metrics.cbSize = sizeof(metrics);
                if (::SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)
                    == 0)
                {
                    return std::nullopt;
                }
                const auto* begin = std::cbegin(metrics.lfMessageFont.lfFaceName);
                const auto* end =
                    std::find(begin, std::cend(metrics.lfMessageFont.lfFaceName), L'\0');
                const std::wstring_view face(begin, static_cast<std::size_t>(end - begin));
                auto utf8 = wide_to_utf8(face);
                return clean_font_env_value(utf8);
            }

            [[nodiscard]] auto has_family(const std::string_view family) const -> bool override {
                if (!available()) {
                    return false;
                }
                const auto wide = utf8_to_wide(family);
                if (wide.empty()) {
                    return false;
                }
                UINT32 index = 0;
                BOOL exists = FALSE;
                return SUCCEEDED(collection_->FindFamilyName(wide.c_str(), &index, &exists))
                    && exists == TRUE;
            }

            [[nodiscard]] auto match_face(
                const std::string_view family,
                const int weight,
                const theme::FontSlant slant
            ) const -> std::optional<WindowsFontFaceMatch> override {
                if (!available()) {
                    return std::nullopt;
                }
                const auto wide = utf8_to_wide(family);
                if (wide.empty()) {
                    return std::nullopt;
                }
                UINT32 index = 0;
                BOOL exists = FALSE;
                if (FAILED(collection_->FindFamilyName(wide.c_str(), &index, &exists))
                    || exists != TRUE)
                {
                    return std::nullopt;
                }
                ComPtr<IDWriteFontFamily> font_family;
                if (FAILED(collection_->GetFontFamily(index, font_family.put())) || !font_family) {
                    return std::nullopt;
                }
                ComPtr<IDWriteFont> font;
                const auto clamped_weight =
                    static_cast<DWRITE_FONT_WEIGHT>(std::clamp(weight, 1, 999));
                if (FAILED(font_family->GetFirstMatchingFont(
                        clamped_weight,
                        DWRITE_FONT_STRETCH_NORMAL,
                        slant_to_dwrite(slant),
                        font.put()
                    ))
                    || !font)
                {
                    return std::nullopt;
                }
                ComPtr<IDWriteFontFace> font_face;
                if (FAILED(font->CreateFontFace(font_face.put())) || !font_face) {
                    return std::nullopt;
                }
                UINT32 file_count = 0;
                if (FAILED(font_face->GetFiles(&file_count, nullptr)) || file_count == 0) {
                    return std::nullopt;
                }
                std::vector<IDWriteFontFile*> raw_files(file_count, nullptr);
                if (FAILED(font_face->GetFiles(&file_count, raw_files.data())) || file_count == 0
                    || raw_files[0] == nullptr)
                {
                    for (auto* ptr: raw_files) {
                        if (ptr != nullptr) {
                            ptr->Release();
                        }
                    }
                    return std::nullopt;
                }
                IDWriteFontFile* primary_file = raw_files[0];
                for (std::size_t i = 1; i < raw_files.size(); ++i) {
                    if (raw_files[i] != nullptr) {
                        raw_files[i]->Release();
                    }
                }
                struct FileReleaser {
                    IDWriteFontFile* ptr = nullptr;
                    ~FileReleaser() {
                        if (ptr != nullptr) {
                            ptr->Release();
                        }
                    }
                } file_guard {primary_file};

                ComPtr<IDWriteFontFileLoader> loader;
                if (FAILED(primary_file->GetLoader(loader.put())) || !loader) {
                    return std::nullopt;
                }
                ComPtr<IDWriteLocalFontFileLoader> local_loader;
                if (FAILED(loader->QueryInterface(
                        kIidIDWriteLocalFontFileLoader,
                        reinterpret_cast<void**>(local_loader.put())
                    ))
                    || !local_loader)
                {
                    return std::nullopt;
                }
                const void* ref_key = nullptr;
                UINT32 ref_key_size = 0;
                if (FAILED(primary_file->GetReferenceKey(&ref_key, &ref_key_size))
                    || ref_key == nullptr)
                {
                    return std::nullopt;
                }
                UINT32 path_length = 0;
                if (FAILED(
                        local_loader->GetFilePathLengthFromKey(ref_key, ref_key_size, &path_length)
                    )
                    || path_length == 0)
                {
                    return std::nullopt;
                }
                std::wstring file_path(static_cast<std::size_t>(path_length) + 1U, L'\0');
                if (FAILED(local_loader->GetFilePathFromKey(
                        ref_key,
                        ref_key_size,
                        file_path.data(),
                        path_length + 1U
                    )))
                {
                    return std::nullopt;
                }
                file_path.resize(path_length);

                return WindowsFontFaceMatch {
                    .file = std::filesystem::path(file_path),
                    .face_index = static_cast<std::uint32_t>(font_face->GetIndex()),
                    .family = std::string(family),
                    .weight = static_cast<int>(font->GetWeight()),
                    .slant = dwrite_to_slant(font->GetStyle()),
                    .simulated = font->GetSimulations() != DWRITE_FONT_SIMULATIONS_NONE,
                };
            }

        private:
            HMODULE module_ = nullptr;
            IDWriteFactory* factory_ = nullptr;
            ComPtr<IDWriteFontCollection> collection_;
        };
#else
        [[nodiscard]] auto default_get_env(const std::string_view name)
            -> std::optional<std::string> {
            const std::string key(name);
            const char* value = std::getenv(key.c_str());
            if (value == nullptr || *value == '\0') {
                return std::nullopt;
            }
            return std::string(value);
        }

        class UnavailableWindowsFontBackend final: public IWindowsFontBackend {
        public:
            [[nodiscard]] auto available() const -> bool override {
                return false;
            }

            [[nodiscard]] auto system_ui_family() const -> std::optional<std::string> override {
                return std::nullopt;
            }

            [[nodiscard]] auto has_family(std::string_view) const -> bool override {
                return false;
            }

            [[nodiscard]] auto match_face(std::string_view, int, theme::FontSlant) const
                -> std::optional<WindowsFontFaceMatch> override {
                return std::nullopt;
            }
        };
#endif
    } // namespace

    auto create_runtime_windows_font_backend() -> std::unique_ptr<IWindowsFontBackend> {
#if defined(_WIN32)
        return std::make_unique<RuntimeWindowsFontBackend>();
#else
        return std::make_unique<UnavailableWindowsFontBackend>();
#endif
    }

    auto query_windows_font_env_hint(
        const std::function<std::optional<std::string>(std::string_view)>& get_env
    ) -> SystemFontHint {
        const auto env_reader = get_env ? get_env : default_get_env;
        SystemFontHint hint {};
        if (const auto raw = env_reader("NANDINA_FONT_FAMILY")) {
            if (const auto cleaned = clean_font_env_value(*raw)) {
                hint.ui_raw = *cleaned;
                hint.ui_source = "env";
            }
        }
        if (const auto raw = env_reader("NANDINA_MONO_FONT_FAMILY")) {
            if (const auto cleaned = clean_font_env_value(*raw)) {
                hint.mono_raw = *cleaned;
                hint.mono_source = "env";
            }
        }
        if (hint.ui_source.empty()) {
            hint.ui_source = "directwrite";
        }
        if (hint.mono_source.empty()) {
            hint.mono_source = "directwrite";
        }
        return hint;
    }

    auto register_windows_system_default_fonts_with_backend(
        FontFamilyRegistry& registry,
        FontLoader& loader,
        const IWindowsFontBackend& backend,
        const SystemFontHint& hint,
        const WindowsSystemFontResolveCallbacks& callbacks
    ) -> FontResult<RegisteredSystemFonts> {
        RegisteredSystemFonts summary {};
        if (!backend.available()) {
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
        const auto find_legacy_cjk = callbacks.find_legacy_cjk ? callbacks.find_legacy_cjk : []() {
            return find_system_cjk_font();
        };

        // 1. Ordered candidate list for primary desktop UI family.
        std::vector<std::string> ui_candidates;
        if (hint.ui_raw) {
            if (const auto cleaned = clean_font_env_value(*hint.ui_raw)) {
                push_unique_family(ui_candidates, *cleaned);
            }
        }
        if (const auto desktop_ui = backend.system_ui_family()) {
            push_unique_family(ui_candidates, *desktop_ui);
        }
        constexpr std::array<std::string_view, 4> kDefaultUiFamilies = {
            "Segoe UI",
            "Microsoft YaHei UI",
            "Microsoft YaHei",
            "Arial",
        };
        for (const auto family: kDefaultUiFamilies) {
            push_unique_family(ui_candidates, family);
        }

        constexpr std::array<std::pair<int, theme::FontSlant>, 5> kUiVariants = {{
            {400, theme::FontSlant::normal},
            {500, theme::FontSlant::normal},
            {700, theme::FontSlant::normal},
            {400, theme::FontSlant::italic},
            {700, theme::FontSlant::italic},
        }};

        std::set<FaceIdentity> ui_seen;
        FamilyLoadResult ui_loaded {};
        for (const auto& candidate: ui_candidates) {
            ui_seen.clear();
            ui_loaded =
                load_windows_family_variants(backend, candidate, kUiVariants, load_face, ui_seen);
            if (!ui_loaded.specs.empty()) {
                break;
            }
        }
        if (ui_loaded.specs.empty()) {
            // Primary UI resolution failed: leave registry untouched.
            return summary;
        }

        bool has_cjk = false;
        for (const auto& spec: ui_loaded.specs) {
            if (spec.direct_face && face_covers_cjk(*spec.direct_face, has_glyph)) {
                has_cjk = true;
                break;
            }
        }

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
        const auto append_fallback_family = [&](const std::string_view family_name,
                                                const bool require_cjk) -> bool {
            if (fallback_index >= kMaxFallbackFaces || !backend.has_family(family_name)) {
                return false;
            }
            const auto matched = backend.match_face(family_name, 400, theme::FontSlant::normal);
            if (!matched || matched->file.empty()) {
                return false;
            }
            std::uint32_t actual_index = 0;
            auto face = load_face_with_fallback(
                load_face,
                matched->file,
                matched->face_index,
                ui_seen,
                actual_index
            );
            if (!face) {
                return false;
            }
            const bool covers_cjk = face_covers_cjk(*face, has_glyph);
            if (require_cjk && !covers_cjk) {
                return false;
            }
            if (covers_cjk) {
                has_cjk = true;
            }
            const auto key = resource::ResourceKey(
                "families/system-fallback-" + std::to_string(fallback_index++)
            );
            const bool fell_back_to_base = matched->face_index != 0 && actual_index == 0;
            plan.families.push_back(
                SystemFontFamilyPlan {
                    .family = key,
                    .faces = {FontFaceSpec {
                        .resource = resource::ResourceKey(std::string("font/direct")),
                        .face_index = actual_index,
                        .weight = fell_back_to_base ? 400 : std::clamp(matched->weight, 1, 1000),
                        .slant = fell_back_to_base ? theme::FontSlant::normal : matched->slant,
                        .direct_face = std::move(face),
                    }},
                }
            );
            plan.default_fallbacks.push_back(key);
            return true;
        };

        // 2. Bounded ordered Windows fallback chain:
        //    (a) CJK UI font if primary does not cover representative CJK glyphs;
        //    (b) Segoe UI if primary is a different family (e.g. Microsoft YaHei UI);
        //    (c) Segoe UI Symbol for UI glyphs/arrows.
        if (!has_cjk) {
            constexpr std::array<std::string_view, 5> kCjkFamilies = {
                "Microsoft YaHei UI",
                "Microsoft YaHei",
                "Yu Gothic UI",
                "Malgun Gothic",
                "SimSun",
            };
            for (const auto family: kCjkFamilies) {
                if (append_fallback_family(family, true)) {
                    break;
                }
            }
        }
        if (ascii_lower(ui_loaded.resolved_family) != "segoe ui") {
            (void)append_fallback_family("Segoe UI", false);
        }
        (void)append_fallback_family("Segoe UI Symbol", false);

        // 3. Explicit CJK guarantee via legacy directory scan if DirectWrite had no CJK face.
        if (!has_cjk) {
            if (const auto legacy_cjk = find_legacy_cjk()) {
                std::uint32_t actual_index = 0;
                if (auto face =
                        load_face_with_fallback(load_face, *legacy_cjk, 0, ui_seen, actual_index))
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

        // 4. Keep bundled `families/default-ui` at the tail as guaranteed safety net.
        const auto builtin_key =
            resource::ResourceKey(std::string(builtin_default_font_family_key));
        if (registry.has_family(builtin_key)) {
            plan.default_fallbacks.push_back(builtin_key);
        }

        // 5. Optional monospace family (`families/system-mono`), never blocks UI registration.
        std::vector<std::string> mono_candidates;
        if (hint.mono_raw) {
            if (const auto cleaned = clean_font_env_value(*hint.mono_raw)) {
                push_unique_family(mono_candidates, *cleaned);
            }
        }
        constexpr std::array<std::string_view, 4> kDefaultMonoFamilies = {
            "Cascadia Mono",
            "Cascadia Code",
            "Consolas",
            "Courier New",
        };
        for (const auto family: kDefaultMonoFamilies) {
            push_unique_family(mono_candidates, family);
        }

        constexpr std::array<std::pair<int, theme::FontSlant>, 3> kMonoVariants = {{
            {400, theme::FontSlant::normal},
            {700, theme::FontSlant::normal},
            {400, theme::FontSlant::italic},
        }};

        std::set<FaceIdentity> mono_seen;
        FamilyLoadResult mono_loaded {};
        for (const auto& candidate: mono_candidates) {
            mono_seen.clear();
            mono_loaded = load_windows_family_variants(
                backend,
                candidate,
                kMonoVariants,
                load_face,
                mono_seen
            );
            if (!mono_loaded.specs.empty()) {
                break;
            }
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
} // namespace nandina::text::detail
