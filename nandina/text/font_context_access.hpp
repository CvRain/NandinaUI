//
// text/font_context_access — internal factory/access for the opaque FontContext.
//

#ifndef NANDINA_EXPERIMENT_TEXT_FONT_CONTEXT_ACCESS_HPP
#define NANDINA_EXPERIMENT_TEXT_FONT_CONTEXT_ACCESS_HPP

#include "font_context.hpp"
#include "font_pipeline.hpp"

#include <memory>

namespace nandina::text::detail
{

    struct FontContextAccess {
        [[nodiscard]] static auto create(FontPipelineCache& cache) -> std::unique_ptr<FontContext>;
        [[nodiscard]] static auto cache(FontContext& context) -> FontPipelineCache&;
    };

} // namespace nandina::text::detail

#endif // NANDINA_EXPERIMENT_TEXT_FONT_CONTEXT_ACCESS_HPP
