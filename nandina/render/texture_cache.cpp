#include "texture_cache.hpp"

#include "../resource/resource_manager.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

namespace nandina::render
{
    namespace
    {
        [[nodiscard]] auto estimate_rgba_bytes(const NanSize size) noexcept -> std::size_t {
            const float width = size.get_width();
            const float height = size.get_height();
            if (!std::isfinite(width) || !std::isfinite(height) || width <= 0.0F || height <= 0.0F)
            {
                return 0;
            }
            const long double bytes =
                static_cast<long double>(width) * static_cast<long double>(height) * 4.0L;
            if (bytes >= static_cast<long double>(std::numeric_limits<std::size_t>::max())) {
                return std::numeric_limits<std::size_t>::max();
            }
            return static_cast<std::size_t>(bytes);
        }

        [[nodiscard]] auto same_options(const ImageLoadOptions& lhs, const ImageLoadOptions& rhs)
            -> bool {
            return lhs.crop == rhs.crop && lhs.resize == rhs.resize && lhs.tint == rhs.tint;
        }

        [[nodiscard]] auto decoded_byte_size(const DecodedImage& decoded) noexcept -> std::size_t {
            return decoded.rgba.size();
        }

        /// 文件扩展名 → 媒体类型。服务路径要先按媒体类型校验再解码。
        [[nodiscard]] auto media_type_for_path(const std::string_view path) -> std::string_view {
            const auto dot = path.find_last_of('.');
            if (dot == std::string_view::npos) {
                return {};
            }
            const auto extension = path.substr(dot);
            if (extension == ".png")
                return "image/png";
            if (extension == ".jpg" || extension == ".jpeg")
                return "image/jpeg";
            if (extension == ".bmp")
                return "image/bmp";
            if (extension == ".gif")
                return "image/gif";
            if (extension == ".tga")
                return "image/tga";
            return {};
        }
    } // namespace

    CachedTexture::CachedTexture(
        IRenderDevice& device,
        const TextureHandle handle,
        const NanSize size
    ) noexcept:
        device_(&device),
        device_alive_(device.lifetime_token()),
        handle_(handle),
        size_(size),
        estimated_bytes_(estimate_rgba_bytes(size)) {}

    CachedTexture::~CachedTexture() {
        if (device_ != nullptr && handle_ && !device_alive_.expired()) {
            device_->destroy_texture(handle_);
        }
    }

    auto CachedTexture::handle() const noexcept -> TextureHandle {
        return handle_;
    }

    auto CachedTexture::size() const noexcept -> NanSize {
        return size_;
    }

    auto CachedTexture::estimated_bytes() const noexcept -> std::size_t {
        return estimated_bytes_;
    }

    TextureCache::TextureCache(
        IRenderDevice& device,
        const TextureCacheLimits limits,
        TextureCacheAsyncServices async
    ):
        device_(&device),
        limits_(limits),
        async_(std::move(async)) {}

    TextureCache::~TextureCache() {
        alive_->store(false, std::memory_order_release);
        pending_.clear();
        clear();
    }

    auto TextureCache::load_file(const std::string_view path, const ImageLoadOptions& options)
        -> std::shared_ptr<CachedTexture> {
        if (path.empty()) {
            return {};
        }
        const Key key {
            .kind = SourceKind::file,
            .source = std::string(path),
            .media_type = {},
            .options = options,
        };
        if (auto cached = find(key)) {
            retain(key, cached);
            return cached;
        }
        if (can_upload_decoded()) {
            const auto media_type = media_type_for_path(path);
            std::ifstream input {std::string(path), std::ios::binary};
            std::vector<std::uint8_t> bytes;
            if (input && !media_type.empty()) {
                bytes.assign(
                    std::istreambuf_iterator<char>(input),
                    std::istreambuf_iterator<char>()
                );
            }
            if (!bytes.empty()) {
                const auto decoded = async_.decoder->decode_memory(bytes, media_type, options);
                if (decoded.valid()) {
                    const auto handle =
                        device_->create_rgba_texture(decoded.width, decoded.height, decoded.rgba);
                    if (handle) {
                        auto texture = std::make_shared<CachedTexture>(
                            *device_,
                            handle,
                            NanSize {
                                static_cast<float>(decoded.width),
                                static_cast<float>(decoded.height),
                            }
                        );
                        index(key, texture);
                        retain(key, texture);
                        return texture;
                    }
                }
            }
            // 服务路径失败不是"悄悄换路"的理由：设备不声明 direct load 就直接失败。
            if (!device_->supports_direct_image_loading()) {
                return {};
            }
        }
        if (!device_->supports_direct_image_loading()) {
            return {};
        }
        const auto handle = device_->load_texture_from_file(path, options);
        if (!handle) {
            return {};
        }
        auto texture =
            std::make_shared<CachedTexture>(*device_, handle, device_->texture_size(handle));
        index(key, texture);
        retain(key, texture);
        return texture;
    }

    auto TextureCache::load_memory(
        const std::string_view cache_key,
        const std::span<const std::uint8_t> bytes,
        const std::string_view media_type,
        const ImageLoadOptions& options
    ) -> std::shared_ptr<CachedTexture> {
        if (cache_key.empty() || bytes.empty() || media_type.empty()) {
            return {};
        }
        const Key key {
            .kind = SourceKind::memory,
            .source = std::string(cache_key),
            .media_type = std::string(media_type),
            .options = options,
        };
        if (auto cached = find(key)) {
            retain(key, cached);
            return cached;
        }
        if (can_upload_decoded()) {
            const auto decoded = async_.decoder->decode_memory(bytes, media_type, options);
            if (decoded.valid()) {
                const auto handle =
                    device_->create_rgba_texture(decoded.width, decoded.height, decoded.rgba);
                if (handle) {
                    auto texture = std::make_shared<CachedTexture>(
                        *device_,
                        handle,
                        NanSize {
                            static_cast<float>(decoded.width),
                            static_cast<float>(decoded.height),
                        }
                    );
                    index(key, texture);
                    retain(key, texture);
                    return texture;
                }
            }
            if (!device_->supports_direct_image_loading()) {
                return {};
            }
        }
        if (!device_->supports_direct_image_loading()) {
            return {};
        }
        const auto handle = device_->load_texture_from_memory(bytes, media_type, options);
        if (!handle) {
            return {};
        }
        auto texture =
            std::make_shared<CachedTexture>(*device_, handle, device_->texture_size(handle));
        index(key, texture);
        retain(key, texture);
        return texture;
    }

    auto TextureCache::load_resolved(
        const resource::ResolvedResource& resolved,
        const ImageLoadOptions& options
    ) -> std::shared_ptr<CachedTexture> {
        if (!resolved.resource) {
            return {};
        }
        const auto bytes = resolved.resource->bytes();
        const auto media_type = resolved.resource->media_type();
        if (bytes.empty() || !media_type.starts_with("image/")) {
            return {};
        }
        const auto cacheable = resource::is_snapshot(resolved.consistency);
        const auto key = resource_key(resolved, options);
        if (cacheable) {
            if (auto cached = find(key)) {
                retain(key, cached);
                return cached;
            }
        }
        if (can_upload_decoded()) {
            const auto decoded = async_.decoder->decode_memory(bytes, media_type, options);
            if (decoded.valid()) {
                const auto handle =
                    device_->create_rgba_texture(decoded.width, decoded.height, decoded.rgba);
                if (handle) {
                    auto texture = std::make_shared<CachedTexture>(
                        *device_,
                        handle,
                        NanSize {
                            static_cast<float>(decoded.width),
                            static_cast<float>(decoded.height),
                        }
                    );
                    if (cacheable) {
                        index(key, texture);
                        retain(key, texture);
                    }
                    return texture;
                }
            }
            if (!device_->supports_direct_image_loading()) {
                return {};
            }
        }
        if (!device_->supports_direct_image_loading()) {
            return {};
        }
        const auto handle = device_->load_texture_from_memory(bytes, media_type, options);
        if (!handle) {
            return {};
        }
        auto texture =
            std::make_shared<CachedTexture>(*device_, handle, device_->texture_size(handle));
        if (cacheable) {
            index(key, texture);
            retain(key, texture);
        }
        return texture;
    }

    auto TextureCache::load_memory_async(
        const std::string_view cache_key,
        std::shared_ptr<const void> bytes_owner,
        const std::span<const std::uint8_t> bytes,
        const std::string_view media_type,
        const ImageLoadOptions& options,
        AsyncCompletion completion,
        const int priority
    ) -> bool {
        if (!supports_async_loading() || cache_key.empty() || !bytes_owner || bytes.empty()
            || media_type.empty() || !completion)
        {
            return false;
        }
        Key key {
            .kind = SourceKind::memory,
            .source = std::string(cache_key),
            .media_type = std::string(media_type),
            .options = options,
        };
        if (auto cached = find(key)) {
            retain(key, cached);
            completion(std::move(cached));
            return true;
        }
        if (auto* pending = find_pending(key)) {
            pending->priority = std::min(pending->priority, priority);
            pending->completions.push_back(std::move(completion));
            return true;
        }
        auto decoder = async_.decoder;
        const auto attempts = async_.max_load_attempts;
        PendingEntry entry {
            .key = key,
            .completions = {},
            .load = std::make_shared<std::move_only_function<DecodeResult()>>(
                [decoder = std::move(decoder),
                 bytes_owner = std::move(bytes_owner),
                 bytes,
                 media_type = std::string(media_type),
                 options,
                 attempts]() mutable -> DecodeResult {
                    (void)bytes_owner;
                    for (std::size_t attempt = 0; attempt < attempts; ++attempt) {
                        auto decoded = decoder->decode_memory(bytes, media_type, options);
                        if (decoded.valid()) {
                            return DecodeResult {
                                .decoded = std::move(decoded),
                                .resolved = std::nullopt,
                            };
                        }
                    }
                    return DecodeResult {};
                }
            ),
            .encoded_bytes = bytes.size(),
            .submitted = false,
            .priority = priority,
        };
        entry.completions.push_back(std::move(completion));
        pending_.push_back(std::move(entry));
        drain_pending();
        return true;
    }

    auto TextureCache::supports_async_loading() const noexcept -> bool {
        return static_cast<bool>(async_) && async_.max_concurrent_decodes > 0
            && async_.max_load_attempts > 0;
    }

    auto TextureCache::can_decode() const noexcept -> bool {
        return async_.decoder != nullptr;
    }

    auto TextureCache::can_upload_decoded() const noexcept -> bool {
        return can_decode() && device_ != nullptr && device_->supports_rgba_texture_upload();
    }

    auto TextureCache::load_resource_async(
        resource::ResourceManager& resources,
        resource::ResourceKey key,
        const ImageLoadOptions& options,
        AsyncCompletion completion,
        const int priority
    ) -> bool {
        if (!supports_async_loading() || !completion) {
            return false;
        }
        // 解析前只知道逻辑 key；pending 去重按域 + key + options，最终缓存键在后台解析后取得。
        const Key request_key {
            .kind = SourceKind::resource,
            .source = std::string(key.value()),
            .media_type = {},
            .options = options,
            .resource = {.domain = resources.domain()},
        };
        if (auto* pending = find_pending(request_key)) {
            pending->priority = std::min(pending->priority, priority);
            pending->completions.push_back(std::move(completion));
            return true;
        }
        const auto attempts = async_.max_load_attempts;
        PendingEntry entry {
            .key = request_key,
            .completions = {},
            .resolve = std::make_shared<
                std::move_only_function<std::optional<resource::ResolvedResource>()>>(
                [&resources, domain = request_key.resource.domain, key, attempts]()
                    -> std::optional<resource::ResolvedResource> {
                    // 排队期间管理器可能已转移或替换域，不能用新域解析旧请求。
                    if (domain.expired() || resources.domain() != domain) {
                        return std::nullopt;
                    }
                    for (std::size_t attempt = 0; attempt < attempts; ++attempt) {
                        auto loaded = resources.require(key);
                        if (loaded && loaded->resource
                            && loaded->resource->media_type().starts_with("image/"))
                        {
                            return std::optional<resource::ResolvedResource> {std::move(*loaded)};
                        }
                    }
                    return std::nullopt;
                }
            ),
            .encoded_bytes = 0,
            .submitted = false,
            .priority = priority,
        };
        entry.completions.push_back(std::move(completion));
        pending_.push_back(std::move(entry));
        drain_pending();
        return true;
    }

    auto TextureCache::find_pending(const Key& key) -> PendingEntry* {
        const auto found = std::ranges::find_if(pending_, [&key](const PendingEntry& entry) {
            return same_key(entry.key, key);
        });
        return found != pending_.end() ? &*found : nullptr;
    }

    auto TextureCache::submit_pending(PendingEntry& entry) -> PendingSubmitResult {
        if (entry.submitted) {
            return PendingSubmitResult::submitted;
        }
        if (inflight_decodes_ >= async_.max_concurrent_decodes) {
            return PendingSubmitResult::blocked;
        }
        if (async_.max_inflight_encoded_bytes != 0 && inflight_encoded_bytes_ != 0
            && entry.encoded_bytes > async_.max_inflight_encoded_bytes
                    - std::min(inflight_encoded_bytes_, async_.max_inflight_encoded_bytes))
        {
            return PendingSubmitResult::blocked;
        }
        if (async_.max_ready_upload_bytes != 0
            && ready_upload_bytes_ >= async_.max_ready_upload_bytes)
        {
            return PendingSubmitResult::blocked;
        }
        entry.submitted = true;
        ++inflight_decodes_;
        inflight_encoded_bytes_ += entry.encoded_bytes;

        auto post_ui = async_.post_ui;
        const auto alive = std::weak_ptr<std::atomic_bool>(alive_);
        const auto generation = generation_;
        auto* cache = this;
        auto key = entry.key;
        bool submitted = false;
        if (entry.resolve) {
            auto resolve = entry.resolve;
            submitted = async_.submit_background([resolve = std::move(resolve),
                                                  post_ui = std::move(post_ui),
                                                  alive,
                                                  cache,
                                                  generation,
                                                  key = std::move(key)]() mutable {
                const auto guard = alive.lock();
                if (!guard || !guard->load(std::memory_order_acquire)) {
                    return;
                }
                auto resolved = (*resolve)();
                if (!guard->load(std::memory_order_acquire)) {
                    return;
                }
                (void)post_ui([alive,
                               cache,
                               key = std::move(key),
                               resolved = std::move(resolved),
                               generation]() mutable {
                    const auto current = alive.lock();
                    if (!current || !current->load(std::memory_order_acquire)) {
                        return;
                    }
                    cache->resolve_finished(std::move(key), std::move(resolved), generation);
                });
            });
        }
        else {
            auto load = entry.load;
            submitted = async_.submit_background([load = std::move(load),
                                                  post_ui = std::move(post_ui),
                                                  alive,
                                                  cache,
                                                  generation,
                                                  key = std::move(key)]() mutable {
                const auto guard = alive.lock();
                if (!guard || !guard->load(std::memory_order_acquire)) {
                    return;
                }
                auto decoded = (*load)();
                if (!guard->load(std::memory_order_acquire)) {
                    return;
                }
                (void)post_ui([alive,
                               cache,
                               key = std::move(key),
                               decoded = std::move(decoded),
                               generation]() mutable {
                    const auto current = alive.lock();
                    if (!current || !current->load(std::memory_order_acquire)) {
                        return;
                    }
                    cache->finish_async(std::move(key), std::move(decoded), generation);
                });
            });
        }
        if (!submitted) {
            entry.submitted = false;
            --inflight_decodes_;
            inflight_encoded_bytes_ -= entry.encoded_bytes;
            return PendingSubmitResult::rejected;
        }
        return PendingSubmitResult::submitted;
    }

    void TextureCache::drain_pending() {
        // C5.6：按优先级（低值 = 更可见/更近）排序，保证可见图片先提交解码。
        std::ranges::stable_sort(pending_, std::less<> {}, &PendingEntry::priority);
        std::vector<std::vector<AsyncCompletion>> rejected;
        for (auto entry = pending_.begin(); entry != pending_.end();) {
            if (submit_pending(*entry) == PendingSubmitResult::rejected) {
                rejected.push_back(std::move(entry->completions));
                entry = pending_.erase(entry);
            }
            else {
                ++entry;
            }
        }
        for (auto& completions: rejected) {
            for (auto& completion: completions) {
                completion({});
            }
        }
    }

    void TextureCache::clear() {
        ++generation_;
        pending_.clear();
        ready_uploads_.clear();
        inflight_decodes_ = 0;
        inflight_encoded_bytes_ = 0;
        ready_upload_bytes_ = 0;
        uploads_this_frame_ = 0;
        index_.clear();
        retained_.clear();
        retained_bytes_ = 0;
    }

    auto TextureCache::retained_entries() const noexcept -> std::size_t {
        return retained_.size();
    }

    auto TextureCache::retained_bytes() const noexcept -> std::size_t {
        return retained_bytes_;
    }

    auto TextureCache::find(const Key& key) -> std::shared_ptr<CachedTexture> {
        prune_expired();
        const auto found = std::ranges::find_if(index_, [&key](const IndexedEntry& entry) {
            return same_key(entry.key, key);
        });
        return found != index_.end() ? found->texture.lock() : nullptr;
    }

    void TextureCache::index(Key key, const std::shared_ptr<CachedTexture>& texture) {
        index_.push_back(IndexedEntry {.key = std::move(key), .texture = texture});
    }

    void TextureCache::retain(const Key& key, std::shared_ptr<CachedTexture> texture) {
        for (auto it = retained_.begin(); it != retained_.end(); ++it) {
            if (same_key(it->key, key)) {
                retained_bytes_ -= it->texture->estimated_bytes();
                retained_.erase(it);
                break;
            }
        }
        retained_bytes_ += texture->estimated_bytes();
        retained_.push_front(RetainedEntry {.key = key, .texture = std::move(texture)});
        trim();
    }

    void TextureCache::trim() {
        sweep_expired();
        while (!retained_.empty()
               && (retained_.size() > limits_.max_retained_entries
                   || retained_bytes_ > limits_.max_retained_bytes))
        {
            retained_bytes_ -= retained_.back().texture->estimated_bytes();
            retained_.pop_back();
        }
        prune_expired();
    }

    void TextureCache::sweep_expired() {
        std::erase_if(index_, [](const IndexedEntry& entry) {
            if (entry.texture.expired()) {
                return true;
            }
            return entry.key.kind == SourceKind::resource && entry.key.resource.domain.expired();
        });
        for (auto entry = retained_.begin(); entry != retained_.end();) {
            if (entry->key.kind == SourceKind::resource && entry->key.resource.domain.expired()) {
                retained_bytes_ -= entry->texture->estimated_bytes();
                entry = retained_.erase(entry);
            }
            else {
                ++entry;
            }
        }
    }

    void TextureCache::invalidate(const resource::ResolvedResource& reference) {
        const auto identity = resource::scope_identity(reference);
        std::erase_if(index_, [&identity](const IndexedEntry& entry) {
            return entry.key.kind == SourceKind::resource && entry.key.resource == identity;
        });
        for (auto entry = retained_.begin(); entry != retained_.end();) {
            if (entry->key.kind == SourceKind::resource && entry->key.resource == identity) {
                retained_bytes_ -= entry->texture->estimated_bytes();
                entry = retained_.erase(entry);
            }
            else {
                ++entry;
            }
        }
    }

    void TextureCache::prune_expired() {
        std::erase_if(index_, [](const IndexedEntry& entry) { return entry.texture.expired(); });
    }

    void TextureCache::begin_frame() {
        sweep_expired();
        uploads_this_frame_ = 0;
        drain_uploads();
        drain_pending();
    }

    auto TextureCache::has_pending_uploads() const noexcept -> bool {
        return !ready_uploads_.empty();
    }

    void TextureCache::drain_uploads() {
        const auto budget = async_.max_uploads_per_frame;
        while (!ready_uploads_.empty() && (budget == 0 || uploads_this_frame_ < budget)) {
            auto ready = std::move(ready_uploads_.front());
            ready_uploads_.pop_front();
            ready_upload_bytes_ -= ready.decoded_bytes;
            if (ready.generation != generation_) {
                continue;
            }
            // 跨帧等待期间，同一作用域可能已经被同步加载。
            auto texture = ready.cacheable ? find(ready.key) : nullptr;
            if (texture) {
                retain(ready.key, texture);
            }
            else if (ready.decoded.valid()) {
                ++uploads_this_frame_;
                const auto handle = device_->create_rgba_texture(
                    ready.decoded.width,
                    ready.decoded.height,
                    ready.decoded.rgba
                );
                if (handle) {
                    texture = std::make_shared<CachedTexture>(
                        *device_,
                        handle,
                        NanSize(
                            static_cast<float>(ready.decoded.width),
                            static_cast<float>(ready.decoded.height)
                        )
                    );
                    if (ready.cacheable) {
                        index(ready.key, texture);
                        retain(ready.key, texture);
                    }
                }
            }
            for (auto& completion: ready.completions) {
                completion(texture);
            }
        }
    }

    void TextureCache::resolve_finished(
        Key request_key,
        std::optional<resource::ResolvedResource> resolved,
        const std::uint64_t generation
    ) {
        if (generation != generation_)
            return;
        const auto pending =
            std::ranges::find_if(pending_, [&request_key](const PendingEntry& entry) {
                return same_key(entry.key, request_key);
            });
        if (pending == pending_.end())
            return;
        if (pending->submitted) {
            --inflight_decodes_;
            inflight_encoded_bytes_ -= pending->encoded_bytes;
        }
        pending->submitted = false;
        pending->encoded_bytes = 0;

        const auto finish_without_texture = [this, &pending]() {
            auto completions = std::move(pending->completions);
            pending_.erase(pending);
            for (auto& completion: completions) {
                completion({});
            }
            drain_pending();
        };
        if (!resolved || !resolved->resource
            || !resolved->resource->media_type().starts_with("image/"))
        {
            finish_without_texture();
            return;
        }

        const auto final_key = resource_key(*resolved, request_key.options);
        if (resource::is_snapshot(resolved->consistency)) {
            if (auto cached = find(final_key)) {
                retain(final_key, cached);
                auto completions = std::move(pending->completions);
                pending_.erase(pending);
                for (auto& completion: completions) {
                    completion(cached);
                }
                drain_pending();
                return;
            }
        }

        auto decoder = async_.decoder;
        const auto attempts = async_.max_load_attempts;
        const auto options = request_key.options;
        pending->encoded_bytes = resolved->resource->size();
        pending->resolve.reset();
        pending->load = std::make_shared<std::move_only_function<DecodeResult()>>(
            [decoder = std::move(decoder),
             resolved = std::move(*resolved),
             options,
             attempts]() mutable -> DecodeResult {
                for (std::size_t attempt = 0; attempt < attempts; ++attempt) {
                    auto decoded = decoder->decode_memory(
                        resolved.resource->bytes(),
                        resolved.resource->media_type(),
                        options
                    );
                    if (decoded.valid()) {
                        return DecodeResult {
                            .decoded = std::move(decoded),
                            .resolved = std::move(resolved),
                        };
                    }
                }
                return DecodeResult {
                    .decoded = {},
                    .resolved = std::move(resolved),
                };
            }
        );
        drain_pending();
    }

    void TextureCache::finish_async(
        Key request_key,
        DecodeResult result,
        const std::uint64_t generation
    ) {
        if (generation != generation_)
            return;
        const auto pending =
            std::ranges::find_if(pending_, [&request_key](const PendingEntry& entry) {
                return same_key(entry.key, request_key);
            });
        if (pending == pending_.end())
            return;
        if (pending->submitted) {
            --inflight_decodes_;
            inflight_encoded_bytes_ -= pending->encoded_bytes;
        }
        auto completions = std::move(pending->completions);
        pending_.erase(pending);

        auto final_key = request_key;
        auto cacheable = true;
        if (result.resolved) {
            final_key = resource_key(*result.resolved, request_key.options);
            cacheable = resource::is_snapshot(result.resolved->consistency);
            if (cacheable) {
                if (auto cached = find(final_key)) {
                    retain(final_key, cached);
                    for (auto& completion: completions) {
                        completion(cached);
                    }
                    drain_pending();
                    return;
                }
            }
        }

        const auto decoded_bytes = decoded_byte_size(result.decoded);
        ready_uploads_.push_back(
            ReadyUpload {
                .key = std::move(final_key),
                .decoded = std::move(result.decoded),
                .decoded_bytes = decoded_bytes,
                .generation = generation,
                .completions = std::move(completions),
                .cacheable = cacheable,
            }
        );
        ready_upload_bytes_ += ready_uploads_.back().decoded_bytes;

        drain_uploads();
        drain_pending();
    }

    auto TextureCache::same_key(const Key& lhs, const Key& rhs) -> bool {
        if (lhs.kind != rhs.kind) {
            return false;
        }
        if (lhs.kind == SourceKind::resource) {
            return lhs.resource == rhs.resource && lhs.source == rhs.source
                && same_options(lhs.options, rhs.options);
        }
        return lhs.source == rhs.source && lhs.media_type == rhs.media_type
            && same_options(lhs.options, rhs.options);
    }

    auto TextureCache::resource_key(
        const resource::ResolvedResource& resolved,
        const ImageLoadOptions& options
    ) -> Key {
        return {
            .kind = SourceKind::resource,
            .source = {},
            .media_type = std::string(resolved.resource->media_type()),
            .options = options,
            .resource = resource::scope_identity(resolved),
        };
    }
} // namespace nandina::render
