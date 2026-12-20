//
// System font discovery + CJK fallback tests.
//

#include <nandina/text/system_fonts.hpp>

#include <nandina/app/detail/application_font_access.hpp>
#include <nandina/app/nan_application.hpp>
#include <nandina/resource/backends/builtin_backend.hpp>
#include <nandina/resource/resource_manager.hpp>
#include <nandina/text/detail/windows_font_backend.hpp>
#include <nandina/text/font_loader.hpp>
#if defined(__linux__)
    #include <nandina/app/detail/desktop_font_preferences.hpp>
    #include <nandina/text/detail/fontconfig_api.hpp>
#endif

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace nandina;

namespace
{
    class TempDirectory {
    public:
        TempDirectory() {
            const auto base = std::filesystem::temp_directory_path() / "nandina-system-fonts-tests";
            std::filesystem::create_directories(base);
            path_ = base / std::to_string(counter_++);
            std::filesystem::create_directories(path_);
        }

        ~TempDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path_, error);
        }

        [[nodiscard]] auto path() const -> const std::filesystem::path& {
            return path_;
        }

        void write_font(const std::string& filename) {
            std::ofstream file(path_ / filename, std::ios::binary);
            file << "dummy-font-bytes";
        }

    private:
        static inline std::size_t counter_ = 0;
        std::filesystem::path path_;
    };

    auto make_builtin_face_for_test() -> std::shared_ptr<text::FreeTypeFontFace> {
        resource::ResourceManager resources;
        auto builtin = resource::BuiltinBackend::create();
        (void)resources.mount(builtin, 0);
        text::FontLoader loader(resources);
        auto loaded =
            loader.load(resource::ResourceKey(std::string(resource::builtin_default_font_key)));
        REQUIRE(loaded.has_value());
        return *loaded;
    }

#if defined(__linux__)
    auto home_value() -> std::optional<std::string> {
        const auto* value = std::getenv("HOME");
        return value != nullptr ? std::optional<std::string>(value) : std::nullopt;
    }

    class ScopedHome {
    public:
        explicit ScopedHome(const std::filesystem::path& temporary_home_path):
            previous_(home_value()) {
            if (::setenv("HOME", temporary_home_path.c_str(), 1) != 0) {
                throw std::runtime_error("cannot set temporary HOME");
            }
        }

        ~ScopedHome() {
            if (previous_) {
                (void)::setenv("HOME", previous_->c_str(), 1);
            }
            else {
                (void)::unsetenv("HOME");
            }
        }

        ScopedHome(const ScopedHome&) = delete;
        auto operator=(const ScopedHome&) -> ScopedHome& = delete;

    private:
        std::optional<std::string> previous_;
    };
#endif
} // namespace

TEST_CASE("find_cjk_font_in matches known CJK filenames", "[text][system-fonts]") {
    TempDirectory directory;
    directory.write_font("NotoSansCJK-Regular.ttc");
    directory.write_font("unrelated.ttf");

    const auto found = text::find_cjk_font_in({directory.path()});
    REQUIRE(found.has_value());
    REQUIRE(found->filename() == "NotoSansCJK-Regular.ttc");
}

TEST_CASE("find_cjk_font_in prioritizes higher-ranked CJK fonts", "[text][system-fonts]") {
    TempDirectory directory;
    directory.write_font("wqy-zenhei.ttc"); // 低优先级
    directory.write_font("SourceHanSansCN.otf"); // 高优先级

    const auto found = text::find_cjk_font_in({directory.path()});
    REQUIRE(found.has_value());
    REQUIRE(found->filename() == "SourceHanSansCN.otf");
}

TEST_CASE("find_cjk_font_in returns nullopt when absent", "[text][system-fonts]") {
    TempDirectory directory;
    directory.write_font("LiberationSans-Regular.ttf");

    const auto found = text::find_cjk_font_in({directory.path()});
    REQUIRE_FALSE(found.has_value());
}

TEST_CASE(
    "find_system_font_in matches a filename substring, case-insensitively",
    "[text][system-fonts]"
) {
    TempDirectory directory;
    directory.write_font("FreeSerifItalic.otf");
    directory.write_font("unrelated.ttf");

    const auto found = text::find_system_font_in({directory.path()}, "freeserif");
    REQUIRE(found.has_value());
    REQUIRE(found->filename() == "FreeSerifItalic.otf");
}

TEST_CASE("find_system_font_in returns nullopt when absent or hint empty", "[text][system-fonts]") {
    TempDirectory directory;
    directory.write_font("LiberationSans-Regular.ttf");

    REQUIRE_FALSE(text::find_system_font_in({directory.path()}, "noto").has_value());
    REQUIRE_FALSE(text::find_system_font_in({directory.path()}, "").has_value());
}

TEST_CASE("system_font_directories returns at least one directory", "[text][system-fonts]") {
    const auto directories = text::system_font_directories();
    REQUIRE_FALSE(directories.empty());
}

TEST_CASE("register_system_cjk_fallback degrades gracefully", "[text][system-fonts]") {
    resource::ResourceManager resources;
    text::FontFamilyRegistry registry;

    const auto result = text::register_system_cjk_fallback(resources, registry);
    REQUIRE(result.has_value());

    // 若本机存在 CJK 字体，应能按新族名解析出字面。
    if (*result) {
        text::FontLoader loader(resources);
        const auto resolved =
            registry.resolve({.family = resource::ResourceKey("families/system-cjk")}, loader);
        REQUIRE(resolved.has_value());
        REQUIRE_FALSE(resolved->faces.empty());
    }
}

#if defined(__linux__)
TEST_CASE("register_system_cjk_fallback loads a discovered symlink", "[text][system-fonts]") {
    TempDirectory directory;
    directory.write_font("font.bin");
    const auto temporary_home_path = directory.path() / "home";
    const auto fonts = temporary_home_path / ".local" / "share" / "fonts";
    std::filesystem::create_directories(fonts);
    const auto font_link = fonts / "NotoSansCJK-Regular.ttc";
    std::filesystem::create_symlink(directory.path() / "font.bin", font_link);

    const auto previous_home = home_value();
    {
        // Discovery searches this directory first; a rank-zero filename also wins
        // when the machine has other real CJK fonts. Only this process HOME changes.
        ScopedHome temporary_home(temporary_home_path);
        REQUIRE(text::find_system_cjk_font() == font_link);
        resource::ResourceManager resources;
        text::FontFamilyRegistry registry;
        const auto registered = text::register_system_cjk_fallback(resources, registry);
        REQUIRE(registered.has_value());
        REQUIRE(*registered);

        // Registration needs resource access, not font parsing. Prove that it loads
        // the linked bytes, rather than merely announcing a discovered filename.
        const auto font = resources.require(resource::ResourceKey("fonts/system-cjk"));
        REQUIRE(font.has_value());
        const auto bytes = font->resource->bytes();
        REQUIRE(std::string(bytes.begin(), bytes.end()) == "dummy-font-bytes");
    }
    REQUIRE(home_value() == previous_home);
}

namespace
{
    class FakeFontconfigBackend final: public text::detail::IFontconfigBackend {
    public:
        bool is_available = true;
        int fc_version = 21804;
        std::set<std::string> families;
        std::function<std::optional<text::detail::FontconfigFaceMatch>(
            const text::detail::FontconfigMatchQuery&
        )>
            on_match;
        std::function<std::vector<text::detail::FontconfigFaceMatch>(
            std::string_view,
            std::span<const char32_t>,
            std::size_t
        )>
            on_sort;

        [[nodiscard]] auto available() const -> bool override {
            return is_available;
        }

        [[nodiscard]] auto version() const -> int override {
            return is_available ? fc_version : 0;
        }

        [[nodiscard]] auto has_family(std::string_view family) const -> bool override {
            if (!is_available) {
                return false;
            }
            std::string lower(family);
            for (char& ch: lower) {
                if (ch >= 'A' && ch <= 'Z') {
                    ch = static_cast<char>(ch - 'A' + 'a');
                }
            }
            return families.contains(lower);
        }

        [[nodiscard]] auto match(const text::detail::FontconfigMatchQuery& query) const
            -> std::optional<text::detail::FontconfigFaceMatch> override {
            if (!is_available || !on_match) {
                return std::nullopt;
            }
            return on_match(query);
        }

        [[nodiscard]] auto sort_fallbacks(
            std::string_view family,
            std::span<const char32_t> required_codepoints,
            std::size_t max_results
        ) const -> std::vector<text::detail::FontconfigFaceMatch> override {
            if (!is_available || !on_sort) {
                return {};
            }
            return on_sort(family, required_codepoints, max_results);
        }
    };
} // namespace

TEST_CASE(
    "parse_desktop_font_spec verifies family prefix against Fontconfig",
    "[text][system-fonts][parser]"
) {
    FakeFontconfigBackend fc;
    fc.families = {
        "google sans flex",
        "jetbrainsmono nerd font",
        "noto sans",
        "noto sans cjk sc",
        "arial black",
        "sans",
    };

    // GNOME gsettings: style token `Medium` must NOT stay attached to family.
    {
        const auto parsed =
            text::detail::parse_desktop_font_spec("'Google Sans Flex Medium 11'", &fc);
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->family == "Google Sans Flex");
        REQUIRE(parsed->weight == 500);
        REQUIRE(parsed->size_pt == 11.0F);
    }

    // GTK settings.ini comma syntax.
    {
        const auto parsed =
            text::detail::parse_desktop_font_spec("Google Sans Flex, Medium 11", &fc);
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->family == "Google Sans Flex");
        REQUIRE(parsed->weight == 500);
        REQUIRE(parsed->size_pt == 11.0F);
    }

    // Double space in GNOME monospace-font-name.
    {
        const auto parsed =
            text::detail::parse_desktop_font_spec("'JetBrainsMono Nerd Font  11'", &fc);
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->family == "JetBrainsMono Nerd Font");
        REQUIRE(parsed->size_pt == 11.0F);
    }

    // Qt6 QFont::toString().
    {
        const auto parsed = text::detail::parse_desktop_font_spec(
            "Noto Sans,10,-1,5,400,0,0,0,0,0,0,0,0,0,0,1",
            &fc
        );
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->family == "Noto Sans");
        REQUIRE(parsed->weight == 400);
        REQUIRE(parsed->size_pt == 10.0F);
    }
    {
        const auto parsed = text::detail::parse_qt_font_spec(
            "Google Sans Flex,11,-1,5,500,0,0,0,0,0,0,0,0,0,0,1,Medium",
            &fc
        );
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->family == "Google Sans Flex");
        REQUIRE(parsed->weight == 500);
        REQUIRE(parsed->size_pt == 11.0F);
    }

    // Qt5 QFont::toString() weight scale (0 == Thin, 50 == Regular).
    {
        const auto parsed = text::detail::parse_qt_font_spec("Noto Sans,10,-1,5,50,0,0,0,0,0", &fc);
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->family == "Noto Sans");
        REQUIRE(parsed->weight == 400);
    }
    {
        const auto parsed = text::detail::parse_qt_font_spec("Noto Sans,10,-1,5,0,0,0,0,0", &fc);
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->weight == 100);
    }

    // Generic alias & CJK family with compound style.
    {
        const auto sans = text::detail::parse_desktop_font_spec("Sans 11", &fc);
        REQUIRE(sans.has_value());
        REQUIRE(sans->family == "Sans");
        REQUIRE(sans->size_pt == 11.0F);

        const auto cjk = text::detail::parse_desktop_font_spec("Noto Sans CJK SC 11", &fc);
        REQUIRE(cjk.has_value());
        REQUIRE(cjk->family == "Noto Sans CJK SC");

        const auto cjk_styled =
            text::detail::parse_desktop_font_spec("Noto Sans CJK SC Bold Italic 10.5", &fc);
        REQUIRE(cjk_styled.has_value());
        REQUIRE(cjk_styled->family == "Noto Sans CJK SC");
        REQUIRE(cjk_styled->weight == 700);
        REQUIRE(cjk_styled->slant == theme::FontSlant::italic);
        REQUIRE(cjk_styled->size_pt == 10.5F);
    }

    // Installed family whose real name ends with a weight word ("Arial Black") must NOT strip it.
    {
        const auto arial_black = text::detail::parse_desktop_font_spec("Arial Black 11", &fc);
        REQUIRE(arial_black.has_value());
        REQUIRE(arial_black->family == "Arial Black");
    }

    // Heuristic fallback when Fontconfig is unavailable still strips trailing style words.
    {
        const auto parsed =
            text::detail::parse_desktop_font_spec("'Google Sans Flex Medium 11'", nullptr);
        REQUIRE(parsed.has_value());
        REQUIRE(parsed->family == "Google Sans Flex");
        REQUIRE(parsed->weight == 500);
    }
}

TEST_CASE(
    "classify_linux_desktop handles DEs, pure WMs, colon lists, and casing",
    "[app][system-fonts][desktop]"
) {
    using app::detail::classify_linux_desktop;
    using app::detail::LinuxDesktopKind;

    REQUIRE(classify_linux_desktop("GNOME", "") == LinuxDesktopKind::gnome_gtk);
    REQUIRE(classify_linux_desktop("ubuntu:GNOME", "") == LinuxDesktopKind::gnome_gtk);
    REQUIRE(classify_linux_desktop("xFcE", "") == LinuxDesktopKind::gnome_gtk);
    REQUIRE(classify_linux_desktop("KDE", "") == LinuxDesktopKind::kde_plasma);
    REQUIRE(classify_linux_desktop("", "plasma") == LinuxDesktopKind::kde_plasma);
    REQUIRE(classify_linux_desktop("Hyprland", "") == LinuxDesktopKind::pure_wm);
    REQUIRE(classify_linux_desktop("niri", "") == LinuxDesktopKind::pure_wm);
    REQUIRE(classify_linux_desktop("wlroots:sway", "") == LinuxDesktopKind::pure_wm);
    REQUIRE(classify_linux_desktop("", "i3") == LinuxDesktopKind::pure_wm);
    // DESKTOP_SESSION may carry an xsessions path or a .desktop suffix.
    REQUIRE(
        classify_linux_desktop("", "/usr/share/xsessions/plasma") == LinuxDesktopKind::kde_plasma
    );
    REQUIRE(classify_linux_desktop("", "gnome.desktop") == LinuxDesktopKind::gnome_gtk);
    REQUIRE(classify_linux_desktop("", "") == LinuxDesktopKind::unknown);
}

TEST_CASE(
    "query_linux_desktop_font_preferences enforces KDE/GNOME/pure-WM source boundaries",
    "[app][system-fonts][desktop]"
) {
    using app::detail::DesktopFontQueryHooks;
    using app::detail::query_linux_desktop_font_preferences;

    SECTION("KDE queries kreadconfig/kdeglobals and never calls gsettings") {
        std::vector<std::string> commands;
        DesktopFontQueryHooks hooks {
            .get_env = [](std::string_view key) -> std::optional<std::string> {
                if (key == "XDG_CURRENT_DESKTOP") {
                    return "KDE";
                }
                if (key == "XDG_CONFIG_HOME") {
                    return "/fake/config";
                }
                return std::nullopt;
            },
            .run_command =
                [&](std::initializer_list<std::string_view> cmd) -> std::optional<std::string> {
                const std::string exe(*cmd.begin());
                commands.push_back(exe);
                REQUIRE(exe != "gsettings");
                return std::nullopt;
            },
            .read_file = [](const std::filesystem::path& path) -> std::optional<std::string> {
                if (path == "/fake/config/kdeglobals") {
                    return "\xEF\xBB\xBF[General]\n"
                           "font=Noto Sans,10,-1,5,400,0,0,0,0,0\n"
                           "font=Google Sans Flex,11,-1,5,500,0,0,0,0,0,0,0,0,0,0,1,Medium\n"
                           "fixed=JetBrains Mono,10,-1,5,400,0,0,0,0,0\n";
                }
                return std::nullopt;
            },
        };
        const auto prefs = query_linux_desktop_font_preferences(hooks);
        REQUIRE(prefs.ui_font_raw == "Google Sans Flex,11,-1,5,500,0,0,0,0,0,0,0,0,0,0,1,Medium");
        REQUIRE(prefs.mono_font_raw == "JetBrains Mono,10,-1,5,400,0,0,0,0,0");
        REQUIRE(prefs.ui_is_qt_format);
        REQUIRE(prefs.ui_source == "kdeglobals");
        REQUIRE(std::ranges::find(commands, std::string_view("gsettings")) == commands.end());
    }

    SECTION("GNOME falls back to GTK settings.ini when gsettings fails") {
        DesktopFontQueryHooks hooks {
            .get_env = [](std::string_view key) -> std::optional<std::string> {
                if (key == "XDG_CURRENT_DESKTOP") {
                    return "GNOME";
                }
                if (key == "XDG_CONFIG_HOME") {
                    return "/fake/config";
                }
                return std::nullopt;
            },
            .run_command = [](std::initializer_list<std::string_view>)
                -> std::optional<std::string> { return std::nullopt; },
            .read_file = [](const std::filesystem::path& path) -> std::optional<std::string> {
                if (path == "/fake/config/gtk-3.0/settings.ini") {
                    return "[Settings]\ngtk-font-name=Google Sans Flex, Medium 11\n";
                }
                return std::nullopt;
            },
        };
        const auto prefs = query_linux_desktop_font_preferences(hooks);
        REQUIRE(prefs.ui_font_raw == "Google Sans Flex, Medium 11");
        REQUIRE(prefs.ui_source == "gtk-ini");
        REQUIRE_FALSE(prefs.ui_is_qt_format);
    }

    SECTION("Pure WM skips DE commands and GTK/KDE INI and defers straight to Fontconfig") {
        int command_calls = 0;
        int file_reads = 0;
        DesktopFontQueryHooks hooks {
            .get_env = [](std::string_view key) -> std::optional<std::string> {
                if (key == "XDG_CURRENT_DESKTOP") {
                    return "Hyprland";
                }
                if (key == "XDG_CONFIG_HOME") {
                    return "/fake/config";
                }
                return std::nullopt;
            },
            .run_command =
                [&](std::initializer_list<std::string_view>) -> std::optional<std::string> {
                ++command_calls;
                return "'Should Not Run 11'";
            },
            .read_file = [&](const std::filesystem::path&) -> std::optional<std::string> {
                ++file_reads;
                return "[Settings]\ngtk-font-name=Should Not Read 11\n";
            },
        };
        const auto prefs = query_linux_desktop_font_preferences(hooks);
        REQUIRE_FALSE(prefs.ui_font_raw.has_value());
        REQUIRE_FALSE(prefs.mono_font_raw.has_value());
        REQUIRE(prefs.ui_source == "fontconfig");
        REQUIRE(command_calls == 0);
        REQUIRE(file_reads == 0);
    }

    SECTION("NANDINA_FONT_FAMILY / NANDINA_MONO_FONT_FAMILY override DE discovery") {
        int command_calls = 0;
        DesktopFontQueryHooks hooks {
            .get_env = [](std::string_view key) -> std::optional<std::string> {
                if (key == "XDG_CURRENT_DESKTOP") {
                    return "Hyprland";
                }
                if (key == "NANDINA_FONT_FAMILY") {
                    return "Inter";
                }
                if (key == "NANDINA_MONO_FONT_FAMILY") {
                    return "Fira Code";
                }
                return std::nullopt;
            },
            .run_command =
                [&](std::initializer_list<std::string_view>) -> std::optional<std::string> {
                ++command_calls;
                return std::nullopt;
            },
            .read_file = [](const std::filesystem::path&) -> std::optional<std::string> {
                return std::nullopt;
            },
        };
        const auto prefs = query_linux_desktop_font_preferences(hooks);
        REQUIRE(prefs.ui_font_raw == "Inter");
        REQUIRE(prefs.mono_font_raw == "Fira Code");
        REQUIRE(prefs.ui_source == "env");
        REQUIRE(prefs.mono_source == "env");
        REQUIRE(command_calls == 0);
    }
}

TEST_CASE(
    "register_system_default_fonts_with_backend handles fake Fontconfig edge cases",
    "[text][system-fonts][fontconfig]"
) {
    resource::ResourceManager resources;
    auto builtin = resource::BuiltinBackend::create();
    (void)resources.mount(builtin, 0);
    text::FontLoader loader(resources);

    auto init_registry = [](text::FontFamilyRegistry& registry) {
        REQUIRE(text::register_builtin_default_font_family(registry).has_value());
    };

    SECTION("unavailable Fontconfig leaves registry untouched") {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        FakeFontconfigBackend fc;
        fc.is_available = false;

        const auto res =
            text::detail::register_system_default_fonts_with_backend(registry, loader, fc);
        REQUIRE(res.has_value());
        REQUIRE_FALSE(res->installed_ui_family);

        const auto resolved = registry.resolve({}, loader);
        REQUIRE(resolved.has_value());
        REQUIRE(resolved->specs.front().resource.value() == resource::builtin_default_font_key);
    }

    SECTION("match failure leaves registry untouched without partial fallbacks") {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        FakeFontconfigBackend fc;
        fc.on_match = [](const auto&) { return std::nullopt; };

        const auto res =
            text::detail::register_system_default_fonts_with_backend(registry, loader, fc);
        REQUIRE(res.has_value());
        REQUIRE_FALSE(res->installed_ui_family);
        REQUIRE_FALSE(
            registry.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
        );
    }

    SECTION(
        "skips bitmap fonts, deduplicates faces, handles variable index fallback, adds legacy CJK and keeps embedded tail"
    ) {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        const auto face_regular = make_builtin_face_for_test();
        const auto face_bold = make_builtin_face_for_test();
        const auto face_cjk = make_builtin_face_for_test();

        FakeFontconfigBackend fc;
        fc.families = {"google sans flex"};
        fc.on_match = [](
                          const text::detail::FontconfigMatchQuery& q
                      ) -> std::optional<text::detail::FontconfigFaceMatch> {
            if (q.family == "Google Sans Flex") {
                if (q.weight >= 700 && q.slant == theme::FontSlant::normal) {
                    return text::detail::FontconfigFaceMatch {
                        .file = "/fake/GoogleSansFlex.ttf",
                        .face_index = 458752,
                        .family = "Google Sans Flex",
                        .weight = 700,
                        .slant = theme::FontSlant::normal,
                        .scalable = true,
                    };
                }
                if (q.slant == theme::FontSlant::italic) {
                    // Reject variable italic index to exercise fallback-to-0 dedup.
                    return text::detail::FontconfigFaceMatch {
                        .file = "/fake/GoogleSansFlex.ttf",
                        .face_index = 851968,
                        .family = "Google Sans Flex",
                        .weight = 400,
                        .slant = theme::FontSlant::italic,
                        .scalable = true,
                    };
                }
                return text::detail::FontconfigFaceMatch {
                    .file = "/fake/GoogleSansFlex.ttf",
                    .face_index = 0,
                    .family = "Google Sans Flex",
                    .weight = 400,
                    .slant = theme::FontSlant::normal,
                    .scalable = true,
                };
            }
            return std::nullopt;
        };
        fc.on_sort = [](std::string_view, std::span<const char32_t>, std::size_t) {
            return std::vector<text::detail::FontconfigFaceMatch> {
                // Duplicate primary file -> must be deduped.
                {.file = "/fake/GoogleSansFlex.ttf",
                 .face_index = 0,
                 .family = "Google Sans Flex",
                 .scalable = true},
                // Bitmap font -> must be skipped.
                {.file = "/fake/terminus.pcf.gz",
                 .face_index = 0,
                 .family = "Terminus",
                 .scalable = true},
                // Non-scalable -> must be skipped.
                {.file = "/fake/bitmap.ttf",
                 .face_index = 0,
                 .family = "Bitmap",
                 .scalable = false},
            };
        };

        bool legacy_cjk_called = false;
        text::detail::SystemFontResolveCallbacks callbacks {
            .load_face = [&](const std::filesystem::path& path, const std::uint32_t index)
                -> text::FontResult<std::shared_ptr<text::FreeTypeFontFace>> {
                if (path == "/fake/GoogleSansFlex.ttf" && index == 0) {
                    return face_regular;
                }
                if (path == "/fake/GoogleSansFlex.ttf" && index == 458752) {
                    return face_bold;
                }
                if (path == "/fake/legacy-cjk.ttc" && index == 0) {
                    return face_cjk;
                }
                return std::unexpected(
                    text::FontError {
                        .code = text::FontErrorCode::invalid_face_index,
                        .operation = "test.load",
                        .message = "rejected",
                    }
                );
            },
            .has_glyph = [&](const text::FreeTypeFontFace& face, const char32_t cp) -> bool {
                // Only `face_cjk` covers CJK codepoints.
                if (cp >= 0x4E00) {
                    return &face == face_cjk.get();
                }
                return true;
            },
            .find_legacy_cjk = [&]() -> std::optional<std::filesystem::path> {
                legacy_cjk_called = true;
                return std::filesystem::path("/fake/legacy-cjk.ttc");
            },
        };

        const auto res = text::detail::register_system_default_fonts_with_backend(
            registry,
            loader,
            fc,
            text::SystemFontHint {.ui_raw = "'Google Sans Flex Medium 11'"},
            callbacks
        );
        REQUIRE(res.has_value());
        REQUIRE(res->installed_ui_family);
        REQUIRE(res->resolved_ui_family == "Google Sans Flex");
        REQUIRE(
            res->ui_face_count == 2
        ); // Regular (0) + Bold (458752); duplicate & failed italic skipped
        REQUIRE(legacy_cjk_called);
        REQUIRE(res->has_cjk_coverage);

        // Resolved chain: [primary, legacy-cjk, embedded default-ui].
        const auto resolved = registry.resolve({}, loader);
        REQUIRE(resolved.has_value());
        REQUIRE(resolved->faces.size() == 3);
        REQUIRE(resolved->faces[0].get() == face_regular.get());
        REQUIRE(resolved->faces[1].get() == face_cjk.get());
        REQUIRE(resolved->specs.back().resource.value() == resource::builtin_default_font_key);

        // Bold request selects the real variable-font bold face (weight 700, index 458752).
        const auto resolved_bold = registry.resolve({.weight = 700}, loader);
        REQUIRE(resolved_bold.has_value());
        REQUIRE(resolved_bold->faces.front().get() == face_bold.get());
        REQUIRE(resolved_bold->specs.front().weight == 700);
    }

    SECTION("does not invoke legacy CJK when Fontconfig fallback already covers CJK") {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        const auto face_primary = make_builtin_face_for_test();
        const auto face_wqy = make_builtin_face_for_test();

        FakeFontconfigBackend fc;
        fc.families = {"google sans flex"};
        fc.on_match = [](
                          const text::detail::FontconfigMatchQuery& q
                      ) -> std::optional<text::detail::FontconfigFaceMatch> {
            if (q.family == "Google Sans Flex" && q.weight == 400
                && q.slant == theme::FontSlant::normal)
            {
                return text::detail::FontconfigFaceMatch {
                    .file = "/fake/GoogleSansFlex.ttf",
                    .face_index = 0,
                    .family = "Google Sans Flex",
                    .weight = 400,
                    .scalable = true,
                };
            }
            return std::nullopt;
        };
        fc.on_sort = [](std::string_view, std::span<const char32_t>, std::size_t) {
            return std::vector<text::detail::FontconfigFaceMatch> {
                {.file = "/fake/wqy-zenhei.ttc",
                 .face_index = 0,
                 .family = "WenQuanYi Zen Hei",
                 .weight = 400,
                 .scalable = true},
            };
        };

        bool legacy_cjk_called = false;
        text::detail::SystemFontResolveCallbacks callbacks {
            .load_face = [&](const std::filesystem::path& path, std::uint32_t)
                -> text::FontResult<std::shared_ptr<text::FreeTypeFontFace>> {
                if (path == "/fake/GoogleSansFlex.ttf") {
                    return face_primary;
                }
                if (path == "/fake/wqy-zenhei.ttc") {
                    return face_wqy;
                }
                return std::unexpected(
                    text::FontError {
                        .code = text::FontErrorCode::invalid_font,
                        .operation = "test.load",
                        .message = "missing",
                    }
                );
            },
            .has_glyph = [&](const text::FreeTypeFontFace& face, const char32_t cp) -> bool {
                return cp < 0x4E00 || &face == face_wqy.get();
            },
            .find_legacy_cjk = [&]() -> std::optional<std::filesystem::path> {
                legacy_cjk_called = true;
                return std::nullopt;
            },
        };

        const auto res = text::detail::register_system_default_fonts_with_backend(
            registry,
            loader,
            fc,
            text::SystemFontHint {.ui_raw = "Google Sans Flex Medium 11"},
            callbacks
        );
        REQUIRE(res.has_value());
        REQUIRE(res->installed_ui_family);
        REQUIRE(res->has_cjk_coverage);
        REQUIRE_FALSE(legacy_cjk_called);
    }

    SECTION(
        "caps Fontconfig fallback chain and registers optional monospace family independently"
    ) {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        const auto face_primary = make_builtin_face_for_test();
        const auto face_mono = make_builtin_face_for_test();
        std::vector<std::shared_ptr<text::FreeTypeFontFace>> fb_faces;
        for (int i = 0; i < 12; ++i) {
            fb_faces.push_back(make_builtin_face_for_test());
        }

        FakeFontconfigBackend fc;
        fc.families = {"google sans flex", "jetbrainsmono nerd font"};
        fc.on_match = [](
                          const text::detail::FontconfigMatchQuery& q
                      ) -> std::optional<text::detail::FontconfigFaceMatch> {
            if (q.family == "Google Sans Flex" && q.weight == 400
                && q.slant == theme::FontSlant::normal)
            {
                return text::detail::FontconfigFaceMatch {
                    .file = "/fake/GoogleSansFlex.ttf",
                    .face_index = 0,
                    .family = "Google Sans Flex",
                    .weight = 400,
                    .scalable = true,
                };
            }
            if (q.family == "JetBrainsMono Nerd Font" && q.weight == 400
                && q.slant == theme::FontSlant::normal)
            {
                return text::detail::FontconfigFaceMatch {
                    .file = "/fake/JetBrainsMono.ttf",
                    .face_index = 0,
                    .family = "JetBrainsMono Nerd Font",
                    .weight = 400,
                    .scalable = true,
                };
            }
            return std::nullopt;
        };
        fc.on_sort = [](std::string_view, std::span<const char32_t>, std::size_t) {
            std::vector<text::detail::FontconfigFaceMatch> list;
            for (int i = 0; i < 12; ++i) {
                list.push_back({
                    .file = "/fake/fb-" + std::to_string(i) + ".ttf",
                    .face_index = 0,
                    .family = "FB" + std::to_string(i),
                    .weight = 400,
                    .scalable = true,
                });
            }
            return list;
        };

        text::detail::SystemFontResolveCallbacks callbacks {
            .load_face = [&](const std::filesystem::path& path, std::uint32_t)
                -> text::FontResult<std::shared_ptr<text::FreeTypeFontFace>> {
                if (path == "/fake/GoogleSansFlex.ttf") {
                    return face_primary;
                }
                if (path == "/fake/JetBrainsMono.ttf") {
                    return face_mono;
                }
                for (int i = 0; i < 12; ++i) {
                    if (path == ("/fake/fb-" + std::to_string(i) + ".ttf")) {
                        return fb_faces[static_cast<std::size_t>(i)];
                    }
                }
                return std::unexpected(
                    text::FontError {
                        .code = text::FontErrorCode::invalid_font,
                        .operation = "test.load",
                        .message = "missing",
                    }
                );
            },
            .has_glyph = [](const text::FreeTypeFontFace&, char32_t) { return true; },
            .find_legacy_cjk = []() -> std::optional<std::filesystem::path> {
                return std::nullopt;
            },
        };

        const auto res = text::detail::register_system_default_fonts_with_backend(
            registry,
            loader,
            fc,
            text::SystemFontHint {
                .ui_raw = "'Google Sans Flex Medium 11'",
                .mono_raw = "'JetBrainsMono Nerd Font  11'",
            },
            callbacks
        );
        REQUIRE(res.has_value());
        REQUIRE(res->installed_ui_family);
        REQUIRE(res->installed_mono_family);
        REQUIRE(res->resolved_mono_family == "JetBrainsMono Nerd Font");
        // Fallback chain must stay bounded (<= 6 Fontconfig fallbacks).
        REQUIRE(res->fallback_face_count == 6);
        REQUIRE(registry.has_family(
            resource::ResourceKey(std::string(text::system_mono_font_family_key))
        ));

        // Second registration attempt fails atomically without corrupting active default.
        const auto dup = text::detail::register_system_default_fonts_with_backend(
            registry,
            loader,
            fc,
            text::SystemFontHint {.ui_raw = "'Google Sans Flex Medium 11'"},
            callbacks
        );
        REQUIRE_FALSE(dup.has_value());
        REQUIRE(dup.error().code == text::FontErrorCode::duplicate_family);
        const auto still_ok = registry.resolve({}, loader);
        REQUIRE(still_ok.has_value());
        REQUIRE(still_ok->faces.front().get() == face_primary.get());
    }
}

TEST_CASE(
    "DefaultFontPolicy defaults to system and keeps explicit legacy_builtin deterministic",
    "[app][system-fonts][policy]"
) {
    // Aggregate config and for_process both default to system policy.
    {
        const app::NanApplicationConfig cfg_default {};
        REQUIRE(cfg_default.default_font_policy == app::DefaultFontPolicy::system);
        const auto cfg = app::NanApplicationConfig::for_process("com.nandina.font_policy_test");
        REQUIRE(cfg.default_font_policy == app::DefaultFontPolicy::system);
    }

    // Explicit legacy_builtin never installs families/system-ui (both aggregate and for_process).
    {
        app::NanApplication app_builtin(
            app::NanApplicationConfig {
                .default_font_policy = app::DefaultFontPolicy::legacy_builtin
            }
        );
        auto& families = app::detail::ApplicationFontAccess::font_families(app_builtin);
        REQUIRE_FALSE(
            families.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
        );
    }
    {
        auto cfg = app::NanApplicationConfig::for_process("com.nandina.font_policy_builtin");
        cfg.default_font_policy = app::DefaultFontPolicy::legacy_builtin;
        app::NanApplication app_builtin(std::move(cfg));
        auto& families = app::detail::ApplicationFontAccess::font_families(app_builtin);
        REQUIRE_FALSE(
            families.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
        );
    }

    // Live runtime Fontconfig check (if libfontconfig.so.1 and installed scalable fonts exist on
    // this host). Unit CI images may have the shared library without any font packages; that must
    // not turn the deterministic unit suite into an environment-dependent failure.
    const auto fc = text::detail::create_runtime_fontconfig_backend();
    if (!fc || !fc->available()) {
        SKIP("libfontconfig.so.1 is not available on this host");
    }
    REQUIRE(fc->version() >= 21000);
    const auto sans_match = fc->match(text::detail::FontconfigMatchQuery {.family = "sans-serif"});
    if (!sans_match) {
        SKIP("Fontconfig is available but no installed scalable font was found");
    }

    // Default-constructed NanApplication{} uses system policy out of the box.
    {
        app::NanApplication app_default;
        auto& families = app::detail::ApplicationFontAccess::font_families(app_default);
        auto& loader = app::detail::ApplicationFontAccess::font_loader(app_default);
        REQUIRE(
            families.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
        );
        const auto resolved = families.resolve({}, loader);
        REQUIRE(resolved.has_value());
        REQUIRE(resolved->faces.size() >= 2);
        REQUIRE(resolved->specs.back().resource.value() == resource::builtin_default_font_key);
    }

    auto cfg = app::NanApplicationConfig::for_process("com.nandina.font_policy_system");
    app::NanApplication app_system(std::move(cfg));
    auto& families = app::detail::ApplicationFontAccess::font_families(app_system);
    auto& loader = app::detail::ApplicationFontAccess::font_loader(app_system);
    REQUIRE(
        families.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
    );
    const auto resolved = families.resolve({}, loader);
    REQUIRE(resolved.has_value());
    REQUIRE(resolved->faces.size() >= 2);
    // Must have embedded default-ui at the tail.
    REQUIRE(resolved->specs.back().resource.value() == resource::builtin_default_font_key);
    // Must cover Latin 'A'; CJK is host-dependent, so only require it when a CJK-capable face is
    // actually available (the legacy directory fallback is intentionally best-effort).
    const bool covers_latin = std::ranges::any_of(resolved->faces, [](const auto& f) {
        return f->glyph_index(U'A') != 0;
    });
    REQUIRE(covers_latin);
    const bool covers_cjk = std::ranges::any_of(resolved->faces, [](const auto& f) {
        return f->glyph_index(U'\u4E2D') != 0 && f->glyph_index(U'\u95E8') != 0;
    });
    if (!covers_cjk) {
        SKIP("host has no installed CJK-capable font for the live system-font chain");
    }
}
#endif

namespace
{
    class FakeWindowsFontBackend final: public text::detail::IWindowsFontBackend {
    public:
        bool is_available = true;
        std::optional<std::string> desktop_ui_family;
        std::set<std::string> families;
        std::function<std::optional<
            text::detail::WindowsFontFaceMatch>(std::string_view, int, theme::FontSlant)>
            on_match;

        [[nodiscard]] auto available() const -> bool override {
            return is_available;
        }

        [[nodiscard]] auto system_ui_family() const -> std::optional<std::string> override {
            if (!is_available) {
                return std::nullopt;
            }
            return desktop_ui_family;
        }

        [[nodiscard]] auto has_family(const std::string_view family) const -> bool override {
            if (!is_available) {
                return false;
            }
            std::string lower(family);
            for (char& ch: lower) {
                if (ch >= 'A' && ch <= 'Z') {
                    ch = static_cast<char>(ch - 'A' + 'a');
                }
            }
            return families.contains(lower);
        }

        [[nodiscard]] auto match_face(
            const std::string_view family,
            const int weight,
            const theme::FontSlant slant
        ) const -> std::optional<text::detail::WindowsFontFaceMatch> override {
            if (!is_available || !on_match) {
                return std::nullopt;
            }
            return on_match(family, weight, slant);
        }
    };
} // namespace

TEST_CASE(
    "query_windows_font_env_hint reads overrides and trims quotes",
    "[text][system-fonts][windows]"
) {
    {
        const auto hint = text::detail::query_windows_font_env_hint(
            [](std::string_view) -> std::optional<std::string> { return std::nullopt; }
        );
        REQUIRE_FALSE(hint.ui_raw.has_value());
        REQUIRE_FALSE(hint.mono_raw.has_value());
        REQUIRE(hint.ui_source == "directwrite");
        REQUIRE(hint.mono_source == "directwrite");
    }
    {
        const auto hint = text::detail::query_windows_font_env_hint(
            [](const std::string_view key) -> std::optional<std::string> {
                if (key == "NANDINA_FONT_FAMILY") {
                    return "  'Segoe UI Variable'  ";
                }
                if (key == "NANDINA_MONO_FONT_FAMILY") {
                    return "\"JetBrains Mono\"";
                }
                return std::nullopt;
            }
        );
        REQUIRE(hint.ui_raw == "Segoe UI Variable");
        REQUIRE(hint.mono_raw == "JetBrains Mono");
        REQUIRE(hint.ui_source == "env");
        REQUIRE(hint.mono_source == "env");
    }
}

TEST_CASE(
    "register_windows_system_default_fonts_with_backend assembles UI, CJK, and mono chains",
    "[text][system-fonts][windows]"
) {
    resource::ResourceManager resources;
    auto builtin = resource::BuiltinBackend::create();
    (void)resources.mount(builtin, 0);
    text::FontLoader loader(resources);

    auto init_registry = [](text::FontFamilyRegistry& registry) {
        REQUIRE(text::register_builtin_default_font_family(registry).has_value());
    };

    SECTION("unavailable backend leaves registry untouched") {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        FakeWindowsFontBackend backend;
        backend.is_available = false;

        const auto res = text::detail::register_windows_system_default_fonts_with_backend(
            registry,
            loader,
            backend
        );
        REQUIRE(res.has_value());
        REQUIRE_FALSE(res->installed_ui_family);
        REQUIRE_FALSE(
            registry.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
        );
    }

    SECTION("primary resolution failure leaves registry untouched") {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        FakeWindowsFontBackend backend;
        backend.desktop_ui_family = "Segoe UI";
        backend.families = {"segoe ui"};
        backend.on_match = [](std::string_view, int, theme::FontSlant) { return std::nullopt; };

        const auto res = text::detail::register_windows_system_default_fonts_with_backend(
            registry,
            loader,
            backend
        );
        REQUIRE(res.has_value());
        REQUIRE_FALSE(res->installed_ui_family);
        REQUIRE_FALSE(
            registry.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
        );
    }

    SECTION(
        "English Windows resolves Segoe UI native variants, YaHei CJK fallback, and Cascadia Mono"
    ) {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        const auto face_segoe_reg = make_builtin_face_for_test();
        const auto face_segoe_bold = make_builtin_face_for_test();
        const auto face_segoe_italic = make_builtin_face_for_test();
        const auto face_yahei = make_builtin_face_for_test();
        const auto face_symbol = make_builtin_face_for_test();
        const auto face_mono = make_builtin_face_for_test();

        FakeWindowsFontBackend backend;
        backend.desktop_ui_family = "Segoe UI";
        backend.families = {"segoe ui", "microsoft yahei ui", "segoe ui symbol", "cascadia mono"};
        backend.on_match =
            [](const std::string_view family,
               const int weight,
               const theme::FontSlant slant) -> std::optional<text::detail::WindowsFontFaceMatch> {
            if (family == "Segoe UI") {
                if (weight == 500 && slant == theme::FontSlant::normal) {
                    // Simulated weight should be skipped for secondary variants.
                    return text::detail::WindowsFontFaceMatch {
                        .file = "C:/Windows/Fonts/segoeui.ttf",
                        .face_index = 0,
                        .family = "Segoe UI",
                        .weight = 400,
                        .slant = theme::FontSlant::normal,
                        .simulated = true,
                    };
                }
                if (weight == 700 && slant == theme::FontSlant::normal) {
                    return text::detail::WindowsFontFaceMatch {
                        .file = "C:/Windows/Fonts/segoeuib.ttf",
                        .face_index = 0,
                        .family = "Segoe UI",
                        .weight = 700,
                        .slant = theme::FontSlant::normal,
                        .simulated = false,
                    };
                }
                if (weight == 400 && slant == theme::FontSlant::italic) {
                    return text::detail::WindowsFontFaceMatch {
                        .file = "C:/Windows/Fonts/segoeuii.ttf",
                        .face_index = 0,
                        .family = "Segoe UI",
                        .weight = 400,
                        .slant = theme::FontSlant::italic,
                        .simulated = false,
                    };
                }
                if (weight == 700 && slant == theme::FontSlant::italic) {
                    return text::detail::WindowsFontFaceMatch {
                        .file = "C:/Windows/Fonts/segoeuib.ttf",
                        .face_index = 0,
                        .family = "Segoe UI",
                        .weight = 700,
                        .slant = theme::FontSlant::italic,
                        .simulated = true,
                    };
                }
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Windows/Fonts/segoeui.ttf",
                    .face_index = 0,
                    .family = "Segoe UI",
                    .weight = 400,
                    .slant = theme::FontSlant::normal,
                    .simulated = false,
                };
            }
            if (family == "Microsoft YaHei UI") {
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Windows/Fonts/msyh.ttc",
                    .face_index = 1,
                    .family = "Microsoft YaHei UI",
                    .weight = 400,
                    .slant = theme::FontSlant::normal,
                };
            }
            if (family == "Segoe UI Symbol") {
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Windows/Fonts/seguisym.ttf",
                    .face_index = 0,
                    .family = "Segoe UI Symbol",
                    .weight = 400,
                    .slant = theme::FontSlant::normal,
                };
            }
            if (family == "Cascadia Mono") {
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Windows/Fonts/CascadiaMono.ttf",
                    .face_index = 0,
                    .family = "Cascadia Mono",
                    .weight = 400,
                    .slant = theme::FontSlant::normal,
                };
            }
            return std::nullopt;
        };

        bool legacy_cjk_called = false;
        text::detail::WindowsSystemFontResolveCallbacks callbacks {
            .load_face = [&](const std::filesystem::path& path, const std::uint32_t index)
                -> text::FontResult<std::shared_ptr<text::FreeTypeFontFace>> {
                if (path == "C:/Windows/Fonts/segoeui.ttf" && index == 0) {
                    return face_segoe_reg;
                }
                if (path == "C:/Windows/Fonts/segoeuib.ttf" && index == 0) {
                    return face_segoe_bold;
                }
                if (path == "C:/Windows/Fonts/segoeuii.ttf" && index == 0) {
                    return face_segoe_italic;
                }
                if (path == "C:/Windows/Fonts/msyh.ttc" && index == 1) {
                    return face_yahei;
                }
                if (path == "C:/Windows/Fonts/seguisym.ttf" && index == 0) {
                    return face_symbol;
                }
                if (path == "C:/Windows/Fonts/CascadiaMono.ttf" && index == 0) {
                    return face_mono;
                }
                return std::unexpected(
                    text::FontError {
                        .code = text::FontErrorCode::invalid_font,
                        .operation = "test.load",
                        .message = "missing",
                    }
                );
            },
            .has_glyph = [&](const text::FreeTypeFontFace& face, const char32_t cp) -> bool {
                return cp < 0x4E00 || &face == face_yahei.get();
            },
            .find_legacy_cjk = [&]() -> std::optional<std::filesystem::path> {
                legacy_cjk_called = true;
                return std::nullopt;
            },
        };

        const auto res = text::detail::register_windows_system_default_fonts_with_backend(
            registry,
            loader,
            backend,
            {},
            callbacks
        );
        REQUIRE(res.has_value());
        REQUIRE(res->installed_ui_family);
        REQUIRE(res->installed_mono_family);
        REQUIRE(res->has_cjk_coverage);
        REQUIRE(res->resolved_ui_family == "Segoe UI");
        REQUIRE(res->resolved_mono_family == "Cascadia Mono");
        REQUIRE(res->ui_face_count == 3); // Regular + Bold + Italic; simulated faces skipped.
        REQUIRE(res->fallback_face_count == 2); // Microsoft YaHei UI + Segoe UI Symbol.
        REQUIRE_FALSE(legacy_cjk_called);

        // Resolved chain: [Segoe UI Regular, Microsoft YaHei UI, Segoe UI Symbol, default-ui].
        const auto resolved = registry.resolve({}, loader);
        REQUIRE(resolved.has_value());
        REQUIRE(resolved->faces.size() == 4);
        REQUIRE(resolved->faces[0].get() == face_segoe_reg.get());
        REQUIRE(resolved->faces[1].get() == face_yahei.get());
        REQUIRE(resolved->faces[2].get() == face_symbol.get());
        REQUIRE(resolved->specs.back().resource.value() == resource::builtin_default_font_key);

        // Bold picks native Segoe UI Bold.
        const auto resolved_bold = registry.resolve({.weight = 700}, loader);
        REQUIRE(resolved_bold.has_value());
        REQUIRE(resolved_bold->faces.front().get() == face_segoe_bold.get());

        // Monospace family registered independently.
        const auto resolved_mono = registry.resolve(
            {.family = resource::ResourceKey(std::string(text::system_mono_font_family_key))},
            loader
        );
        REQUIRE(resolved_mono.has_value());
        REQUIRE(resolved_mono->faces.front().get() == face_mono.get());
    }

    SECTION(
        "Chinese Windows with Microsoft YaHei UI skips redundant CJK scan and appends Segoe UI"
    ) {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        const auto face_yahei = make_builtin_face_for_test();
        const auto face_segoe = make_builtin_face_for_test();
        const auto face_symbol = make_builtin_face_for_test();

        FakeWindowsFontBackend backend;
        backend.desktop_ui_family = "Microsoft YaHei UI";
        backend.families = {"microsoft yahei ui", "segoe ui", "segoe ui symbol"};
        backend.on_match =
            [](const std::string_view family,
               const int weight,
               const theme::FontSlant slant) -> std::optional<text::detail::WindowsFontFaceMatch> {
            if (weight != 400 || slant != theme::FontSlant::normal) {
                return std::nullopt;
            }
            if (family == "Microsoft YaHei UI") {
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Windows/Fonts/msyh.ttc",
                    .face_index = 1,
                    .family = "Microsoft YaHei UI",
                    .weight = 400,
                };
            }
            if (family == "Segoe UI") {
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Windows/Fonts/segoeui.ttf",
                    .face_index = 0,
                    .family = "Segoe UI",
                    .weight = 400,
                };
            }
            if (family == "Segoe UI Symbol") {
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Windows/Fonts/seguisym.ttf",
                    .face_index = 0,
                    .family = "Segoe UI Symbol",
                    .weight = 400,
                };
            }
            return std::nullopt;
        };

        bool legacy_cjk_called = false;
        text::detail::WindowsSystemFontResolveCallbacks callbacks {
            .load_face = [&](const std::filesystem::path& path, std::uint32_t)
                -> text::FontResult<std::shared_ptr<text::FreeTypeFontFace>> {
                if (path == "C:/Windows/Fonts/msyh.ttc") {
                    return face_yahei;
                }
                if (path == "C:/Windows/Fonts/segoeui.ttf") {
                    return face_segoe;
                }
                if (path == "C:/Windows/Fonts/seguisym.ttf") {
                    return face_symbol;
                }
                return std::unexpected(
                    text::FontError {
                        .code = text::FontErrorCode::invalid_font,
                        .operation = "test.load",
                        .message = "missing",
                    }
                );
            },
            .has_glyph = [&](const text::FreeTypeFontFace& face, const char32_t cp) -> bool {
                return cp < 0x4E00 || &face == face_yahei.get();
            },
            .find_legacy_cjk = [&]() -> std::optional<std::filesystem::path> {
                legacy_cjk_called = true;
                return std::nullopt;
            },
        };

        const auto res = text::detail::register_windows_system_default_fonts_with_backend(
            registry,
            loader,
            backend,
            {},
            callbacks
        );
        REQUIRE(res.has_value());
        REQUIRE(res->installed_ui_family);
        REQUIRE(res->has_cjk_coverage);
        REQUIRE(res->resolved_ui_family == "Microsoft YaHei UI");
        REQUIRE(res->fallback_face_count == 2); // Segoe UI + Segoe UI Symbol.
        REQUIRE_FALSE(legacy_cjk_called);

        const auto resolved = registry.resolve({}, loader);
        REQUIRE(resolved.has_value());
        REQUIRE(resolved->faces.size() == 4);
        REQUIRE(resolved->faces[0].get() == face_yahei.get());
        REQUIRE(resolved->faces[1].get() == face_segoe.get());
        REQUIRE(resolved->faces[2].get() == face_symbol.get());
        REQUIRE(resolved->specs.back().resource.value() == resource::builtin_default_font_key);
    }

    SECTION(
        "env override takes priority, legacy CJK fills gap, and duplicate registration is atomic"
    ) {
        text::FontFamilyRegistry registry;
        init_registry(registry);
        const auto face_custom = make_builtin_face_for_test();
        const auto face_legacy_cjk = make_builtin_face_for_test();

        FakeWindowsFontBackend backend;
        backend.desktop_ui_family = "Segoe UI";
        backend.families = {"inter", "segoe ui"};
        backend.on_match =
            [](const std::string_view family,
               const int weight,
               const theme::FontSlant slant) -> std::optional<text::detail::WindowsFontFaceMatch> {
            if (family == "Inter" && weight == 400 && slant == theme::FontSlant::normal) {
                return text::detail::WindowsFontFaceMatch {
                    .file = "C:/Users/dev/AppData/Local/Microsoft/Windows/Fonts/Inter.ttf",
                    .face_index = 0,
                    .family = "Inter",
                    .weight = 400,
                };
            }
            return std::nullopt;
        };

        bool legacy_cjk_called = false;
        text::detail::WindowsSystemFontResolveCallbacks callbacks {
            .load_face = [&](const std::filesystem::path& path, std::uint32_t)
                -> text::FontResult<std::shared_ptr<text::FreeTypeFontFace>> {
                if (path == "C:/Users/dev/AppData/Local/Microsoft/Windows/Fonts/Inter.ttf") {
                    return face_custom;
                }
                if (path == "C:/Windows/Fonts/simsun.ttc") {
                    return face_legacy_cjk;
                }
                return std::unexpected(
                    text::FontError {
                        .code = text::FontErrorCode::invalid_font,
                        .operation = "test.load",
                        .message = "missing",
                    }
                );
            },
            .has_glyph = [&](const text::FreeTypeFontFace& face, const char32_t cp) -> bool {
                return cp < 0x4E00 || &face == face_legacy_cjk.get();
            },
            .find_legacy_cjk = [&]() -> std::optional<std::filesystem::path> {
                legacy_cjk_called = true;
                return std::filesystem::path("C:/Windows/Fonts/simsun.ttc");
            },
        };

        const auto res = text::detail::register_windows_system_default_fonts_with_backend(
            registry,
            loader,
            backend,
            text::SystemFontHint {.ui_raw = "'Inter'"},
            callbacks
        );
        REQUIRE(res.has_value());
        REQUIRE(res->installed_ui_family);
        REQUIRE(res->resolved_ui_family == "Inter");
        REQUIRE(res->has_cjk_coverage);
        REQUIRE(legacy_cjk_called);

        const auto resolved = registry.resolve({}, loader);
        REQUIRE(resolved.has_value());
        REQUIRE(resolved->faces.size() == 3);
        REQUIRE(resolved->faces[0].get() == face_custom.get());
        REQUIRE(resolved->faces[1].get() == face_legacy_cjk.get());
        REQUIRE(resolved->specs.back().resource.value() == resource::builtin_default_font_key);

        // Second registration fails atomically with duplicate_family.
        const auto dup = text::detail::register_windows_system_default_fonts_with_backend(
            registry,
            loader,
            backend,
            text::SystemFontHint {.ui_raw = "Inter"},
            callbacks
        );
        REQUIRE_FALSE(dup.has_value());
        REQUIRE(dup.error().code == text::FontErrorCode::duplicate_family);
        const auto still_ok = registry.resolve({}, loader);
        REQUIRE(still_ok.has_value());
        REQUIRE(still_ok->faces.front().get() == face_custom.get());
    }
}

#if defined(_WIN32)
TEST_CASE(
    "Windows DefaultFontPolicy defaults to DirectWrite system fonts and keeps legacy_builtin deterministic",
    "[app][system-fonts][policy][windows]"
) {
    {
        app::NanApplication app_builtin(
            app::NanApplicationConfig {
                .default_font_policy = app::DefaultFontPolicy::legacy_builtin
            }
        );
        auto& families = app::detail::ApplicationFontAccess::font_families(app_builtin);
        REQUIRE_FALSE(
            families.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
        );
    }

    const auto backend = text::detail::create_runtime_windows_font_backend();
    if (!backend || !backend->available()) {
        SKIP("DirectWrite dwrite.dll is not available on this Windows host");
    }

    app::NanApplication app_default;
    auto& families = app::detail::ApplicationFontAccess::font_families(app_default);
    auto& loader = app::detail::ApplicationFontAccess::font_loader(app_default);
    REQUIRE(
        families.has_family(resource::ResourceKey(std::string(text::system_ui_font_family_key)))
    );
    const auto resolved = families.resolve({}, loader);
    REQUIRE(resolved.has_value());
    REQUIRE(resolved->faces.size() >= 2);
    REQUIRE(resolved->specs.back().resource.value() == resource::builtin_default_font_key);
    const bool covers_latin = std::ranges::any_of(resolved->faces, [](const auto& f) {
        return f->glyph_index(U'A') != 0;
    });
    REQUIRE(covers_latin);
}
#endif
