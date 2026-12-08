#include "font_context.hpp"

#include "font_context_access.hpp"
#include "font_pipeline.hpp"

#include <memory>
#include <utility>

namespace nandina::text
{
    struct FontContext::Impl {
        FontPipelineCache* cache = nullptr;
    };

    FontContext::FontContext(std::unique_ptr<Impl> impl): impl_(std::move(impl)) {}

    FontContext::~FontContext() = default;

    namespace detail
    {
        auto FontContextAccess::create(FontPipelineCache& cache) -> std::unique_ptr<FontContext> {
            auto impl = std::make_unique<FontContext::Impl>();
            impl->cache = &cache;
            return std::unique_ptr<FontContext>(new FontContext(std::move(impl)));
        }

        auto FontContextAccess::cache(FontContext& context) -> FontPipelineCache& {
            return *context.impl_->cache;
        }
    } // namespace detail
} // namespace nandina::text
