#include <nandina/app/detail/application_font_access.hpp>
#include <nandina/app/nan_application.hpp>
#include <nandina/app/nan_router.hpp>
#include <nandina/reactive/scope.hpp>
#include <nandina/resource/backends/builtin_backend.hpp>
#include <nandina/resource/backends/memory_backend.hpp>
#include <nandina/resource/build_location.hpp>
#include <nandina/resource/resource.hpp>
#include <nandina/scene/control.hpp>
#include <nandina/text/font_family.hpp>
#include <nandina/text/font_loader.hpp>
#include <nandina/theme/theme_presentation.hpp>
#include <nandina/widget/controls.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <sqlite3.h>

using namespace nandina;

namespace
{
    /// 平台无关的“绝对但不存在”的 HOME：Windows 的 `/nonexistent-home` 不是绝对路径。
    [[nodiscard]] auto nonexistent_home() -> std::filesystem::path {
        return std::filesystem::temp_directory_path() / "nandina-nonexistent-home";
    }

    struct ServiceCapture {
        resource::ResourceManager* resources = nullptr;
    };

    struct ServiceParams {
        ServiceCapture* capture = nullptr;
    };

    class ServicePage final: public app::Page<ServiceParams> {
    public:
        explicit ServicePage(ServiceParams params): Page(params) {}
        [[nodiscard]] auto build(app::PageContext& context) -> widget::View override {
            REQUIRE(context.has_resource_services());
            params().capture->resources = &context.resources();
            return std::make_shared<scene::NanControl>();
        }
    };

    class DefaultStartupPage final: public app::Page<> {
    public:
        DefaultStartupPage() = default;
        [[nodiscard]] auto build(app::PageContext&) -> widget::View override {
            return std::make_shared<scene::NanControl>();
        }
    };

    class RecommendedMainPage final: public app::Page<> {
    public:
        [[nodiscard]] auto build(app::PageContext& context) -> widget::View override {
            auto ui = context.ui();
            return ui.make<widget::Label>("Recommended entry").build();
        }
    };

    static_assert(requires(app::NanApplication& application, app::WindowConfig config) {
        { application.run_page<DefaultStartupPage>(std::move(config)) } -> std::same_as<int>;
    });
    static_assert(
        requires(app::NanApplication& application, app::WindowConfig config, ServiceParams params) {
            { application.run_page<ServicePage>(std::move(config), params) } -> std::same_as<int>;
        }
    );
    static_assert(requires(app::NanApplication& application, app::WindowConfig config) {
        {
            application.run(std::move(config), [](widget::BuildContext& ui) {
                return ui.make<widget::Label>("Hello");
            })
        } -> std::same_as<int>;
    });
    static_assert(requires(app::RunConfig config) {
        {
            app::run(std::move(config), [](widget::BuildContext& ui) {
                return ui.make<widget::Label>("Hello");
            })
        } -> std::same_as<int>;
    });
    static_assert(requires(app::RunConfig config) {
        { app::run<RecommendedMainPage>(std::move(config)) } -> std::same_as<int>;
    });

    [[maybe_unused]] auto
    compile_default_page_runner(app::NanApplication& application, app::WindowConfig config) -> int {
        return application.run_page<DefaultStartupPage>(std::move(config));
    }

    auto deterministic_config() -> app::NanApplicationConfig {
        return app::NanApplicationConfig {
            .default_font_policy = app::DefaultFontPolicy::legacy_builtin,
        };
    }
} // namespace

TEST_CASE("NanApplication always installs builtin resource and font services", "[app][resource]") {
    SECTION("default constructor mounts embedded font resource and keeps embedded fallback") {
        app::NanApplication application;
        auto font = application.resources().require(resource::ResourceKey("fonts/default"));
        REQUIRE(font.has_value());
        REQUIRE(font->resource->storage() == resource::ResourceStorage::embedded_blob);
        auto& families = app::detail::ApplicationFontAccess::font_families(application);
        auto& loader = app::detail::ApplicationFontAccess::font_loader(application);
        auto builtin_family = families.resolve(
            theme::FontRequest {.family = resource::ResourceKey("families/default-ui")},
            loader
        );
        REQUIRE(builtin_family.has_value());
        REQUIRE_FALSE(builtin_family->faces.empty());
        REQUIRE(builtin_family->specs.front().resource == resource::ResourceKey("fonts/default"));

        auto default_family = families.resolve({}, loader);
        REQUIRE(default_family.has_value());
        REQUIRE_FALSE(default_family->faces.empty());
        const bool has_embedded = std::ranges::any_of(default_family->specs, [](const auto& spec) {
            return spec.resource == resource::ResourceKey("fonts/default");
        });
        REQUIRE(has_embedded);
    }

    SECTION("legacy_builtin keeps embedded Latin font at front of default family") {
        app::NanApplication application(deterministic_config());
        auto family =
            app::detail::ApplicationFontAccess::font_families(application)
                .resolve({}, app::detail::ApplicationFontAccess::font_loader(application));
        REQUIRE(family.has_value());
        REQUIRE_FALSE(family->faces.empty());
        REQUIRE(family->specs.front().resource == resource::ResourceKey("fonts/default"));
    }
}

TEST_CASE("functional root views receive BuildContext and concrete nodes", "[app][view]") {
    app::NanApplication application(deterministic_config());
    app::NanRouter router {application.graph(), application.theme_manager()};
    bool received_build_context = false;
    std::shared_ptr<widget::Label> label;
    auto params = app::detail::make_root_view_params([&](widget::BuildContext& ui) {
        received_build_context = true;
        return ui.make<widget::Label>("Functional root").expose(label);
    });

    REQUIRE(router.configure(
        app::Routes {
            app::route<app::detail::RootViewPage>({.address = "root"}),
        }
    ));
    REQUIRE(router.navigation().navigate<app::detail::RootViewPage>(std::move(params)));

    REQUIRE(received_build_context);
    REQUIRE(router.current_address() == "root");
    REQUIRE(router.host()->child_count() == 1);
    REQUIRE(router.host()->get_child(0) == label.get());
}

TEST_CASE("functional root views accept BuildContext-only factories", "[app][view]") {
    app::NanApplication application(deterministic_config());
    app::NanRouter router {application.graph(), application.theme_manager()};
    bool received_build_context = false;
    std::shared_ptr<widget::Button> button;
    auto params = app::detail::make_root_view_params([&](widget::BuildContext& ui) {
        received_build_context = true;
        return ui.make<widget::Button>("Continue").expose(button);
    });

    REQUIRE(router.configure(
        app::Routes {
            app::route<app::detail::RootViewPage>({.address = "root"}),
        }
    ));
    REQUIRE(router.navigation().navigate<app::detail::RootViewPage>(std::move(params)));

    REQUIRE(received_build_context);
    REQUIRE(router.host()->get_child(0) == button.get());
}

TEST_CASE("recommended pages adapt BuildContext onto the existing router", "[app][page]") {
    app::NanApplication application(deterministic_config());
    app::NanRouter router {application.graph(), application.theme_manager()};

    REQUIRE(router.configure(
        app::Routes {
            app::route<RecommendedMainPage>({.address = "recommended-main"}),
        }
    ));
    REQUIRE(router.navigation().navigate<RecommendedMainPage>());

    REQUIRE(router.host()->child_count() == 1);
    REQUIRE(router.current_address() == "recommended-main");
    REQUIRE(router.host()->get_child(0) != nullptr);
}

TEST_CASE("optional font fallback is absent without a project package", "[app][resource][font]") {
    app::NanApplication application(deterministic_config());
    auto registered = text::register_optional_font_fallback(
        app::detail::ApplicationFontAccess::font_families(application),
        application.resources(),
        resource::ResourceKey("families/zh-cn"),
        resource::ResourceKey("fonts/fallback/zh-cn")
    );
    REQUIRE(registered.has_value());
    REQUIRE_FALSE(*registered);
}

TEST_CASE("NanApplication rejects malformed discovered packages", "[app][resource]") {
    const auto root = std::filesystem::temp_directory_path()
        / ("nandina-app-" + resource::ResourceId::random().to_string());
    std::filesystem::create_directories(root / "resources");
    {
        std::ofstream file(root / "resources/resources.db");
        file << "not sqlite";
    }
    REQUIRE_THROWS_AS(
        app::NanApplication(
            app::NanApplicationConfig {
                .application_id = "org.nandina.invalid",
                .executable_path = root / "application",
                .environment = {{"HOME", nonexistent_home().string()}},
                .resource_package = "resources.db",
                .default_font_policy = app::DefaultFontPolicy::legacy_builtin,
            }
        ),
        std::runtime_error
    );
    std::error_code error;
    std::filesystem::remove_all(root, error);
}

namespace
{
    void exec(sqlite3* db, const char* sql) {
        char* message = nullptr;
        const int result = sqlite3_exec(db, sql, nullptr, nullptr, &message);
        if (message) {
            sqlite3_free(message);
        }
        REQUIRE(result == SQLITE_OK);
    }

    void create_package_database(const std::filesystem::path& path) {
        sqlite3* db = nullptr;
        REQUIRE(sqlite3_open(path.string().c_str(), &db) == SQLITE_OK);
        exec(db, "PRAGMA application_id=1312902724; PRAGMA user_version=1;");
        exec(
            db,
            "CREATE TABLE resources("
            "id BLOB PRIMARY KEY, resource_key TEXT NOT NULL UNIQUE, media_type TEXT NOT NULL,"
            "storage INTEGER NOT NULL, data BLOB, external_path TEXT, size INTEGER NOT NULL);"
            "CREATE TABLE aliases(alias TEXT PRIMARY KEY, resource_id BLOB NOT NULL);"
        );
        exec(
            db,
            "INSERT INTO resources VALUES("
            "X'20112233445546778899aabbccddeeff','assets/hello','text/plain',0,"
            "X'68656c6c6f',NULL,5);"
        );
        REQUIRE(sqlite3_close(db) == SQLITE_OK);
    }
} // namespace

TEST_CASE(
    "NanApplication mounts the build-tree package from resource-location.json",
    "[app][resource][d2]"
) {
    const auto root = std::filesystem::temp_directory_path()
        / ("nandina-d2-" + resource::ResourceId::random().to_string());
    std::filesystem::create_directories(root / "resources"); // executable-relative resources root
    std::filesystem::create_directories(root / "build-package"); // the pointed build-tree package

    create_package_database(root / "build-package" / "resources.db");
    {
        std::ofstream metadata(root / "resources" / "resource-location.json");
        metadata << "{\"package_id\":\"org.nandina.d2\",\"package_root\":\""
                 // JSON 字符串里不能出现 Windows 的反斜杠；generic_string() 用 `/`。
                 << (root / "build-package").generic_string()
                 << "\",\"database\":\"resources.db\"}\n";
    }

    // executable_path = root/application => executable-relative root = root/resources,
    // which holds only resource-location.json (no direct resources.db), so the package
    // is reachable only through the build metadata.
    app::NanApplication application(
        app::NanApplicationConfig {
            .application_id = "org.nandina.d2",
            .executable_path = root / "application",
            .environment = {{"HOME", nonexistent_home().string()}},
            .resource_package = "resources.db",
            .default_font_policy = app::DefaultFontPolicy::legacy_builtin,
        }
    );

    const auto hello = application.resources().require(resource::ResourceKey("assets/hello"));
    REQUIRE(hello.has_value());
    REQUIRE(hello->resource->size() == 5);
    REQUIRE(hello->resource->bytes()[0] == 'h');

    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST_CASE(
    "NanApplication resolves relative resource-location.json package_root and falls back when stale",
    "[app][resource][d2]"
) {
    SECTION("relative package_root '.' resolves beside resource-location.json") {
        const auto root = std::filesystem::temp_directory_path()
            / ("nandina-rel-meta-" + resource::ResourceId::random().to_string());
        std::filesystem::create_directories(root / "resources");
        create_package_database(root / "resources" / "resources.db");
        {
            std::ofstream metadata(root / "resources" / "resource-location.json");
            metadata << "{\"format\":1,\"package_id\":\"org.nandina.rel\","
                        "\"package_root\":\".\",\"database\":\"resources.db\"}\n";
        }

        app::NanApplication application(
            app::NanApplicationConfig {
                .application_id = "org.nandina.rel",
                .executable_path = root / "application",
                .environment = {{"HOME", nonexistent_home().string()}},
                .resource_package = "resources.db",
                .default_font_policy = app::DefaultFontPolicy::legacy_builtin,
            }
        );

        const auto hello = application.resources().require(resource::ResourceKey("assets/hello"));
        REQUIRE(hello.has_value());
        REQUIRE(hello->resource->size() == 5);

        std::error_code error;
        std::filesystem::remove_all(root, error);
    }

    SECTION("stale absolute package_root falls back to local sibling resources.db") {
        const auto root = std::filesystem::temp_directory_path()
            / ("nandina-stale-meta-" + resource::ResourceId::random().to_string());
        std::filesystem::create_directories(root / "resources");
        create_package_database(root / "resources" / "resources.db");
        {
            std::ofstream metadata(root / "resources" / "resource-location.json");
            metadata << "{\"format\":1,\"package_id\":\"org.nandina.stale\","
                        "\"package_root\":\"/nonexistent/build-machine/resources\","
                        "\"database\":\"resources.db\"}\n";
        }

        app::NanApplication application(
            app::NanApplicationConfig {
                .application_id = "org.nandina.stale",
                .executable_path = root / "application",
                .environment = {{"HOME", nonexistent_home().string()}},
                .resource_package = "resources.db",
                .default_font_policy = app::DefaultFontPolicy::legacy_builtin,
            }
        );

        const auto hello = application.resources().require(resource::ResourceKey("assets/hello"));
        REQUIRE(hello.has_value());
        REQUIRE(hello->resource->size() == 5);

        std::error_code error;
        std::filesystem::remove_all(root, error);
    }
}

TEST_CASE("automatic package roots retain descending mount priority", "[app][resource][d2]") {
    const auto root = std::filesystem::temp_directory_path()
        / ("nandina-app-priority-" + resource::ResourceId::random().to_string());
    const auto data_home = root / "data";
    const auto application_id = std::string("org.nandina.priority");
    std::filesystem::create_directories(root / "resources");
    std::filesystem::create_directories(data_home / application_id);

    create_package_database(root / "resources" / "resources.db");
    create_package_database(data_home / application_id / "resources.db");
    {
        sqlite3* db = nullptr;
        REQUIRE(
            sqlite3_open((root / "resources" / "resources.db").string().c_str(), &db) == SQLITE_OK
        );
        exec(db, "UPDATE resources SET resource_key='assets/exec';");
        REQUIRE(sqlite3_close(db) == SQLITE_OK);
    }

    app::NanApplication application(
        app::NanApplicationConfig {
            .application_id = application_id,
            .executable_path = root / "application",
            .environment =
                {
                    {"HOME", nonexistent_home().string()},
                    {"XDG_DATA_HOME", data_home.string()},
                },
            .resource_package = "resources.db",
            .default_font_policy = app::DefaultFontPolicy::legacy_builtin,
        }
    );

    const auto discovered = application.resources().require(resource::ResourceKey("assets/hello"));
    REQUIRE(discovered.has_value());
    REQUIRE(
        std::string_view(
            reinterpret_cast<const char*>(discovered->resource->bytes().data()),
            discovered->resource->bytes().size()
        )
        == "hello"
    );

    auto backend = std::make_shared<resource::MemoryBackend>("priority override");
    const std::vector<std::uint8_t> bytes {'p', 'r', 'i', 'o', 'r'};
    const auto inserted = backend->insert(
        resource::ResourceId::random(),
        resource::ResourceKey("assets/hello"),
        "text/plain",
        bytes
    );
    REQUIRE(inserted.has_value());
    application.mount_resource_backend(backend, 1000);

    const auto selected = application.resources().require(resource::ResourceKey("assets/hello"));
    REQUIRE(selected.has_value());
    REQUIRE(
        std::string_view(
            reinterpret_cast<const char*>(selected->resource->bytes().data()),
            selected->resource->bytes().size()
        )
        == "prior"
    );

    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST_CASE(
    "default startup does not discover packages and accepts an injected backend",
    "[app][resource]"
) {
    const auto root = std::filesystem::temp_directory_path()
        / ("nandina-app-default-" + resource::ResourceId::random().to_string());
    std::filesystem::create_directories(root / "resources");
    create_package_database(root / "resources" / "resources.db");

    // 默认 resource_package 为空：即使可执行文件旁有 resources.db 也不自动开包。
    app::NanApplication application(
        app::NanApplicationConfig {
            .application_id = "org.nandina.default",
            .executable_path = root / "application",
            .environment = {{"HOME", nonexistent_home().string()}},
            .default_font_policy = app::DefaultFontPolicy::legacy_builtin,
        }
    );
    REQUIRE_FALSE(
        application.resources().require(resource::ResourceKey("assets/hello")).has_value()
    );

    auto backend = std::make_shared<resource::MemoryBackend>("injected");
    const std::vector<std::uint8_t> bytes {'o', 'k'};
    const auto inserted = backend->insert(
        resource::ResourceId::random(),
        resource::ResourceKey("assets/injected"),
        "text/plain",
        bytes
    );
    REQUIRE(inserted.has_value());
    application.mount_resource_backend(backend);
    const auto found = application.resources().require(resource::ResourceKey("assets/injected"));
    REQUIRE(found.has_value());
    REQUIRE(found->resource->size() == 2);

    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST_CASE(
    "read_build_location_metadata parses, rejects missing, and rejects malformed",
    "[resource][d2]"
) {
    const auto root = std::filesystem::temp_directory_path()
        / ("nandina-d2-meta-" + resource::ResourceId::random().to_string());
    std::filesystem::create_directories(root);

    const auto valid = resource::read_build_location_metadata(root / "resource-location.json");
    REQUIRE_FALSE(valid.has_value()); // missing file

    {
        std::ofstream file(root / "resource-location.json");
        file
            << "{\"package_id\":\"org.nandina.meta\",\"package_root\":\"/tmp/pkg\",\"database\":\"resources.db\"}";
    }
    const auto parsed = resource::read_build_location_metadata(root / "resource-location.json");
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->package_id == "org.nandina.meta");
    REQUIRE(parsed->package_root == std::filesystem::path("/tmp/pkg"));
    REQUIRE(parsed->database == "resources.db");

    {
        std::ofstream file(root / "resource-location.json");
        file << "{not json";
    }
    const auto malformed = resource::read_build_location_metadata(root / "resource-location.json");
    REQUIRE_FALSE(malformed.has_value());

    std::error_code error;
    std::filesystem::remove_all(root, error);
}

TEST_CASE(
    "NanApplication::apply_styles commits theme selection and declarative font families",
    "[app][styles][font]"
) {
    app::NanApplication application(deterministic_config());
    const auto document = theme::parse_style_document(R"toml(
active_theme = "custom"

[themes.custom.palette]
primary = "SteelBlue"

[[fonts.family]]
name = "families/app-custom"
default = true
fallbacks = ["families/app-fallback"]
faces = [{ resource = "fonts/default", weight = 500, slant = "normal" }]

[[fonts.family]]
name = "families/app-fallback"
faces = [{ resource = "fonts/default", weight = 400 }]
)toml");
    REQUIRE(document.has_value());

    const auto applied = application.apply_styles(*document);
    REQUIRE(applied.has_value());
    REQUIRE(application.theme_manager().active_scheme_id() != nullptr);

    const auto resolved_font = app::detail::ApplicationFontAccess::font_families(application)
                                   .resolve(
                                       theme::FontRequest {
                                           .family = resource::ResourceKey("families/app-custom"),
                                           .weight = 500,
                                       },
                                       app::detail::ApplicationFontAccess::font_loader(application)
                                   );
    REQUIRE(resolved_font.has_value());
    CHECK_FALSE(resolved_font->faces.empty());
    REQUIRE_FALSE(resolved_font->specs.empty());
    CHECK(resolved_font->specs.front().resource.value() == resource::builtin_default_font_key);
    CHECK(resolved_font->specs.front().weight == 500);

    // Invalid fallback family in declarative font section surfaces an error through apply_styles.
    const auto bad_fonts_doc = theme::parse_style_document(R"toml(
active_theme = "custom"

[themes.custom.palette]
primary = "SteelBlue"

[[fonts.family]]
name = "families/broken-fallback"
fallbacks = ["families/does-not-exist"]
faces = [{ resource = "fonts/default", weight = 400 }]
)toml");
    REQUIRE(bad_fonts_doc.has_value());
    CHECK_FALSE(application.apply_styles(*bad_fonts_doc).has_value());
}

TEST_CASE(
    "Style changes publish only after both theme and font declarations succeed",
    "[app][styles][font]"
) {
    app::NanApplication application(deterministic_config());
    auto& manager = application.theme_manager();
    auto& fonts = app::detail::ApplicationFontAccess::font_families(application);
    const resource::ResourceKey family("families/article");
    theme::StyleDocument document;
    document.themes.emplace("article", theme::default_theme());
    document.active_theme = "article";
    document.font_families.push_back({
        .family = family,
        .faces = {{.resource = resource::ResourceKey("fonts/default")}},
    });

    const auto selection = manager.selection();
    const auto snapshot = manager.design_system_shared();
    reactive::ReactiveScope scope(application.graph());
    auto& presentation = scope.own<theme::ThemePresentation>(manager, application.graph());
    int notifications = 0;
    auto subscription = presentation.subscribe([&](auto) {
        ++notifications;
        CHECK(fonts.has_family(family));
    });

    SECTION("a missing font fallback leaves the selected theme intact") {
        document.font_families.front().fallbacks.emplace_back("families/missing");
        REQUIRE_FALSE(application.apply_styles(document));
        document.font_families.front().fallbacks.clear();
    }
    SECTION("an unknown theme leaves the font available for registration") {
        document.active_theme = "missing";
        REQUIRE_FALSE(application.apply_styles(document));
        document.active_theme = "article";
    }

    CHECK(manager.selection() == selection);
    CHECK(manager.design_system_shared() == snapshot);
    CHECK_FALSE(fonts.has_family(family));
    CHECK(notifications == 0);

    REQUIRE(application.apply_styles(document));
    CHECK(notifications == 1);
    CHECK(manager.selection() != selection);
}

TEST_CASE(
    "NanApplication registers font families through backend-neutral declarations",
    "[app][resource][font]"
) {
    app::NanApplication application(deterministic_config());

    const resource::ResourceKey font {std::string(resource::builtin_default_font_key)};
    theme::FontFamilyDeclaration fallback_decl {
        .family = resource::ResourceKey("families/public-fallback"),
        .faces = {
            theme::FontFaceDeclaration {
                .resource = font,
                .weight = 400,
            },
        },
    };
    theme::FontFamilyDeclaration primary_decl {
        .family = resource::ResourceKey("families/public-primary"),
        .faces =
            {
                theme::FontFaceDeclaration {
                    .resource = font,
                    .weight = 600,
                },
            },
        .fallbacks = {resource::ResourceKey("families/public-fallback")},
    };

    const std::vector<theme::FontFamilyDeclaration> batch = {fallback_decl, primary_decl};
    REQUIRE(application.register_font_families(batch).has_value());

    const auto resolved = app::detail::ApplicationFontAccess::font_families(application)
                              .resolve(
                                  theme::FontRequest {
                                      .family = resource::ResourceKey("families/public-primary"),
                                      .weight = 600,
                                  },
                                  app::detail::ApplicationFontAccess::font_loader(application)
                              );
    REQUIRE(resolved.has_value());
    CHECK_FALSE(resolved->faces.empty());
    REQUIRE_FALSE(resolved->specs.empty());
    CHECK(resolved->specs.front().resource.value() == resource::builtin_default_font_key);
    CHECK(resolved->specs.front().weight == 600);

    theme::FontFamilyDeclaration single_decl {
        .family = resource::ResourceKey("families/public-single"),
        .faces = {
            theme::FontFaceDeclaration {
                .resource = font,
                .weight = 400,
            },
        },
    };
    REQUIRE(application.register_font_family(single_decl).has_value());

    theme::FontFamilyDeclaration bad_decl {
        .family = resource::ResourceKey("families/public-bad"),
        .faces =
            {
                theme::FontFaceDeclaration {
                    .resource = font,
                    .weight = 400,
                },
            },
        .fallbacks = {resource::ResourceKey("families/missing-fallback")},
    };
    CHECK_FALSE(application.register_font_family(bad_decl).has_value());

    // The failed declaration must not have left a half-registered family behind.
    theme::FontFamilyDeclaration retry = bad_decl;
    retry.fallbacks.clear();
    REQUIRE(application.register_font_family(retry).has_value());
}

TEST_CASE(
    "NanApplication::mount_directory scans local files with key prefix and media types",
    "[app][resource][directory]"
) {
    const auto temp_root = std::filesystem::temp_directory_path()
        / ("nandina_mount_dir_test_" + resource::ResourceId::random().to_string());
    std::filesystem::create_directories(temp_root / "nested");
    std::filesystem::create_directories(temp_root / ".hidden");

    const auto write_bytes = [](const std::filesystem::path& path, const std::string_view data) {
        std::ofstream out(path, std::ios::binary);
        REQUIRE(out.good());
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
    };
    write_bytes(temp_root / "avatar.jpg", "jpeg-bytes");
    write_bytes(temp_root / "nested" / "logo.png", "png-bytes");
    write_bytes(temp_root / "fonts.ttf", "ttf-bytes");
    write_bytes(temp_root / ".hidden" / "secret.txt", "hidden");

    struct Cleanup {
        std::filesystem::path root;
        ~Cleanup() {
            std::error_code ec;
            std::filesystem::remove_all(root, ec);
        }
    } cleanup {temp_root};

    app::NanApplication application(
        app::NanApplicationConfig {.default_font_policy = app::DefaultFontPolicy::legacy_builtin}
    );

    const auto missing = application.mount_directory(temp_root / "does-not-exist", "assets");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().code == resource::ResourceErrorCode::not_found);

    REQUIRE(application.mount_directory(temp_root, "assets").has_value());

    const auto jpg = application.resources().require(resource::ResourceKey("assets/avatar.jpg"));
    REQUIRE(jpg.has_value());
    CHECK(jpg->resource->media_type() == "image/jpeg");
    CHECK(jpg->resource->size() == 10);

    const auto png =
        application.resources().require(resource::ResourceKey("assets/nested/logo.png"));
    REQUIRE(png.has_value());
    CHECK(png->resource->media_type() == "image/png");

    const auto ttf = application.resources().require(resource::ResourceKey("assets/fonts.ttf"));
    REQUIRE(ttf.has_value());
    CHECK(ttf->resource->media_type() == "font/ttf");

    const auto hidden =
        application.resources().find(resource::ResourceKey("assets/.hidden/secret.txt"));
    REQUIRE(hidden.has_value());
    CHECK_FALSE(hidden->has_value());
}
