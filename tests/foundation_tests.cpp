//
// Foundation-layer UTF-8 tests.
//

#include <nandina/foundation/geometry.hpp>
#include <nandina/foundation/json.hpp>
#include <nandina/foundation/nan_logger.hpp>
#include <nandina/foundation/transform2d.hpp>
#include <nandina/foundation/utf8.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace nandina;

namespace
{
    struct LogShutdown {
        ~LogShutdown() {
            log::shutdown();
        }
    };

    [[nodiscard]] auto temporary_log_path() -> std::filesystem::path {
        return std::filesystem::temp_directory_path()
            / ("nandina-logger-"
               + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
               + ".log");
    }

    [[nodiscard]] auto read_file(const std::filesystem::path& path) -> std::string {
        std::ifstream input(path);
        return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    }
} // namespace

TEST_CASE("Logger hides its backend and shares named state", "[foundation][logger]") {
    log::shutdown();
    const LogShutdown shutdown;
    const auto path = temporary_log_path();

    log::initialize({
        .name = "logger-test",
        .level = log::LogLevel::trace,
        .file = path,
    });
    const auto first = log::get("foundation.test");
    const auto second = log::get("foundation.test");
    REQUIRE(first.name() == "foundation.test");
    REQUIRE(first.enabled(log::LogLevel::debug));

    first.set_level(log::LogLevel::error);
    REQUIRE_FALSE(second.enabled(log::LogLevel::warning));
    second.warn("hidden message");
    second.error("visible {}", 42);
    log::info("root message");
    log::flush();

    const auto contents = read_file(path);
    REQUIRE(contents.find("visible 42") != std::string::npos);
    REQUIRE(contents.find("root message") != std::string::npos);
    REQUIRE(contents.find("hidden message") == std::string::npos);

    log::shutdown();
    REQUIRE_FALSE(first.enabled(log::LogLevel::critical));
    REQUIRE_NOTHROW(first.info("inactive handle"));
    std::error_code error;
    std::filesystem::remove(path, error);
}

TEST_CASE("Explicit Logger configuration replaces the implicit default", "[foundation][logger]") {
    log::shutdown();
    const LogShutdown shutdown;
    const auto logger = log::get("foundation.early");
    const auto path = temporary_log_path();

    log::initialize({
        .name = "configured",
        .level = log::LogLevel::debug,
        .file = path,
    });
    logger.debug("configured existing handle");
    log::flush();

    const auto contents = read_file(path);
    REQUIRE(contents.find("configured existing handle") != std::string::npos);

    log::shutdown();
    std::error_code error;
    std::filesystem::remove(path, error);
}

TEST_CASE("Logger rejects invalid configuration", "[foundation][logger]") {
    log::shutdown();
    const LogShutdown shutdown;
    REQUIRE_THROWS_AS(log::initialize({.name = ""}), std::invalid_argument);
    REQUIRE_THROWS_AS(
        log::initialize({.file = temporary_log_path(), .max_file_size = 0}),
        std::invalid_argument
    );
    REQUIRE_THROWS_AS(log::get(""), std::invalid_argument);
}

TEST_CASE("UTF-8 encodes Unicode scalar values", "[foundation][utf8]") {
    REQUIRE(foundation::utf8::encode(U'A') == "A");
    REQUIRE(foundation::utf8::encode(U'中') == "\xE4\xB8\xAD");
    REQUIRE(foundation::utf8::encode(U'🙂') == "\xF0\x9F\x99\x82");
    REQUIRE(foundation::utf8::encode(static_cast<char32_t>(0xD800)) == "\xEF\xBF\xBD");
}

TEST_CASE("UTF-8 helpers preserve codepoint boundaries", "[foundation][utf8]") {
    const std::string text = "A中🙂";

    REQUIRE(foundation::utf8::codepoint_count(text) == 3);
    REQUIRE(foundation::utf8::next_boundary(text, 0) == 1);
    REQUIRE(foundation::utf8::next_boundary(text, 1) == 4);
    REQUIRE(foundation::utf8::next_boundary(text, 4) == 8);
    REQUIRE(foundation::utf8::previous_boundary(text, 8) == 4);
    REQUIRE(foundation::utf8::previous_boundary(text, 4) == 1);
    REQUIRE(foundation::utf8::clamp_boundary(text, 2) == 1);
    REQUIRE(foundation::utf8::byte_offset_for_codepoints(text, 2) == 4);
}

TEST_CASE("UTF-8 decode preserves source byte ranges", "[foundation][utf8]") {
    const std::string text = "A中🙂";
    const auto decoded = foundation::utf8::decode(text);

    REQUIRE(decoded.size() == 3);
    REQUIRE(decoded[0].value == U'A');
    REQUIRE(decoded[0].byte_offset == 0);
    REQUIRE(decoded[0].byte_length == 1);
    REQUIRE(decoded[1].value == U'中');
    REQUIRE(decoded[1].byte_offset == 1);
    REQUIRE(decoded[1].byte_length == 3);
    REQUIRE(decoded[2].value == U'🙂');
    REQUIRE(decoded[2].byte_offset == 4);
    REQUIRE(decoded[2].byte_length == 4);

    const auto malformed = foundation::utf8::decode(
        "\xFF"
        "A"
    );
    REQUIRE(malformed.size() == 2);
    REQUIRE(malformed[0].value == foundation::utf8::replacement_character);
    REQUIRE(malformed[0].byte_length == 1);
    REQUIRE(malformed[1].value == U'A');
}

TEST_CASE("UTF-8 grapheme ranges follow UAX 29 boundaries", "[foundation][utf8][grapheme]") {
    const std::string combining =
        "a\xCC\x81"
        "b";
    const auto combining_ranges = foundation::utf8::grapheme_ranges(combining);
    REQUIRE(combining_ranges.size() == 2);
    REQUIRE(combining_ranges[0].offset == 0);
    REQUIRE(combining_ranges[0].length == 3);
    REQUIRE(combining_ranges[1].offset == 3);

    const std::string emoji_zwj = "👩‍💻";
    const auto emoji_ranges = foundation::utf8::grapheme_ranges(emoji_zwj);
    REQUIRE(emoji_ranges.size() == 1);
    REQUIRE(emoji_ranges.front().length == emoji_zwj.size());

    const std::string flag = "🇨🇳";
    const auto flag_ranges = foundation::utf8::grapheme_ranges(flag);
    REQUIRE(flag_ranges.size() == 1);
    REQUIRE(flag_ranges.front().length == flag.size());
}

TEST_CASE(
    "next_grapheme_boundary agrees with grapheme_ranges at every boundary",
    "[foundation][utf8][grapheme]"
) {
    // 逐簇推进的循环用 next_grapheme_boundary（非分配、只解码到边界），它必须与
    // grapheme_ranges 的分段结果**逐字节一致**，否则换行与 caret 会错位。
    const std::string samples[] = {
        "",
        "a",
        "abc",
        "a\xCC\x81"
        "b", // 组合记号
        "👩‍💻x", // ZWJ 序列
        "🇨🇳🇺🇸", // 区域指示符对
        "中文换行テスト",
        "e\xCC\x81\xCC\x82"
        "f", // 多个组合记号
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA6", // 家庭 ZWJ
    };

    for (const auto& sample: samples) {
        std::vector<std::size_t> expected;
        for (const auto& range: foundation::utf8::grapheme_ranges(sample)) {
            expected.push_back(range.offset);
        }
        expected.push_back(sample.size());

        std::vector<std::size_t> actual;
        for (auto cursor = std::size_t {0}; cursor < sample.size();) {
            actual.push_back(cursor);
            const auto next = foundation::utf8::next_grapheme_boundary(sample, cursor);
            REQUIRE(next > cursor); // 必须前进，否则调用方会死循环
            cursor = next;
        }
        actual.push_back(sample.size());

        REQUIRE(actual == expected);
        REQUIRE(foundation::utf8::next_grapheme_boundary(sample, sample.size()) == sample.size());
        REQUIRE(
            foundation::utf8::next_grapheme_boundary(sample, sample.size() + 7) == sample.size()
        );
    }
}

TEST_CASE("a long grapheme run advances one cluster at a time", "[foundation][utf8][grapheme]") {
    // 逐簇推进曾经是 O(n²)（每次对整段剩余文本重新分段并分配一个 vector）。
    // 这里只断言结构契约：每次调用都前进，并且恰好得到 10000 个簇。
    // 墙钟保护已迁移到 tests/benchmarks/text_performance_benchmark.cpp。
    std::string run;
    run.reserve(30000);
    for (int index = 0; index < 10000; ++index) {
        run += "汉";
    }

    std::size_t clusters = 0;
    for (auto cursor = std::size_t {0}; cursor < run.size();) {
        const auto next = foundation::utf8::next_grapheme_boundary(run, cursor);
        REQUIRE(next > cursor); // 必须前进，否则调用方会死循环
        cursor = next;
        ++clusters;
    }

    REQUIRE(clusters == 10000);
}

TEST_CASE("JSON wrapper parses documents and maps errors", "[foundation][json]") {
    const auto root = foundation::parse_json(
        R"({"format":1,"package_id":"org.nandina.d2","meta":{"ok":true},"items":[1,2]})"
    );
    REQUIRE(root.has_value());
    REQUIRE(root->is_object());
    REQUIRE((*root)["package_id"] == "org.nandina.d2");
    REQUIRE((*root)["meta"]["ok"].get<bool>());
    REQUIRE((*root)["items"].is_array());

    REQUIRE_FALSE(foundation::parse_json(R"({"a":})").has_value());
    REQUIRE_FALSE(foundation::parse_json(R"({"a":1} trailing)").has_value());
    REQUIRE_FALSE(foundation::parse_json(R"(not json)").has_value());
}

TEST_CASE(
    "UTF-8 navigation respects scalar interiors and isolated bytes",
    "[foundation][utf8][regression]"
) {
    namespace utf8 = foundation::utf8;
    const std::string text = "A🙂\x80\xE2\x82";
    CHECK(utf8::next_boundary(text, 2) == 5);
    CHECK(utf8::previous_boundary(text, 4) == 1);
    for (std::size_t i = 5; i < text.size(); ++i) {
        CHECK(utf8::clamp_boundary(text, i) == i);
        CHECK(utf8::previous_boundary(text, i + 1) == i);
    }
}

TEST_CASE("JSON number overflow is a parse result", "[foundation][json][regression]") {
    const auto result = foundation::parse_json("[1e9999]");
    REQUIRE_FALSE(result.has_value());
    CHECK_FALSE(result.error().empty());
}

TEST_CASE("JSON does not stop at a raw NUL", "[foundation][json][regression]") {
    CHECK_FALSE(foundation::parse_json(std::string_view("[]\0{}", 5)));
    const auto escaped = foundation::parse_json(R"("\u0000")");
    REQUIRE(escaped);
    CHECK(*escaped == std::string(1, '\0'));
}

TEST_CASE("Rectangle overlap requires two positive areas", "[foundation][geometry][regression]") {
    const foundation::NanRect box(0, 0, 10, 10);
    for (const auto other:
         {foundation::NanRect(2, 3, 2, 6),
          foundation::NanRect(8, 2, 4, 6),
          foundation::NanRect(std::numeric_limits<float>::quiet_NaN(), 1, 4, 6)})
    {
        CHECK_FALSE(box.intersects(other));
        CHECK_FALSE(other.intersects(box));
        CHECK(box.intersected(other).is_empty());
        CHECK(other.intersected(box).is_empty());
    }
}

TEST_CASE(
    "Scaling collapsed rectangles keeps their coordinates",
    "[foundation][geometry][regression]"
) {
    CHECK(foundation::NanRect::empty().scaled(2) == foundation::NanRect::empty());
    const foundation::NanRect line(3, 1, 3, 4);
    CHECK(line.scaled_from(2, foundation::NanPoint(1, 1)) == foundation::NanRect(5, 1, 5, 7));
}

TEST_CASE(
    "Finite vector lengths survive extreme magnitudes",
    "[foundation][geometry][regression]"
) {
    for (const float scale: {1e-30F, 1e30F}) {
        const foundation::NanPoint point(3 * scale, 4 * scale);
        CHECK(point.length() / scale == Catch::Approx(5.0F));
        CHECK(point.normalized().get_x() == Catch::Approx(0.6F));
    }
    const float high = std::numeric_limits<float>::max();
    CHECK(foundation::NanPoint(high, high).normalized().get_x() == Catch::Approx(std::sqrt(0.5F)));
}

TEST_CASE("Small invertible scales preserve both axes", "[foundation][transform][regression]") {
    const auto transform = foundation::NanTransform2D::from_scale_xy(1e-7F, -1e-7F);
    const foundation::NanPoint point(3, 4);
    const auto mapped = transform.transform_point(point);
    CHECK(transform.inverse_transform_point(mapped).get_x() == Catch::Approx(3.0F));
    CHECK(transform.inverse().transform_point(mapped).get_y() == Catch::Approx(4.0F));
    const auto singular = foundation::NanTransform2D::from_scale_xy(0, 2);
    CHECK(singular.inverse_transform_point(point) == foundation::NanPoint(0, 2));
}
