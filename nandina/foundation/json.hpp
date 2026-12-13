//
// foundation/json — thin wrapper over nlohmann/json.
//
// The project does not carry its own JSON parser: nlohmann/json is vendored as a git
// submodule (`subprojects/nlohmann_json`) and exposed here through a minimal,
// exception-to-`std::expected` bridge so callers can read JSON without spelling the
// third-party type at every call site. Only parsing + error mapping is wrapped;
// callers keep the full `nlohmann::json` value for navigation.
//

#ifndef NANDINA_EXPERIMENT_FOUNDATION_JSON_HPP
#define NANDINA_EXPERIMENT_FOUNDATION_JSON_HPP

#include <nlohmann/json.hpp>

#include <expected>
#include <string>
#include <string_view>

namespace nandina::foundation
{
    /// Parse a complete JSON document. Return syntax and number range errors via `std::expected`
    /// instead of throwing. Raw NUL bytes are invalid, including after a complete value.
    [[nodiscard]] inline auto parse_json(std::string_view text)
        -> std::expected<nlohmann::json, std::string> {
        // The JSON lexer treats a raw NUL as EOF, even in a length-delimited view.
        if (const auto nul = text.find('\0'); nul != std::string_view::npos) {
            return std::unexpected("unexpected NUL at byte " + std::to_string(nul + 1));
        }
        try {
            return nlohmann::json::parse(text);
        }
        catch (const nlohmann::json::out_of_range& error) {
            return std::unexpected(std::string(error.what()));
        }
        catch (const nlohmann::json::parse_error& error) {
            return std::unexpected(std::string(error.what()));
        }
    }
} // namespace nandina::foundation

#endif // NANDINA_EXPERIMENT_FOUNDATION_JSON_HPP
