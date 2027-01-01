#include "directory_backend.hpp"
#include "../file_resource_stream.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <vector>

namespace nandina::resource
{
    class DirectoryBackend::Impl {
    public:
        DirectoryBackendOptions options;
        std::map<ResourceId, DirectoryResource> ids;
        std::map<ResourceKey, ResourceId> keys;
        std::map<ResourceKey, ResourceId> aliases;
        // 目录内容可在管理器之外被改写；后端没有发布入口，因此代次恒为初始值 0，
        // 结果一律标记为非快照，不得仅凭作用域键进入共享内容缓存。
        PublishGeneration generation;

        [[nodiscard]] auto snapshot(std::optional<ResourceHandle> resource) const
            -> ResourceSnapshot {
            return {generation, ResourceConsistency::non_snapshot, std::move(resource)};
        }
        [[nodiscard]] auto stream_snapshot(std::optional<ResourceStreamHandle> stream) const
            -> ResourceStreamSnapshot {
            return {generation, ResourceConsistency::non_snapshot, std::move(stream)};
        }

        [[nodiscard]] auto load(const DirectoryResource& entry) const -> ResourceSnapshotLookup {
            const auto path = options.root / entry.relative_path;
            std::error_code error;
            if (!options.allow_symlinks && std::filesystem::is_symlink(path, error)) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::io_error,
                        "directory.load",
                        "resource path is a symlink"
                    }
                );
            }
            const auto size = std::filesystem::file_size(path, error);
            if (error) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::io_error,
                        "directory.load",
                        "resource file cannot be read"
                    }
                );
            }
            if (size > options.max_resource_size) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::size_limit_exceeded,
                        "directory.load",
                        "resource exceeds configured size limit"
                    }
                );
            }
            if (entry.expected_size && size != *entry.expected_size) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::integrity_error,
                        "directory.load",
                        "resource size does not match manifest"
                    }
                );
            }
            std::ifstream stream(path, std::ios::binary);
            if (!stream) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::io_error,
                        "directory.load",
                        "resource file cannot be opened"
                    }
                );
            }
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
            if (size > 0
                && !stream.read(
                    reinterpret_cast<char*>(bytes.data()),
                    static_cast<std::streamsize>(size)
                ))
            {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::io_error,
                        "directory.load",
                        "resource file read failed"
                    }
                );
            }
            return snapshot(
                std::make_shared<const Resource>(
                    entry.id,
                    entry.key,
                    entry.media_type,
                    ResourceStorage::external_file,
                    std::move(bytes)
                )
            );
        }

        [[nodiscard]] auto stream(const DirectoryResource& entry) const
            -> ResourceStreamSnapshotLookup {
            const auto path = options.root / entry.relative_path;
            std::error_code error;
            if (!options.allow_symlinks && std::filesystem::is_symlink(path, error)) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::io_error,
                        "directory.stream",
                        "resource path is a symlink"
                    }
                );
            }
            const auto size = std::filesystem::file_size(path, error);
            if (error) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::io_error,
                        "directory.stream",
                        "resource file cannot be read"
                    }
                );
            }
            if (size > options.max_stream_size) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::size_limit_exceeded,
                        "directory.stream",
                        "resource exceeds configured stream size limit"
                    }
                );
            }
            if (entry.expected_size && size != *entry.expected_size) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::integrity_error,
                        "directory.stream",
                        "resource size does not match manifest"
                    }
                );
            }
            auto opened = open_file_resource_stream({
                .id = entry.id,
                .key = entry.key,
                .media_type = entry.media_type,
                .path = path,
                .declared_size = size,
            });
            if (!opened) {
                return std::unexpected(opened.error());
            }
            return stream_snapshot(*opened);
        }
    };

    DirectoryBackend::DirectoryBackend(std::unique_ptr<Impl> impl): impl_(std::move(impl)) {}
    DirectoryBackend::~DirectoryBackend() = default;

    namespace
    {
        [[nodiscard]] auto has_hidden_component(const std::filesystem::path& relative) -> bool {
            for (const auto& part: relative) {
                const auto name = part.generic_string();
                if (!name.empty() && name.front() == '.') {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] auto ascii_lowercase(std::string_view text) -> std::string {
            std::string result(text.size(), '\0');
            std::ranges::transform(text, result.begin(), [](const unsigned char ch) {
                return static_cast<char>(std::tolower(ch));
            });
            return result;
        }

        [[nodiscard]] auto detect_media_type(const std::filesystem::path& path) -> std::string {
            const auto ext = ascii_lowercase(path.extension().generic_string());
            if (ext == ".png") {
                return "image/png";
            }
            if (ext == ".jpg" || ext == ".jpeg") {
                return "image/jpeg";
            }
            if (ext == ".webp") {
                return "image/webp";
            }
            if (ext == ".bmp") {
                return "image/bmp";
            }
            if (ext == ".gif") {
                return "image/gif";
            }
            if (ext == ".svg") {
                return "image/svg+xml";
            }
            if (ext == ".ttf") {
                return "font/ttf";
            }
            if (ext == ".otf") {
                return "font/otf";
            }
            if (ext == ".ttc") {
                return "font/collection";
            }
            if (ext == ".woff2") {
                return "font/woff2";
            }
            if (ext == ".toml") {
                return "application/toml";
            }
            if (ext == ".json") {
                return "application/json";
            }
            if (ext == ".txt" || ext == ".md") {
                return "text/plain";
            }
            return "application/octet-stream";
        }

        [[nodiscard]] auto trim_slashes(std::string_view text) -> std::string_view {
            while (!text.empty() && text.front() == '/') {
                text.remove_prefix(1);
            }
            while (!text.empty() && text.back() == '/') {
                text.remove_suffix(1);
            }
            return text;
        }
    } // namespace

    auto DirectoryBackend::open_directory(std::filesystem::path root, DirectoryScanOptions options)
        -> ResourceResult<std::shared_ptr<DirectoryBackend>> {
        if (root.empty()) {
            return std::unexpected(
                ResourceError {
                    ResourceErrorCode::invalid_configuration,
                    "directory.open_directory",
                    "directory root is empty"
                }
            );
        }
        std::error_code ec;
        if (!std::filesystem::exists(root, ec) || ec) {
            return std::unexpected(
                ResourceError {
                    ResourceErrorCode::not_found,
                    "directory.open_directory",
                    "resource directory does not exist: " + root.generic_string()
                }
            );
        }
        if (!std::filesystem::is_directory(root, ec) || ec) {
            return std::unexpected(
                ResourceError {
                    ResourceErrorCode::invalid_configuration,
                    "directory.open_directory",
                    "resource root is not a directory: " + root.generic_string()
                }
            );
        }

        const auto prefix = trim_slashes(options.key_prefix);
        std::vector<std::filesystem::path> relative_files;
        const auto iter_opts = options.allow_symlinks
            ? std::filesystem::directory_options::follow_directory_symlink
            : std::filesystem::directory_options::none;
        std::filesystem::recursive_directory_iterator iter(root, iter_opts, ec);
        if (ec) {
            return std::unexpected(
                ResourceError {
                    ResourceErrorCode::io_error,
                    "directory.open_directory",
                    "failed to scan resource directory: " + ec.message()
                }
            );
        }
        for (const auto end = std::filesystem::recursive_directory_iterator {}; iter != end;
             iter.increment(ec))
        {
            if (ec) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::io_error,
                        "directory.open_directory",
                        "failed while scanning resource directory: " + ec.message()
                    }
                );
            }
            const auto& entry = *iter;
            const auto relative = entry.path().lexically_relative(root);
            if (relative.empty()) {
                continue;
            }
            if (!options.include_hidden && has_hidden_component(relative)) {
                if (entry.is_directory(ec)) {
                    iter.disable_recursion_pending();
                }
                continue;
            }
            if (!options.allow_symlinks && entry.is_symlink(ec)) {
                if (entry.is_directory(ec)) {
                    iter.disable_recursion_pending();
                }
                continue;
            }
            if (!entry.is_regular_file(ec) || ec) {
                ec.clear();
                continue;
            }
            relative_files.push_back(relative);
        }

        std::ranges::sort(
            relative_files,
            [](const std::filesystem::path& a, const std::filesystem::path& b) {
                return a.generic_string() < b.generic_string();
            }
        );

        std::vector<DirectoryResource> manifest;
        manifest.reserve(relative_files.size());
        for (const auto& relative: relative_files) {
            const auto rel_text = relative.generic_string();
            const std::string logical =
                prefix.empty() ? rel_text : (std::string(prefix) + "/" + rel_text);
            const auto parsed_key = ResourceKey::parse(logical);
            if (!parsed_key) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::invalid_configuration,
                        "directory.open_directory",
                        "scanned file cannot form a valid resource key: " + logical
                    }
                );
            }
            manifest.push_back(
                DirectoryResource {
                    .id = ResourceId::random(),
                    .key = *parsed_key,
                    .relative_path = relative,
                    .media_type = detect_media_type(relative),
                }
            );
        }

        return open(
            DirectoryBackendOptions {
                .name = std::move(options.name),
                .root = std::move(root),
                .resources = std::move(manifest),
                .max_resource_size = options.max_resource_size,
                .max_stream_size = options.max_stream_size,
                .allow_symlinks = options.allow_symlinks,
            }
        );
    }

    auto DirectoryBackend::open(DirectoryBackendOptions options)
        -> ResourceResult<std::shared_ptr<DirectoryBackend>> {
        if (options.root.empty() || options.max_resource_size == 0 || options.max_stream_size == 0)
        {
            return std::unexpected(
                ResourceError {
                    ResourceErrorCode::invalid_configuration,
                    "directory.open",
                    "invalid root or size limit"
                }
            );
        }
        auto impl = std::make_unique<Impl>();
        impl->options = std::move(options);
        for (const auto& entry: impl->options.resources) {
            if (entry.id.is_nil() || entry.relative_path.empty()
                || entry.relative_path.is_absolute())
            {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::invalid_configuration,
                        "directory.open",
                        "invalid manifest entry"
                    }
                );
            }
            for (const auto& part: entry.relative_path) {
                if (part == ".." || part == ".") {
                    return std::unexpected(
                        ResourceError {
                            ResourceErrorCode::invalid_configuration,
                            "directory.open",
                            "resource path contains traversal"
                        }
                    );
                }
            }
            if (impl->ids.contains(entry.id)) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::duplicate_id,
                        "directory.open",
                        "duplicate manifest id"
                    }
                );
            }
            if (impl->aliases.contains(entry.key)) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::alias_conflict,
                        "directory.open",
                        "resource key collides with an alias"
                    }
                );
            }
            if (impl->keys.contains(entry.key)) {
                return std::unexpected(
                    ResourceError {
                        ResourceErrorCode::duplicate_key,
                        "directory.open",
                        "duplicate manifest key"
                    }
                );
            }
            impl->ids.emplace(entry.id, entry);
            impl->keys.emplace(entry.key, entry.id);
            for (const auto& alias: entry.aliases) {
                if (impl->keys.contains(alias) || !impl->aliases.emplace(alias, entry.id).second) {
                    return std::unexpected(
                        ResourceError {
                            ResourceErrorCode::alias_conflict,
                            "directory.open",
                            "duplicate manifest alias"
                        }
                    );
                }
            }
        }
        return std::shared_ptr<DirectoryBackend>(new DirectoryBackend(std::move(impl)));
    }

    auto DirectoryBackend::name() const noexcept -> std::string_view {
        return impl_->options.name;
    }
    auto DirectoryBackend::find(const ResourceKey& key) const -> ResourceSnapshotLookup {
        auto canonical = impl_->keys.find(key);
        if (canonical != impl_->keys.end()) {
            return impl_->load(impl_->ids.at(canonical->second));
        }
        const auto alias = impl_->aliases.find(key);
        return alias == impl_->aliases.end() ? ResourceSnapshotLookup(impl_->snapshot(std::nullopt))
                                             : impl_->load(impl_->ids.at(alias->second));
    }
    auto DirectoryBackend::find(const ResourceId id) const -> ResourceSnapshotLookup {
        const auto found = impl_->ids.find(id);
        return found == impl_->ids.end() ? ResourceSnapshotLookup(impl_->snapshot(std::nullopt))
                                         : impl_->load(found->second);
    }
    auto DirectoryBackend::open_stream(const ResourceKey& key) const
        -> ResourceStreamSnapshotLookup {
        auto canonical = impl_->keys.find(key);
        if (canonical != impl_->keys.end()) {
            return impl_->stream(impl_->ids.at(canonical->second));
        }
        const auto alias = impl_->aliases.find(key);
        return alias == impl_->aliases.end()
            ? ResourceStreamSnapshotLookup(impl_->stream_snapshot(std::nullopt))
            : impl_->stream(impl_->ids.at(alias->second));
    }
    auto DirectoryBackend::open_stream(const ResourceId id) const -> ResourceStreamSnapshotLookup {
        const auto found = impl_->ids.find(id);
        return found == impl_->ids.end()
            ? ResourceStreamSnapshotLookup(impl_->stream_snapshot(std::nullopt))
            : impl_->stream(found->second);
    }
} // namespace nandina::resource
