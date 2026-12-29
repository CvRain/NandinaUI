//
// text/glyph_atlas — CPU glyph packing and render-device texture bridge.
//

#ifndef NANDINA_EXPERIMENT_TEXT_GLYPH_ATLAS_HPP
#define NANDINA_EXPERIMENT_TEXT_GLYPH_ATLAS_HPP

#include "../foundation/geometry.hpp"
#include "../foundation/nandina_color.hpp"
#include "../render/render_device.hpp"
#include "font_face.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

namespace nandina::text
{

    struct GlyphAtlasEntry {
        char32_t codepoint = 0;
        float pixel_size = 0.0F;
        std::uint8_t subpixel_x = 0;
        GlyphMetrics metrics;
        foundation::NanRect pixel_bounds;
    };

    class GlyphAtlas {
    public:
        explicit GlyphAtlas(
            std::shared_ptr<FreeTypeFontFace> face,
            int width = 512,
            int height = 512,
            int padding = 1,
            int max_dimension = kMaxDimension,
            FontSynthesis synthesis = {}
        );

        [[nodiscard]] auto cache(char32_t codepoint, float pixel_size, std::uint8_t subpixel_x = 0)
            -> const GlyphAtlasEntry&;
        [[nodiscard]] auto
        cache_glyph(std::uint32_t glyph_index, float pixel_size, std::uint8_t subpixel_x = 0)
            -> const GlyphAtlasEntry&;
        [[nodiscard]] auto
        find(char32_t codepoint, float pixel_size, std::uint8_t subpixel_x = 0) const
            -> const GlyphAtlasEntry*;
        [[nodiscard]] auto
        find_glyph(std::uint32_t glyph_index, float pixel_size, std::uint8_t subpixel_x = 0) const
            -> const GlyphAtlasEntry*;

        [[nodiscard]] auto width() const -> int;
        [[nodiscard]] auto height() const -> int;
        [[nodiscard]] auto revision() const -> std::uint64_t;
        [[nodiscard]] auto pixels() const -> std::span<const std::uint8_t>;
        [[nodiscard]] auto face() const -> const FreeTypeFontFace&;

        /// 自上次 `consume_dirty_bounds()` 以来被写入的区域（并集）。
        /// 没有新内容时返回一个无效矩形。
        [[nodiscard]] auto dirty_bounds() const -> foundation::NanRect;

        /// 取出并清空脏区域。调用方必须**先**用它完成上传再清空——清空之后图集
        /// 就不记得这些像素还没上到 GPU。
        [[nodiscard]] auto consume_dirty_bounds() -> foundation::NanRect;

        /// 图集尺寸上限。初始尺寸由构造函数给出，写满后按需翻倍到此上限：
        /// 一张 4096² 的 8 位图集是 16 MB CPU 内存（每面约 80 MB 估算显存），
        /// 再大就不划算了。超过它放不下的字形会被跳过而不是抛异常。
        static constexpr int kMaxDimension = 4096;

    private:
        struct Key {
            std::uint32_t glyph_index = 0;
            std::uint32_t pixel_size = 0;
            std::uint8_t subpixel_x = 0;

            auto operator==(const Key&) const -> bool = default;
        };

        struct KeyHash {
            [[nodiscard]] auto operator()(const Key& key) const noexcept -> std::size_t;
        };

        [[nodiscard]] static auto
        key_for(std::uint32_t glyph_index, float pixel_size, std::uint8_t subpixel_x = 0) -> Key;
        [[nodiscard]] auto allocate(int width, int height) -> foundation::NanRect;
        void mark_dirty(const foundation::NanRect& bounds);

        /// 按需把图集扩容到至少 required_width × required_height。已有像素按新行距
        /// 重排保留，所以已缓存字形的 `pixel_bounds` 依旧有效（扩容只加宽/加高，不重排）。
        /// 超过 `kMaxDimension` 或分配失败时返回 false。
        [[nodiscard]] auto grow_to_fit(int required_width, int required_height) -> bool;
        [[nodiscard]] auto resize(int width, int height) -> bool;

        std::shared_ptr<FreeTypeFontFace> face_;
        int width_ = 0;
        int height_ = 0;
        int padding_ = 0;
        /// Synthetic bold/oblique are constant for one atlas: the FontPipeline cache keys
        /// pipelines by (family, weight, slant), so each style owns its own atlases.
        FontSynthesis synthesis_ {};
        int cursor_x_ = 0;
        int cursor_y_ = 0;
        int row_height_ = 0;
        /// 扩容上限；默认 kMaxDimension，可按应用需要在构造时收紧或放宽。
        int max_dimension_ = kMaxDimension;
        std::uint64_t revision_ = 0;
        /// 脏矩形的并集用整数边界累计：图集打包是顺序游标，一次布局里新写入的
        /// 字形往往分布在一条带上，按并集上传仍然远小于整张图集。
        bool dirty_ = false;
        int dirty_left_ = 0;
        int dirty_top_ = 0;
        int dirty_right_ = 0;
        int dirty_bottom_ = 0;
        std::vector<std::uint8_t> pixels_;
        std::unordered_map<Key, GlyphAtlasEntry, KeyHash> entries_;
    };

    class GlyphAtlasTexture {
    public:
        /// The device and atlas must outlive this texture bridge.
        GlyphAtlasTexture(render::IRenderDevice& device, GlyphAtlas& atlas);
        ~GlyphAtlasTexture();

        GlyphAtlasTexture(const GlyphAtlasTexture&) = delete;
        auto operator=(const GlyphAtlasTexture&) -> GlyphAtlasTexture& = delete;

        void sync();
        void draw(
            const GlyphAtlasEntry& glyph,
            foundation::NanPoint baseline_origin,
            foundation::NanColor color,
            float screen_to_physical = 1.0F
        );

        [[nodiscard]] auto handle() const -> render::TextureHandle;
        [[nodiscard]] auto uploaded_revision() const -> std::uint64_t;
        [[nodiscard]] auto atlas() const -> const GlyphAtlas&;

    private:
        /// 图集扩容后纹理尺寸必须跟着变：销毁旧纹理、按新尺寸重建并整张上传。
        void rebuild();

        render::IRenderDevice& device_;
        std::weak_ptr<const void> device_alive_;
        GlyphAtlas& atlas_;
        render::TextureHandle texture_;
        std::uint64_t uploaded_revision_ = 0;
        int uploaded_width_ = 0;
        int uploaded_height_ = 0;
    };

} // namespace nandina::text

#endif // NANDINA_EXPERIMENT_TEXT_GLYPH_ATLAS_HPP
