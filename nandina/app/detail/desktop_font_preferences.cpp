//
// app/detail/desktop_font_preferences — Linux desktop UI/monospace font preference discovery.
//

#include "desktop_font_preferences.hpp"

#if defined(__linux__)

    #include "linux_system_preferences.hpp"

    #include <algorithm>
    #include <array>
    #include <cctype>
    #include <chrono>
    #include <cstdlib>
    #include <fstream>
    #include <sstream>
    #include <string>
    #include <string_view>
    #include <sys/stat.h>
    #include <unistd.h>

namespace nandina::app::detail
{
    namespace
    {
        constexpr auto kFontQueryTimeout = std::chrono::milliseconds(150);
        constexpr std::size_t kMaxConfigFileBytes = 256U * 1024U;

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

        [[nodiscard]] auto strip_utf8_bom(std::string_view input) -> std::string_view {
            if (input.size() >= 3 && static_cast<unsigned char>(input[0]) == 0xEFU
                && static_cast<unsigned char>(input[1]) == 0xBBU
                && static_cast<unsigned char>(input[2]) == 0xBFU)
            {
                input.remove_prefix(3);
            }
            return input;
        }

        [[nodiscard]] auto clean_command_font_output(std::string_view raw)
            -> std::optional<std::string> {
            // Take first non-empty line, strip matching single/double quotes (gsettings wraps
            // strings in `'...'`).
            while (!raw.empty()) {
                const auto newline = raw.find('\n');
                const auto line =
                    trim(newline == std::string_view::npos ? raw : raw.substr(0, newline));
                if (!line.empty()) {
                    auto value = line;
                    if (value.size() >= 2
                        && ((value.front() == '\'' && value.back() == '\'')
                            || (value.front() == '"' && value.back() == '"')))
                    {
                        value.remove_prefix(1);
                        value.remove_suffix(1);
                        value = trim(value);
                    }
                    if (!value.empty()) {
                        return std::string(value);
                    }
                    return std::nullopt;
                }
                if (newline == std::string_view::npos) {
                    break;
                }
                raw.remove_prefix(newline + 1);
            }
            return std::nullopt;
        }

        [[nodiscard]] auto default_get_env(const std::string_view name)
            -> std::optional<std::string> {
            const std::string key(name);
            const char* value = std::getenv(key.c_str());
            if (value == nullptr || *value == '\0') {
                return std::nullopt;
            }
            return std::string(value);
        }

        [[nodiscard]] auto default_read_small_file(const std::filesystem::path& path)
            -> std::optional<std::string> {
            struct stat info {};
            if (::stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0
                || static_cast<std::size_t>(info.st_size) > kMaxConfigFileBytes)
            {
                return std::nullopt;
            }
            std::ifstream stream(path, std::ios::binary);
            if (!stream.is_open()) {
                return std::nullopt;
            }
            std::ostringstream buffer;
            buffer << stream.rdbuf();
            return buffer.str();
        }

        [[nodiscard]] auto default_run_command(const std::initializer_list<std::string_view> cmd)
            -> std::optional<std::string> {
            return read_command_output_with_timeout(cmd, kFontQueryTimeout);
        }

        [[nodiscard]] auto has_live_session_dbus(
            const std::function<std::optional<std::string>(std::string_view)>& get_env
        ) -> bool {
            if (get_env("DBUS_SESSION_BUS_ADDRESS").has_value()) {
                return true;
            }
            if (const auto runtime_dir = get_env("XDG_RUNTIME_DIR")) {
                struct stat info {};
                const auto bus_path = std::filesystem::path(*runtime_dir) / "bus";
                if (::stat(bus_path.c_str(), &info) == 0 && S_ISSOCK(info.st_mode)) {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] auto has_dconf_user_db(const std::filesystem::path& config_home) -> bool {
            if (config_home.empty()) {
                return false;
            }
            struct stat info {};
            const auto db = config_home / "dconf" / "user";
            return ::stat(db.c_str(), &info) == 0 && S_ISREG(info.st_mode);
        }

        [[nodiscard]] auto resolve_config_home(
            const std::function<std::optional<std::string>(std::string_view)>& get_env
        ) -> std::filesystem::path {
            if (const auto xdg = get_env("XDG_CONFIG_HOME"); xdg && !xdg->empty()) {
                return std::filesystem::path(*xdg);
            }
            if (const auto home = get_env("HOME"); home && !home->empty()) {
                return std::filesystem::path(*home) / ".config";
            }
            return {};
        }

        [[nodiscard]] auto normalize_desktop_token(std::string_view token) -> std::string {
            // Some sessions expose a full xsessions path or a .desktop suffix; normalize to a
            // bare lower-case desktop token before classification.
            if (const auto slash = token.find_last_of('/'); slash != std::string_view::npos) {
                token.remove_prefix(slash + 1);
            }
            auto lower = ascii_lower(token);
            if (lower.ends_with(".desktop")) {
                lower.resize(lower.size() - 8);
            }
            return lower;
        }

        [[nodiscard]] auto classify_token(const std::string_view lower)
            -> std::optional<LinuxDesktopKind> {
            if (lower.empty()) {
                return std::nullopt;
            }
            constexpr std::array<std::string_view, 3> kKdeTokens = {
                "kde",
                "plasma",
                "plasmawayland",
            };
            if (std::ranges::find(kKdeTokens, lower) != kKdeTokens.end()) {
                return LinuxDesktopKind::kde_plasma;
            }

            constexpr std::array<std::string_view, 14> kGnomeGtkTokens = {
                "gnome",
                "gnome-classic",
                "gnome-flashback",
                "gnome-wayland",
                "gnome-xorg",
                "ubuntu",
                "cinnamon",
                "x-cinnamon",
                "mate",
                "pantheon",
                "budgie",
                "budgie-desktop",
                "xfce",
                "lxde",
            };
            if (std::ranges::find(kGnomeGtkTokens, lower) != kGnomeGtkTokens.end()) {
                return LinuxDesktopKind::gnome_gtk;
            }

            constexpr std::array<std::string_view, 16> kPureWmTokens = {
                "hyprland",
                "niri",
                "sway",
                "i3",
                "river",
                "wayfire",
                "bspwm",
                "dwm",
                "openbox",
                "awesome",
                "qtile",
                "xmonad",
                "herbstluftwm",
                "wlroots",
                "labwc",
                "mangowc",
            };
            if (std::ranges::find(kPureWmTokens, lower) != kPureWmTokens.end()) {
                return LinuxDesktopKind::pure_wm;
            }
            return std::nullopt;
        }
    } // namespace

    auto classify_linux_desktop(
        const std::string_view xdg_current_desktop,
        const std::string_view desktop_session
    ) -> LinuxDesktopKind {
        const auto scan_colon_list = [](std::string_view value) -> std::optional<LinuxDesktopKind> {
            std::optional<LinuxDesktopKind> fallback_wm;
            while (!value.empty()) {
                const auto colon = value.find(':');
                const auto part =
                    trim(colon == std::string_view::npos ? value : value.substr(0, colon));
                if (!part.empty()) {
                    const auto lower = normalize_desktop_token(part);
                    if (const auto kind = classify_token(lower)) {
                        if (*kind == LinuxDesktopKind::kde_plasma
                            || *kind == LinuxDesktopKind::gnome_gtk)
                        {
                            return *kind;
                        }
                        if (!fallback_wm) {
                            fallback_wm = *kind;
                        }
                    }
                }
                if (colon == std::string_view::npos) {
                    break;
                }
                value.remove_prefix(colon + 1);
            }
            return fallback_wm;
        };

        if (const auto from_xdg = scan_colon_list(xdg_current_desktop)) {
            return *from_xdg;
        }
        if (const auto from_session = scan_colon_list(desktop_session)) {
            return *from_session;
        }
        return LinuxDesktopKind::unknown;
    }

    auto parse_gtk_font_name_ini(std::string_view ini_text) -> std::optional<std::string> {
        ini_text = strip_utf8_bom(ini_text);
        std::string current_section;
        std::optional<std::string> font_name;

        while (!ini_text.empty()) {
            const auto newline = ini_text.find('\n');
            auto line =
                trim(newline == std::string_view::npos ? ini_text : ini_text.substr(0, newline));
            if (newline == std::string_view::npos) {
                ini_text = {};
            }
            else {
                ini_text.remove_prefix(newline + 1);
            }

            if (line.empty() || line.front() == '#' || line.front() == ';') {
                continue;
            }
            if (line.front() == '[' && line.back() == ']' && line.size() >= 2) {
                current_section = ascii_lower(trim(line.substr(1, line.size() - 2)));
                continue;
            }
            if (current_section != "settings") {
                continue;
            }
            const auto equals = line.find('=');
            if (equals == std::string_view::npos) {
                continue;
            }
            const auto key = ascii_lower(trim(line.substr(0, equals)));
            if (key == "gtk-font-name") {
                const auto value = trim(line.substr(equals + 1));
                if (!value.empty()) {
                    font_name = std::string(value);
                }
            }
        }
        return font_name;
    }

    auto parse_kde_globals_fonts(std::string_view ini_text) -> KdeGlobalsFonts {
        ini_text = strip_utf8_bom(ini_text);
        std::string current_section;
        KdeGlobalsFonts result {};

        while (!ini_text.empty()) {
            const auto newline = ini_text.find('\n');
            auto line =
                trim(newline == std::string_view::npos ? ini_text : ini_text.substr(0, newline));
            if (newline == std::string_view::npos) {
                ini_text = {};
            }
            else {
                ini_text.remove_prefix(newline + 1);
            }

            if (line.empty() || line.front() == '#' || line.front() == ';') {
                continue;
            }
            if (line.front() == '[' && line.back() == ']' && line.size() >= 2) {
                current_section = ascii_lower(trim(line.substr(1, line.size() - 2)));
                continue;
            }
            if (current_section != "general") {
                continue;
            }
            const auto equals = line.find('=');
            if (equals == std::string_view::npos) {
                continue;
            }
            const auto key = ascii_lower(trim(line.substr(0, equals)));
            const auto value = trim(line.substr(equals + 1));
            if (value.empty()) {
                continue;
            }
            if (key == "font") {
                result.ui_font = std::string(value);
            }
            else if (key == "fixed") {
                result.mono_font = std::string(value);
            }
        }
        return result;
    }

    auto query_linux_desktop_font_preferences(const DesktopFontQueryHooks& hooks)
        -> DesktopFontPreferences {
        const auto get_env = hooks.get_env ? hooks.get_env : default_get_env;
        const bool custom_command = static_cast<bool>(hooks.run_command);
        const auto run_command = hooks.run_command ? hooks.run_command : default_run_command;
        const auto read_file = hooks.read_file ? hooks.read_file : default_read_small_file;

        DesktopFontPreferences prefs {};
        const auto xdg = get_env("XDG_CURRENT_DESKTOP").value_or("");
        const auto session = get_env("DESKTOP_SESSION").value_or("");
        const auto session_desktop = get_env("XDG_SESSION_DESKTOP").value_or("");
        prefs.desktop = classify_linux_desktop(xdg, session);
        if (prefs.desktop == LinuxDesktopKind::unknown && !session_desktop.empty()) {
            prefs.desktop = classify_linux_desktop(xdg, session_desktop);
        }

        // 0. Explicit escape hatches override DE discovery cleanly.
        if (const auto env_ui = get_env("NANDINA_FONT_FAMILY")) {
            if (const auto cleaned = clean_command_font_output(*env_ui)) {
                prefs.ui_font_raw = *cleaned;
                prefs.ui_source = "env";
            }
        }
        if (const auto env_mono = get_env("NANDINA_MONO_FONT_FAMILY")) {
            if (const auto cleaned = clean_command_font_output(*env_mono)) {
                prefs.mono_font_raw = *cleaned;
                prefs.mono_source = "env";
            }
        }
        if (prefs.ui_font_raw.has_value() && prefs.mono_font_raw.has_value()) {
            return prefs;
        }

        const auto config_home = resolve_config_home(get_env);

        if (prefs.desktop == LinuxDesktopKind::gnome_gtk) {
            const bool can_query_gsettings =
                custom_command || has_live_session_dbus(get_env) || has_dconf_user_db(config_home);
            if (can_query_gsettings) {
                if (!prefs.ui_font_raw) {
                    if (const auto out = run_command(
                            {"gsettings", "get", "org.gnome.desktop.interface", "font-name"}
                        ))
                    {
                        if (const auto cleaned = clean_command_font_output(*out)) {
                            prefs.ui_font_raw = *cleaned;
                            prefs.ui_source = "gsettings";
                        }
                    }
                }
                if (!prefs.mono_font_raw) {
                    if (const auto out = run_command(
                            {"gsettings",
                             "get",
                             "org.gnome.desktop.interface",
                             "monospace-font-name"}
                        ))
                    {
                        if (const auto cleaned = clean_command_font_output(*out)) {
                            prefs.mono_font_raw = *cleaned;
                            prefs.mono_source = "gsettings";
                        }
                    }
                }
            }
            // GTK INI fallback when gsettings failed or returned nothing.
            if (!prefs.ui_font_raw && !config_home.empty()) {
                for (const auto& relative:
                     {std::filesystem::path("gtk-4.0") / "settings.ini",
                      std::filesystem::path("gtk-3.0") / "settings.ini"})
                {
                    if (const auto content = read_file(config_home / relative)) {
                        if (const auto parsed = parse_gtk_font_name_ini(*content)) {
                            prefs.ui_font_raw = *parsed;
                            prefs.ui_source = "gtk-ini";
                            break;
                        }
                    }
                }
            }
        }
        else if (prefs.desktop == LinuxDesktopKind::kde_plasma) {
            // KDE Plasma: kreadconfig6 -> kreadconfig5 -> kdeglobals (never gsettings).
            for (const std::string_view tool: {"kreadconfig6", "kreadconfig5"}) {
                if (!prefs.ui_font_raw) {
                    if (const auto out = run_command(
                            {tool, "--file", "kdeglobals", "--group", "General", "--key", "font"}
                        ))
                    {
                        if (const auto cleaned = clean_command_font_output(*out)) {
                            prefs.ui_font_raw = *cleaned;
                            prefs.ui_source = std::string(tool);
                            prefs.ui_is_qt_format = true;
                        }
                    }
                }
                if (!prefs.mono_font_raw) {
                    if (const auto out = run_command(
                            {tool, "--file", "kdeglobals", "--group", "General", "--key", "fixed"}
                        ))
                    {
                        if (const auto cleaned = clean_command_font_output(*out)) {
                            prefs.mono_font_raw = *cleaned;
                            prefs.mono_source = std::string(tool);
                            prefs.mono_is_qt_format = true;
                        }
                    }
                }
                if (prefs.ui_font_raw && prefs.mono_font_raw) {
                    break;
                }
            }
            if ((!prefs.ui_font_raw || !prefs.mono_font_raw) && !config_home.empty()) {
                if (const auto content = read_file(config_home / "kdeglobals")) {
                    const auto parsed = parse_kde_globals_fonts(*content);
                    if (!prefs.ui_font_raw && parsed.ui_font) {
                        prefs.ui_font_raw = *parsed.ui_font;
                        prefs.ui_source = "kdeglobals";
                        prefs.ui_is_qt_format = true;
                    }
                    if (!prefs.mono_font_raw && parsed.mono_font) {
                        prefs.mono_font_raw = *parsed.mono_font;
                        prefs.mono_source = "kdeglobals";
                        prefs.mono_is_qt_format = true;
                    }
                }
            }
        }
        // Pure WM & unknown: deliberately skip DE config files and fall straight through to
        // Fontconfig (`sans-serif` / `monospace`).

        if (prefs.ui_source.empty()) {
            prefs.ui_source = "fontconfig";
        }
        if (prefs.mono_source.empty()) {
            prefs.mono_source = "fontconfig";
        }
        return prefs;
    }
} // namespace nandina::app::detail

#endif // __linux__
