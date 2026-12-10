//
// text/detail/fontconfig_api — Linux Fontconfig dlopen thin ABI layer & font spec parser.
//

#include "fontconfig_api.hpp"

#if defined(__linux__)

    #include <algorithm>
    #include <array>
    #include <cctype>
    #include <charconv>
    #include <cmath>
    #include <cstdint>
    #include <dlfcn.h>
    #include <mutex>
    #include <optional>
    #include <string>
    #include <string_view>
    #include <unordered_set>
    #include <utility>
    #include <vector>

    #if __has_include(<fontconfig/fontconfig.h>)
        #include <fontconfig/fontconfig.h>
    #else
extern "C" {
using FcChar8 = unsigned char;
using FcChar32 = std::uint32_t;
using FcBool = int;

constexpr FcBool FcFalse = 0;
constexpr FcBool FcTrue = 1;

struct _FcConfig;
struct _FcPattern;
struct _FcCharSet;
struct _FcObjectSet;

using FcConfig = _FcConfig;
using FcPattern = _FcPattern;
using FcCharSet = _FcCharSet;
using FcObjectSet = _FcObjectSet;

typedef enum _FcResult {
    FcResultMatch,
    FcResultNoMatch,
    FcResultTypeMismatch,
    FcResultNoId,
    FcResultOutOfMemory
} FcResult;

typedef enum _FcMatchKind {
    FcMatchPattern,
    FcMatchFont,
    FcMatchScan,
    FcMatchKindEnd,
    FcMatchKindBegin = FcMatchPattern
} FcMatchKind;

typedef struct _FcFontSet {
    int nfont;
    int sfont;
    FcPattern** fonts;
} FcFontSet;

constexpr const char* FC_FAMILY = "family";
constexpr const char* FC_FILE = "file";
constexpr const char* FC_INDEX = "index";
constexpr const char* FC_WEIGHT = "weight";
constexpr const char* FC_SLANT = "slant";
constexpr const char* FC_SCALABLE = "scalable";
constexpr const char* FC_CHARSET = "charset";

constexpr int FC_WEIGHT_THIN = 0;
constexpr int FC_WEIGHT_EXTRALIGHT = 40;
constexpr int FC_WEIGHT_LIGHT = 50;
constexpr int FC_WEIGHT_REGULAR = 80;
constexpr int FC_WEIGHT_MEDIUM = 100;
constexpr int FC_WEIGHT_SEMIBOLD = 180;
constexpr int FC_WEIGHT_BOLD = 200;
constexpr int FC_WEIGHT_EXTRABOLD = 205;
constexpr int FC_WEIGHT_BLACK = 210;

constexpr int FC_SLANT_ROMAN = 0;
constexpr int FC_SLANT_ITALIC = 100;
constexpr int FC_SLANT_OBLIQUE = 110;
}
    #endif

namespace nandina::text::detail
{
    namespace
    {
        constexpr int kMinFontconfigVersion = 21000; // Fontconfig 2.10.0

        struct FontconfigSymbols {
            void* handle = nullptr;
            bool valid = false;
            int version = 0;

            int (*FcGetVersion)() = nullptr;
            FcConfig* (*FcInitLoadConfigAndFonts)() = nullptr;
            void (*FcConfigDestroy)(FcConfig*) = nullptr;
            FcPattern* (*FcPatternCreate)() = nullptr;
            void (*FcPatternDestroy)(FcPattern*) = nullptr;
            FcBool (*FcPatternAddString)(FcPattern*, const char*, const FcChar8*) = nullptr;
            FcBool (*FcPatternAddInteger)(FcPattern*, const char*, int) = nullptr;
            FcBool (*FcPatternAddBool)(FcPattern*, const char*, FcBool) = nullptr;
            FcBool (*FcPatternAddCharSet)(FcPattern*, const char*, const FcCharSet*) = nullptr;
            FcResult (*FcPatternGetString)(const FcPattern*, const char*, int, FcChar8**) = nullptr;
            FcResult (*FcPatternGetInteger)(const FcPattern*, const char*, int, int*) = nullptr;
            FcResult (*FcPatternGetBool)(const FcPattern*, const char*, int, FcBool*) = nullptr;
            FcResult (*FcPatternGetCharSet)(const FcPattern*, const char*, int, FcCharSet**) =
                nullptr;
            FcBool (*FcConfigSubstitute)(FcConfig*, FcPattern*, FcMatchKind) = nullptr;
            void (*FcDefaultSubstitute)(FcPattern*) = nullptr;
            FcPattern* (*FcFontMatch)(FcConfig*, FcPattern*, FcResult*) = nullptr;
            FcFontSet* (*FcFontSort)(FcConfig*, FcPattern*, FcBool, FcCharSet**, FcResult*) =
                nullptr;
            FcFontSet* (*FcFontList)(FcConfig*, FcPattern*, FcObjectSet*) = nullptr;
            void (*FcFontSetDestroy)(FcFontSet*) = nullptr;
            FcObjectSet* (*FcObjectSetCreate)() = nullptr;
            FcBool (*FcObjectSetAdd)(FcObjectSet*, const char*) = nullptr;
            void (*FcObjectSetDestroy)(FcObjectSet*) = nullptr;
            FcCharSet* (*FcCharSetCreate)() = nullptr;
            FcBool (*FcCharSetAddChar)(FcCharSet*, FcChar32) = nullptr;
            FcBool (*FcCharSetHasChar)(const FcCharSet*, FcChar32) = nullptr;
            void (*FcCharSetDestroy)(FcCharSet*) = nullptr;
        };

        template<typename Fn>
        [[nodiscard]] auto load_symbol(void* handle, const char* name, Fn& target) noexcept
            -> bool {
            void* symbol = ::dlsym(handle, name);
            if (symbol == nullptr) {
                return false;
            }
            target = reinterpret_cast<Fn>(symbol);
            return true;
        }

        [[nodiscard]] auto load_fontconfig_symbols() -> const FontconfigSymbols& {
            static const FontconfigSymbols symbols = [] {
                FontconfigSymbols api {};
                // Keep the shared object open for process lifetime (never dlclose libfontconfig,
                // because Fontconfig maintains process-global state shared with SDL/GTK/Mesa).
                api.handle = ::dlopen("libfontconfig.so.1", RTLD_LAZY | RTLD_LOCAL);
                if (api.handle == nullptr) {
                    return api;
                }
                const bool loaded = load_symbol(api.handle, "FcGetVersion", api.FcGetVersion)
                    && load_symbol(api.handle,
                                   "FcInitLoadConfigAndFonts",
                                   api.FcInitLoadConfigAndFonts)
                    && load_symbol(api.handle, "FcConfigDestroy", api.FcConfigDestroy)
                    && load_symbol(api.handle, "FcPatternCreate", api.FcPatternCreate)
                    && load_symbol(api.handle, "FcPatternDestroy", api.FcPatternDestroy)
                    && load_symbol(api.handle, "FcPatternAddString", api.FcPatternAddString)
                    && load_symbol(api.handle, "FcPatternAddInteger", api.FcPatternAddInteger)
                    && load_symbol(api.handle, "FcPatternAddBool", api.FcPatternAddBool)
                    && load_symbol(api.handle, "FcPatternAddCharSet", api.FcPatternAddCharSet)
                    && load_symbol(api.handle, "FcPatternGetString", api.FcPatternGetString)
                    && load_symbol(api.handle, "FcPatternGetInteger", api.FcPatternGetInteger)
                    && load_symbol(api.handle, "FcPatternGetBool", api.FcPatternGetBool)
                    && load_symbol(api.handle, "FcPatternGetCharSet", api.FcPatternGetCharSet)
                    && load_symbol(api.handle, "FcConfigSubstitute", api.FcConfigSubstitute)
                    && load_symbol(api.handle, "FcDefaultSubstitute", api.FcDefaultSubstitute)
                    && load_symbol(api.handle, "FcFontMatch", api.FcFontMatch)
                    && load_symbol(api.handle, "FcFontSort", api.FcFontSort)
                    && load_symbol(api.handle, "FcFontList", api.FcFontList)
                    && load_symbol(api.handle, "FcFontSetDestroy", api.FcFontSetDestroy)
                    && load_symbol(api.handle, "FcObjectSetCreate", api.FcObjectSetCreate)
                    && load_symbol(api.handle, "FcObjectSetAdd", api.FcObjectSetAdd)
                    && load_symbol(api.handle, "FcObjectSetDestroy", api.FcObjectSetDestroy)
                    && load_symbol(api.handle, "FcCharSetCreate", api.FcCharSetCreate)
                    && load_symbol(api.handle, "FcCharSetAddChar", api.FcCharSetAddChar)
                    && load_symbol(api.handle, "FcCharSetHasChar", api.FcCharSetHasChar)
                    && load_symbol(api.handle, "FcCharSetDestroy", api.FcCharSetDestroy);
                if (!loaded) {
                    return api;
                }
                api.version = api.FcGetVersion();
                if (api.version < kMinFontconfigVersion) {
                    return api;
                }
                api.valid = true;
                return api;
            }();
            return symbols;
        }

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

        [[nodiscard]] auto strip_matching_quotes(std::string_view input) -> std::string_view {
            input = trim(input);
            if (input.size() >= 2
                && ((input.front() == '\'' && input.back() == '\'')
                    || (input.front() == '"' && input.back() == '"')))
            {
                input.remove_prefix(1);
                input.remove_suffix(1);
                input = trim(input);
            }
            return input;
        }

        [[nodiscard]] auto collapse_spaces(std::string_view input) -> std::string {
            std::string out;
            out.reserve(input.size());
            bool prev_space = true;
            for (const char ch: input) {
                if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
                    if (!prev_space) {
                        out.push_back(' ');
                        prev_space = true;
                    }
                }
                else {
                    out.push_back(ch);
                    prev_space = false;
                }
            }
            if (!out.empty() && out.back() == ' ') {
                out.pop_back();
            }
            return out;
        }

        [[nodiscard]] auto is_generic_family_alias(std::string_view lower_family) -> bool {
            constexpr std::array<std::string_view, 9> kAliases = {
                "sans",
                "sans-serif",
                "serif",
                "monospace",
                "mono",
                "system-ui",
                "ui-sans-serif",
                "ui-serif",
                "ui-monospace",
            };
            return std::ranges::find(kAliases, lower_family) != kAliases.end();
        }

        [[nodiscard]] auto slant_to_fontconfig(const theme::FontSlant slant) noexcept -> int {
            switch (slant) {
                case theme::FontSlant::normal:
                    return FC_SLANT_ROMAN;
                case theme::FontSlant::italic:
                    return FC_SLANT_ITALIC;
                case theme::FontSlant::oblique:
                    return FC_SLANT_OBLIQUE;
            }
            return FC_SLANT_ROMAN;
        }

        [[nodiscard]] auto fontconfig_to_slant(const int fc_slant) noexcept -> theme::FontSlant {
            if (fc_slant >= FC_SLANT_OBLIQUE) {
                return theme::FontSlant::oblique;
            }
            if (fc_slant >= FC_SLANT_ITALIC) {
                return theme::FontSlant::italic;
            }
            return theme::FontSlant::normal;
        }

        [[nodiscard]] auto extract_face_match(const FontconfigSymbols& api, FcPattern* pattern)
            -> std::optional<FontconfigFaceMatch> {
            if (pattern == nullptr) {
                return std::nullopt;
            }
            FcChar8* file_ptr = nullptr;
            if (api.FcPatternGetString(pattern, FC_FILE, 0, &file_ptr) != FcResultMatch
                || file_ptr == nullptr || *file_ptr == '\0')
            {
                return std::nullopt;
            }
            FontconfigFaceMatch match {};
            match.file = std::filesystem::path(reinterpret_cast<const char*>(file_ptr));

            int index = 0;
            if (api.FcPatternGetInteger(pattern, FC_INDEX, 0, &index) == FcResultMatch
                && index >= 0)
            {
                match.face_index = static_cast<std::uint32_t>(index);
            }

            FcChar8* family_ptr = nullptr;
            if (api.FcPatternGetString(pattern, FC_FAMILY, 0, &family_ptr) == FcResultMatch
                && family_ptr != nullptr)
            {
                match.family = reinterpret_cast<const char*>(family_ptr);
            }

            int fc_weight = FC_WEIGHT_REGULAR;
            if (api.FcPatternGetInteger(pattern, FC_WEIGHT, 0, &fc_weight) == FcResultMatch) {
                match.weight = fontconfig_weight_to_css(fc_weight);
            }

            int fc_slant = FC_SLANT_ROMAN;
            if (api.FcPatternGetInteger(pattern, FC_SLANT, 0, &fc_slant) == FcResultMatch) {
                match.slant = fontconfig_to_slant(fc_slant);
            }

            FcBool scalable = FcTrue;
            if (api.FcPatternGetBool(pattern, FC_SCALABLE, 0, &scalable) == FcResultMatch) {
                match.scalable = scalable != FcFalse;
            }
            if (is_bitmap_font_path(match.file)) {
                match.scalable = false;
            }
            return match;
        }

        class RuntimeFontconfigBackend final: public IFontconfigBackend {
        public:
            RuntimeFontconfigBackend(): api_(load_fontconfig_symbols()) {
                if (!api_.valid) {
                    return;
                }
                config_ = api_.FcInitLoadConfigAndFonts();
                if (config_ == nullptr) {
                    return;
                }
                populate_known_families();
                ready_ = true;
            }

            ~RuntimeFontconfigBackend() override {
                if (config_ != nullptr && api_.FcConfigDestroy != nullptr) {
                    api_.FcConfigDestroy(config_);
                    config_ = nullptr;
                }
            }

            RuntimeFontconfigBackend(const RuntimeFontconfigBackend&) = delete;
            auto operator=(const RuntimeFontconfigBackend&) -> RuntimeFontconfigBackend& = delete;

            [[nodiscard]] auto available() const -> bool override {
                return ready_;
            }

            [[nodiscard]] auto version() const -> int override {
                return ready_ ? api_.version : 0;
            }

            [[nodiscard]] auto has_family(const std::string_view family) const -> bool override {
                if (!ready_) {
                    return false;
                }
                const auto lower = ascii_lower(collapse_spaces(family));
                if (lower.empty()) {
                    return false;
                }
                if (is_generic_family_alias(lower)) {
                    return true;
                }
                return known_families_.contains(lower);
            }

            [[nodiscard]] auto match(const FontconfigMatchQuery& query) const
                -> std::optional<FontconfigFaceMatch> override {
                if (!ready_) {
                    return std::nullopt;
                }
                std::lock_guard lock(mutex_);
                FcPattern* pattern = api_.FcPatternCreate();
                if (pattern == nullptr) {
                    return std::nullopt;
                }
                if (!query.family.empty()) {
                    (void)api_.FcPatternAddString(
                        pattern,
                        FC_FAMILY,
                        reinterpret_cast<const FcChar8*>(query.family.c_str())
                    );
                }
                (void)api_.FcPatternAddInteger(
                    pattern,
                    FC_WEIGHT,
                    css_weight_to_fontconfig(query.weight)
                );
                (void)api_.FcPatternAddInteger(pattern, FC_SLANT, slant_to_fontconfig(query.slant));
                (void)api_.FcPatternAddBool(pattern, FC_SCALABLE, FcTrue);

                FcCharSet* charset = nullptr;
                if (!query.required_codepoints.empty()) {
                    charset = api_.FcCharSetCreate();
                    if (charset != nullptr) {
                        for (const char32_t cp: query.required_codepoints) {
                            (void)api_.FcCharSetAddChar(charset, static_cast<FcChar32>(cp));
                        }
                        (void)api_.FcPatternAddCharSet(pattern, FC_CHARSET, charset);
                    }
                }

                (void)api_.FcConfigSubstitute(config_, pattern, FcMatchPattern);
                api_.FcDefaultSubstitute(pattern);

                FcResult result = FcResultNoMatch;
                FcPattern* matched = api_.FcFontMatch(config_, pattern, &result);
                if (charset != nullptr) {
                    api_.FcCharSetDestroy(charset);
                }
                api_.FcPatternDestroy(pattern);

                if (matched == nullptr || result != FcResultMatch) {
                    if (matched != nullptr) {
                        api_.FcPatternDestroy(matched);
                    }
                    return std::nullopt;
                }
                auto extracted = extract_face_match(api_, matched);
                api_.FcPatternDestroy(matched);
                return extracted;
            }

            [[nodiscard]] auto sort_fallbacks(
                const std::string_view family,
                const std::span<const char32_t> required_codepoints,
                const std::size_t max_results
            ) const -> std::vector<FontconfigFaceMatch> override {
                std::vector<FontconfigFaceMatch> results;
                if (!ready_ || max_results == 0) {
                    return results;
                }
                std::lock_guard lock(mutex_);

                FcPattern* pattern = api_.FcPatternCreate();
                if (pattern == nullptr) {
                    return results;
                }
                const std::string family_str =
                    family.empty() ? std::string("sans-serif") : std::string(family);
                (void)api_.FcPatternAddString(
                    pattern,
                    FC_FAMILY,
                    reinterpret_cast<const FcChar8*>(family_str.c_str())
                );
                (void)api_.FcPatternAddInteger(pattern, FC_WEIGHT, FC_WEIGHT_REGULAR);
                (void)api_.FcPatternAddInteger(pattern, FC_SLANT, FC_SLANT_ROMAN);
                (void)api_.FcPatternAddBool(pattern, FC_SCALABLE, FcTrue);

                (void)api_.FcConfigSubstitute(config_, pattern, FcMatchPattern);
                api_.FcDefaultSubstitute(pattern);

                FcResult result = FcResultNoMatch;
                FcFontSet* sorted = api_.FcFontSort(config_, pattern, FcTrue, nullptr, &result);
                api_.FcPatternDestroy(pattern);

                if (sorted == nullptr) {
                    return results;
                }

                bool covers_required = required_codepoints.empty();
                for (int i = 0; i < sorted->nfont && results.size() < max_results; ++i) {
                    FcPattern* candidate = sorted->fonts[i];
                    auto extracted = extract_face_match(api_, candidate);
                    if (!extracted || !extracted->scalable) {
                        continue;
                    }
                    if (!covers_required) {
                        FcCharSet* cs = nullptr;
                        if (api_.FcPatternGetCharSet(candidate, FC_CHARSET, 0, &cs) == FcResultMatch
                            && cs != nullptr)
                        {
                            bool all_present = true;
                            for (const char32_t cp: required_codepoints) {
                                if (api_.FcCharSetHasChar(cs, static_cast<FcChar32>(cp)) == FcFalse)
                                {
                                    all_present = false;
                                    break;
                                }
                            }
                            if (all_present) {
                                covers_required = true;
                            }
                        }
                    }
                    results.push_back(std::move(*extracted));
                }
                api_.FcFontSetDestroy(sorted);

                // If the trimmed sort list didn't cover the requested CJK/script codepoints
                // (e.g. English-locale desktop), issue one targeted charset match so Fontconfig's
                // preferred CJK face is still included.
                if (!covers_required && !required_codepoints.empty()) {
                    FcPattern* cjk_pattern = api_.FcPatternCreate();
                    FcCharSet* cjk_cs = api_.FcCharSetCreate();
                    if (cjk_pattern != nullptr && cjk_cs != nullptr) {
                        (void)api_.FcPatternAddString(
                            cjk_pattern,
                            FC_FAMILY,
                            reinterpret_cast<const FcChar8*>("sans-serif")
                        );
                        (void)api_.FcPatternAddInteger(cjk_pattern, FC_WEIGHT, FC_WEIGHT_REGULAR);
                        (void)api_.FcPatternAddInteger(cjk_pattern, FC_SLANT, FC_SLANT_ROMAN);
                        (void)api_.FcPatternAddBool(cjk_pattern, FC_SCALABLE, FcTrue);
                        for (const char32_t cp: required_codepoints) {
                            (void)api_.FcCharSetAddChar(cjk_cs, static_cast<FcChar32>(cp));
                        }
                        (void)api_.FcPatternAddCharSet(cjk_pattern, FC_CHARSET, cjk_cs);
                        (void)api_.FcConfigSubstitute(config_, cjk_pattern, FcMatchPattern);
                        api_.FcDefaultSubstitute(cjk_pattern);
                        FcResult cjk_result = FcResultNoMatch;
                        FcPattern* cjk_match = api_.FcFontMatch(config_, cjk_pattern, &cjk_result);
                        if (cjk_match != nullptr && cjk_result == FcResultMatch) {
                            if (auto extracted = extract_face_match(api_, cjk_match);
                                extracted && extracted->scalable)
                            {
                                if (results.size() >= max_results && !results.empty()) {
                                    results.back() = std::move(*extracted);
                                }
                                else {
                                    results.push_back(std::move(*extracted));
                                }
                            }
                        }
                        if (cjk_match != nullptr) {
                            api_.FcPatternDestroy(cjk_match);
                        }
                    }
                    if (cjk_cs != nullptr) {
                        api_.FcCharSetDestroy(cjk_cs);
                    }
                    if (cjk_pattern != nullptr) {
                        api_.FcPatternDestroy(cjk_pattern);
                    }
                }
                return results;
            }

        private:
            void populate_known_families() {
                FcPattern* empty = api_.FcPatternCreate();
                FcObjectSet* objects = api_.FcObjectSetCreate();
                if (empty == nullptr || objects == nullptr) {
                    if (empty != nullptr) {
                        api_.FcPatternDestroy(empty);
                    }
                    if (objects != nullptr) {
                        api_.FcObjectSetDestroy(objects);
                    }
                    return;
                }
                (void)api_.FcObjectSetAdd(objects, FC_FAMILY);
                FcFontSet* list = api_.FcFontList(config_, empty, objects);
                api_.FcObjectSetDestroy(objects);
                api_.FcPatternDestroy(empty);
                if (list == nullptr) {
                    return;
                }
                for (int i = 0; i < list->nfont; ++i) {
                    FcPattern* pat = list->fonts[i];
                    for (int id = 0;; ++id) {
                        FcChar8* value = nullptr;
                        if (api_.FcPatternGetString(pat, FC_FAMILY, id, &value) != FcResultMatch
                            || value == nullptr)
                        {
                            break;
                        }
                        auto normalized = ascii_lower(
                            collapse_spaces(std::string_view(reinterpret_cast<const char*>(value)))
                        );
                        if (!normalized.empty()) {
                            known_families_.insert(std::move(normalized));
                        }
                    }
                }
                api_.FcFontSetDestroy(list);
            }

            const FontconfigSymbols& api_;
            FcConfig* config_ = nullptr;
            bool ready_ = false;
            std::unordered_set<std::string> known_families_;
            mutable std::mutex mutex_;
        };

        [[nodiscard]] auto parse_positive_float(std::string_view token) -> std::optional<float> {
            token = trim(token);
            if (token.empty()) {
                return std::nullopt;
            }
            if (token.size() > 2) {
                const auto suffix = ascii_lower(token.substr(token.size() - 2));
                if (suffix == "pt" || suffix == "px") {
                    token.remove_suffix(2);
                }
            }
            if (token.empty()) {
                return std::nullopt;
            }
            // Reject tokens that aren't purely decimal numbers (e.g., "100abc").
            bool saw_digit = false;
            bool saw_dot = false;
            for (const char ch: token) {
                if (ch >= '0' && ch <= '9') {
                    saw_digit = true;
                }
                else if (ch == '.' && !saw_dot) {
                    saw_dot = true;
                }
                else {
                    return std::nullopt;
                }
            }
            if (!saw_digit) {
                return std::nullopt;
            }
            float value = 0.0F;
            const auto [ptr, ec] =
                std::from_chars(token.data(), token.data() + token.size(), value);
            if (ec != std::errc {} || ptr != token.data() + token.size() || !std::isfinite(value)
                || value <= 0.0F)
            {
                return std::nullopt;
            }
            return value;
        }

        struct StyleTokenMeaning {
            std::optional<int> weight;
            std::optional<theme::FontSlant> slant;
            bool is_style_modifier = false;
        };

        [[nodiscard]] auto classify_style_token(std::string_view raw_token) -> StyleTokenMeaning {
            const auto token = ascii_lower(raw_token);
            // Weight tokens (Pango / CSS / common desktop names).
            if (token == "thin" || token == "hairline") {
                return {.weight = 100, .is_style_modifier = true};
            }
            if (token == "extralight" || token == "extra-light" || token == "ultralight"
                || token == "ultra-light")
            {
                return {.weight = 200, .is_style_modifier = true};
            }
            if (token == "light") {
                return {.weight = 300, .is_style_modifier = true};
            }
            if (token == "semilight" || token == "semi-light" || token == "demilight"
                || token == "demi-light" || token == "book")
            {
                return {.weight = 350, .is_style_modifier = true};
            }
            if (token == "regular" || token == "normal" || token == "roman") {
                return {.weight = 400, .is_style_modifier = true};
            }
            if (token == "medium") {
                return {.weight = 500, .is_style_modifier = true};
            }
            if (token == "semibold" || token == "semi-bold" || token == "demibold"
                || token == "demi-bold")
            {
                return {.weight = 600, .is_style_modifier = true};
            }
            if (token == "bold") {
                return {.weight = 700, .is_style_modifier = true};
            }
            if (token == "extrabold" || token == "extra-bold" || token == "ultrabold"
                || token == "ultra-bold")
            {
                return {.weight = 800, .is_style_modifier = true};
            }
            if (token == "black" || token == "heavy" || token == "extrablack"
                || token == "extra-black" || token == "ultrablack" || token == "ultra-black")
            {
                return {.weight = 900, .is_style_modifier = true};
            }
            // Slant tokens.
            if (token == "italic") {
                return {.slant = theme::FontSlant::italic, .is_style_modifier = true};
            }
            if (token == "oblique" || token == "slanted") {
                return {.slant = theme::FontSlant::oblique, .is_style_modifier = true};
            }
            // Stretch / variant tokens (recognized as non-family modifiers).
            if (token == "condensed" || token == "semi-condensed" || token == "semicondensed"
                || token == "extra-condensed" || token == "extracondensed"
                || token == "ultra-condensed" || token == "ultracondensed" || token == "expanded"
                || token == "semi-expanded" || token == "semiexpanded" || token == "extra-expanded"
                || token == "extraexpanded" || token == "ultra-expanded" || token == "ultraexpanded"
                || token == "narrow" || token == "small-caps")
            {
                return {.is_style_modifier = true};
            }
            return {};
        }

        [[nodiscard]] auto classify_two_word_style(std::string_view first, std::string_view second)
            -> StyleTokenMeaning {
            const auto combined = ascii_lower(first) + "-" + ascii_lower(second);
            return classify_style_token(combined);
        }

        [[nodiscard]] auto split_tokens(std::string_view input) -> std::vector<std::string> {
            std::vector<std::string> tokens;
            std::size_t pos = 0;
            while (pos < input.size()) {
                while (pos < input.size()
                       && std::isspace(static_cast<unsigned char>(input[pos])) != 0)
                {
                    ++pos;
                }
                if (pos >= input.size()) {
                    break;
                }
                const std::size_t start = pos;
                while (pos < input.size()
                       && std::isspace(static_cast<unsigned char>(input[pos])) == 0)
                {
                    ++pos;
                }
                tokens.emplace_back(input.substr(start, pos - start));
            }
            return tokens;
        }

        [[nodiscard]] auto join_tokens(const std::span<const std::string> tokens) -> std::string {
            std::string result;
            for (std::size_t i = 0; i < tokens.size(); ++i) {
                if (i > 0) {
                    result.push_back(' ');
                }
                result += tokens[i];
            }
            return result;
        }

        void apply_style_tokens(
            const std::span<const std::string> tokens,
            std::optional<int>& weight,
            std::optional<theme::FontSlant>& slant
        ) {
            std::size_t i = 0;
            while (i < tokens.size()) {
                if (i + 1 < tokens.size()) {
                    const auto pair_meaning = classify_two_word_style(tokens[i], tokens[i + 1]);
                    if (pair_meaning.is_style_modifier) {
                        if (pair_meaning.weight) {
                            weight = pair_meaning.weight;
                        }
                        if (pair_meaning.slant) {
                            slant = pair_meaning.slant;
                        }
                        i += 2;
                        continue;
                    }
                }
                const auto single = classify_style_token(tokens[i]);
                if (single.weight) {
                    weight = single.weight;
                }
                if (single.slant) {
                    slant = single.slant;
                }
                ++i;
            }
        }

        [[nodiscard]] auto unescape_kde_value(std::string_view input) -> std::string {
            std::string out;
            out.reserve(input.size());
            for (std::size_t i = 0; i < input.size(); ++i) {
                if (input[i] == '\\' && i + 1 < input.size()) {
                    const char next = input[i + 1];
                    if (next == 's') {
                        out.push_back(' ');
                        ++i;
                        continue;
                    }
                    if (next == 't') {
                        out.push_back('\t');
                        ++i;
                        continue;
                    }
                    if (next == '\\' || next == ',') {
                        out.push_back(next);
                        ++i;
                        continue;
                    }
                }
                out.push_back(input[i]);
            }
            return out;
        }

        [[nodiscard]] auto parse_int_strict(std::string_view input) -> std::optional<int> {
            input = trim(input);
            if (input.empty()) {
                return std::nullopt;
            }
            int value = 0;
            const auto [ptr, ec] =
                std::from_chars(input.data(), input.data() + input.size(), value);
            if (ec != std::errc {} || ptr != input.data() + input.size()) {
                return std::nullopt;
            }
            return value;
        }

        [[nodiscard]] auto qt_weight_to_css(const int raw_weight) -> std::optional<int> {
            if (raw_weight < 0) {
                return std::nullopt;
            }
            // Qt 5 uses QFont::Thin == 0; it is a valid weight, not a missing value.
            if (raw_weight == 0) {
                return 100;
            }
            // Qt 6 serializes CSS OpenType weights directly (100..900).
            if (raw_weight >= 100 && raw_weight <= 1000) {
                return raw_weight;
            }
            // Qt 5 used QFont::Weight in 0..99 (Thin=0, Light=25, Normal=50, Medium=57,
            // DemiBold=63, Bold=75, ExtraBold=81, Black=87).
            if (raw_weight <= 12) {
                return 100;
            }
            if (raw_weight <= 20) {
                return 200;
            }
            if (raw_weight <= 37) {
                return 300;
            }
            if (raw_weight <= 53) {
                return 400;
            }
            if (raw_weight <= 60) {
                return 500;
            }
            if (raw_weight <= 69) {
                return 600;
            }
            if (raw_weight <= 78) {
                return 700;
            }
            if (raw_weight <= 84) {
                return 800;
            }
            return 900;
        }

        [[nodiscard]] auto looks_like_qt_font_string(std::string_view text) -> bool {
            const auto first_comma = text.find(',');
            if (first_comma == std::string_view::npos) {
                return false;
            }
            const auto second_comma = text.find(',', first_comma + 1);
            if (second_comma == std::string_view::npos) {
                return false;
            }
            const auto second_field =
                trim(text.substr(first_comma + 1, second_comma - first_comma - 1));
            return parse_positive_float(second_field).has_value()
                || parse_int_strict(second_field) == -1;
        }
    } // namespace

    auto is_bitmap_font_path(const std::filesystem::path& path) -> bool {
        const auto name = ascii_lower(path.filename().string());
        return name.ends_with(".pcf") || name.ends_with(".pcf.gz") || name.ends_with(".bdf")
            || name.ends_with(".bdf.gz") || name.ends_with(".snf") || name.ends_with(".fnt");
    }

    auto css_weight_to_fontconfig(const int css_weight) noexcept -> int {
        if (css_weight <= 150) {
            return FC_WEIGHT_THIN;
        }
        if (css_weight <= 250) {
            return FC_WEIGHT_EXTRALIGHT;
        }
        if (css_weight <= 350) {
            return FC_WEIGHT_LIGHT;
        }
        if (css_weight <= 450) {
            return FC_WEIGHT_REGULAR;
        }
        if (css_weight <= 550) {
            return FC_WEIGHT_MEDIUM;
        }
        if (css_weight <= 650) {
            return FC_WEIGHT_SEMIBOLD;
        }
        if (css_weight <= 750) {
            return FC_WEIGHT_BOLD;
        }
        if (css_weight <= 850) {
            return FC_WEIGHT_EXTRABOLD;
        }
        return FC_WEIGHT_BLACK;
    }

    auto fontconfig_weight_to_css(const int fc_weight) noexcept -> int {
        if (fc_weight <= 20) {
            return 100;
        }
        if (fc_weight <= 45) {
            return 200;
        }
        if (fc_weight <= 65) {
            return 300;
        }
        if (fc_weight <= 90) {
            return 400;
        }
        if (fc_weight <= 140) {
            return 500;
        }
        if (fc_weight <= 190) {
            return 600;
        }
        if (fc_weight <= 202) {
            return 700;
        }
        if (fc_weight <= 207) {
            return 800;
        }
        return 900;
    }

    auto create_runtime_fontconfig_backend() -> std::unique_ptr<IFontconfigBackend> {
        return std::make_unique<RuntimeFontconfigBackend>();
    }

    auto parse_qt_font_spec(const std::string_view raw, const IFontconfigBackend* fontconfig)
        -> std::optional<ParsedDesktopFontSpec> {
        const auto cleaned = strip_matching_quotes(raw);
        if (cleaned.empty()) {
            return std::nullopt;
        }
        // Split on unescaped commas.
        std::vector<std::string> fields;
        std::string current;
        for (std::size_t i = 0; i < cleaned.size(); ++i) {
            if (cleaned[i] == '\\' && i + 1 < cleaned.size()) {
                current.push_back(cleaned[i]);
                current.push_back(cleaned[i + 1]);
                ++i;
                continue;
            }
            if (cleaned[i] == ',') {
                fields.push_back(std::move(current));
                current.clear();
            }
            else {
                current.push_back(cleaned[i]);
            }
        }
        fields.push_back(std::move(current));

        if (fields.empty()) {
            return std::nullopt;
        }
        const auto family = collapse_spaces(unescape_kde_value(fields[0]));
        if (family.empty()) {
            return std::nullopt;
        }

        ParsedDesktopFontSpec spec {.family = family};
        if (fields.size() >= 2) {
            spec.size_pt = parse_positive_float(fields[1]);
        }
        if (fields.size() >= 5) {
            if (const auto w = parse_int_strict(fields[4])) {
                spec.weight = qt_weight_to_css(*w);
            }
        }
        if (fields.size() >= 6) {
            if (const auto italic = parse_int_strict(fields[5]); italic && *italic != 0) {
                spec.slant = theme::FontSlant::italic;
            }
        }
        // If family still contains trailing style tokens not known to Fontconfig, refine via
        // Fontconfig family verification while keeping the parsed weight/slant metadata.
        if (fontconfig != nullptr && fontconfig->available()
            && !fontconfig->has_family(spec.family))
        {
            if (const auto refined = parse_desktop_font_spec(spec.family, fontconfig)) {
                spec.family = refined->family;
                if (!spec.weight) {
                    spec.weight = refined->weight;
                }
                if (!spec.slant) {
                    spec.slant = refined->slant;
                }
            }
        }
        return spec;
    }

    auto parse_desktop_font_spec(const std::string_view raw, const IFontconfigBackend* fontconfig)
        -> std::optional<ParsedDesktopFontSpec> {
        const auto cleaned = strip_matching_quotes(raw);
        if (cleaned.empty()) {
            return std::nullopt;
        }
        if (looks_like_qt_font_string(cleaned)) {
            return parse_qt_font_spec(cleaned, fontconfig);
        }

        // Case 1: Comma-separated GTK/Pango format, e.g. "Google Sans Flex, Medium 11".
        if (const auto comma = cleaned.find(','); comma != std::string_view::npos) {
            const auto family_part = collapse_spaces(cleaned.substr(0, comma));
            if (family_part.empty()) {
                return std::nullopt;
            }
            ParsedDesktopFontSpec spec {.family = family_part};
            auto tail_tokens = split_tokens(cleaned.substr(comma + 1));
            if (!tail_tokens.empty()) {
                if (const auto size = parse_positive_float(tail_tokens.back())) {
                    spec.size_pt = size;
                    tail_tokens.pop_back();
                }
            }
            apply_style_tokens(tail_tokens, spec.weight, spec.slant);
            return spec;
        }

        // Case 2: Space-separated Pango/GNOME format, e.g. "Google Sans Flex Medium 11" or
        // "JetBrainsMono Nerd Font  11".
        auto tokens = split_tokens(cleaned);
        if (tokens.empty()) {
            return std::nullopt;
        }

        ParsedDesktopFontSpec spec {};
        // Strip optional trailing size token (only if at least one token remains for family).
        if (tokens.size() >= 2) {
            if (const auto size = parse_positive_float(tokens.back())) {
                spec.size_pt = size;
                tokens.pop_back();
            }
        }

        const bool has_fc = fontconfig != nullptr && fontconfig->available();
        const auto full_candidate = join_tokens(tokens);

        // If Fontconfig already recognizes the full prefix as a real installed family
        // (e.g. "Arial Black" or "Sans"), keep it intact without stripping style words.
        if (has_fc && fontconfig->has_family(full_candidate)) {
            spec.family = full_candidate;
            return spec;
        }

        // Walk from the right, peeling off recognized style tokens (1-word or 2-word modifiers).
        // When Fontconfig is available, stop at the LONGEST known family prefix.
        std::size_t family_end = tokens.size();
        while (family_end > 1) {
            std::size_t step = 0;
            if (family_end >= 3
                && classify_two_word_style(tokens[family_end - 2], tokens[family_end - 1])
                       .is_style_modifier)
            {
                step = 2;
            }
            else if (classify_style_token(tokens[family_end - 1]).is_style_modifier) {
                step = 1;
            }
            if (step == 0) {
                break;
            }
            family_end -= step;
            const auto prefix = join_tokens(std::span<const std::string>(tokens).first(family_end));
            if (has_fc && fontconfig->has_family(prefix)) {
                spec.family = prefix;
                apply_style_tokens(
                    std::span<const std::string>(tokens).subspan(family_end),
                    spec.weight,
                    spec.slant
                );
                return spec;
            }
        }

        // Either Fontconfig is unavailable (pure heuristic mode) or no known family matched;
        // use the stripped prefix and record the peeled style tokens.
        spec.family = join_tokens(std::span<const std::string>(tokens).first(family_end));
        if (family_end < tokens.size()) {
            apply_style_tokens(
                std::span<const std::string>(tokens).subspan(family_end),
                spec.weight,
                spec.slant
            );
        }
        return spec;
    }
} // namespace nandina::text::detail

#endif // __linux__
