//
// text/font_context — framework-owned opaque handle for font pipeline propagation.
//

#ifndef NANDINA_EXPERIMENT_TEXT_FONT_CONTEXT_HPP
#define NANDINA_EXPERIMENT_TEXT_FONT_CONTEXT_HPP

#include <memory>

namespace nandina::text::detail
{
    struct FontContextAccess;
} // namespace nandina::text::detail

namespace nandina::text
{

    /**
     * Opaque font pipeline context propagated through the public scene/widget tree.
     *
     * The framework creates the concrete implementation from its experimental font pipeline
     * cache; authors only forward or override the `apply_font_context()` hook. Keeping the
     * cache type out of this header keeps FreeType/HarfBuzz/GlyphAtlas implementation details
     * out of the 1.0 public surface.
     */
    class FontContext final {
    public:
        FontContext(const FontContext&) = delete;
        auto operator=(const FontContext&) -> FontContext& = delete;
        ~FontContext();

    private:
        friend struct detail::FontContextAccess;
        struct Impl;

        explicit FontContext(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> impl_;
    };

} // namespace nandina::text

#endif // NANDINA_EXPERIMENT_TEXT_FONT_CONTEXT_HPP
