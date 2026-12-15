#ifndef NANDINA_TOOLS_SHA256_HASHER_HPP
#define NANDINA_TOOLS_SHA256_HASHER_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <memory>
#include <string>
#include <string_view>

#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    // clang-format off
    #include <windows.h>
    #include <bcrypt.h>
    // clang-format on
#else
    #include <openssl/evp.h>
#endif

namespace nandina::resource::detail
{
    class Sha256Hasher final {
    public:
        static constexpr std::size_t kDigestSize = 32;
        using Digest = std::array<unsigned char, kDigestSize>;

        Sha256Hasher() = default;
        ~Sha256Hasher() {
            reset();
        }

        Sha256Hasher(const Sha256Hasher&) = delete;
        auto operator=(const Sha256Hasher&) -> Sha256Hasher& = delete;

        Sha256Hasher(Sha256Hasher&& other) noexcept
#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
            :
            alg_(other.alg_),
            hash_(other.hash_)
#else
            :
            context_(other.context_)
#endif
        {
#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
            other.alg_ = nullptr;
            other.hash_ = nullptr;
#else
            other.context_ = nullptr;
#endif
        }

        auto operator=(Sha256Hasher&& other) noexcept -> Sha256Hasher& {
            if (this != &other) {
                reset();
#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
                alg_ = other.alg_;
                hash_ = other.hash_;
                other.alg_ = nullptr;
                other.hash_ = nullptr;
#else
                context_ = other.context_;
                other.context_ = nullptr;
#endif
            }
            return *this;
        }

        [[nodiscard]] static auto create() -> std::expected<Sha256Hasher, std::string> {
            Sha256Hasher hasher;
#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
            if (BCryptOpenAlgorithmProvider(&hasher.alg_, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
            {
                return std::unexpected("cannot open Windows CNG SHA-256 provider");
            }
            if (BCryptCreateHash(hasher.alg_, &hasher.hash_, nullptr, 0, nullptr, 0, 0) < 0) {
                return std::unexpected("cannot initialize SHA-256");
            }
#else
            hasher.context_ = EVP_MD_CTX_new();
            if (!hasher.context_) {
                return std::unexpected("cannot allocate SHA-256 context");
            }
            if (EVP_DigestInit_ex(hasher.context_, EVP_sha256(), nullptr) != 1) {
                return std::unexpected("cannot initialize SHA-256");
            }
#endif
            return hasher;
        }

        [[nodiscard]] auto update(const void* data, std::size_t size) -> bool {
            if (size == 0) {
                return true;
            }
#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
            if (hash_ == nullptr) {
                return false;
            }
            const auto* bytes = static_cast<const unsigned char*>(data);
            constexpr std::size_t kMaxChunk = std::numeric_limits<ULONG>::max();
            while (size > 0) {
                const auto chunk = size > kMaxChunk ? kMaxChunk : size;
                if (BCryptHashData(hash_, const_cast<PUCHAR>(bytes), static_cast<ULONG>(chunk), 0)
                    < 0)
                {
                    return false;
                }
                bytes += chunk;
                size -= chunk;
            }
            return true;
#else
            return context_ != nullptr && EVP_DigestUpdate(context_, data, size) == 1;
#endif
        }

        [[nodiscard]] auto update(const std::string_view value) -> bool {
            return update(value.data(), value.size());
        }

        [[nodiscard]] auto finalize() -> std::expected<Digest, std::string> {
            Digest digest {};
#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
            if (hash_ == nullptr
                || BCryptFinishHash(hash_, digest.data(), static_cast<ULONG>(digest.size()), 0) < 0)
            {
                return std::unexpected("cannot finalize SHA-256");
            }
            return digest;
#else
            std::array<unsigned char, EVP_MAX_MD_SIZE> buffer {};
            unsigned int size = 0;
            if (context_ == nullptr || EVP_DigestFinal_ex(context_, buffer.data(), &size) != 1
                || size != kDigestSize)
            {
                return std::unexpected("cannot finalize SHA-256");
            }
            for (std::size_t i = 0; i < kDigestSize; ++i) {
                digest[i] = buffer[i];
            }
            return digest;
#endif
        }

        [[nodiscard]] static auto to_hex(const Digest& digest) -> std::string {
            constexpr char hex[] = "0123456789abcdef";
            std::string output(digest.size() * 2, '0');
            for (std::size_t i = 0; i < digest.size(); ++i) {
                output[i * 2] = hex[digest[i] >> 4U];
                output[i * 2 + 1] = hex[digest[i] & 0x0fU];
            }
            return output;
        }

    private:
        void reset() noexcept {
#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
            if (hash_ != nullptr) {
                BCryptDestroyHash(hash_);
                hash_ = nullptr;
            }
            if (alg_ != nullptr) {
                BCryptCloseAlgorithmProvider(alg_, 0);
                alg_ = nullptr;
            }
#else
            if (context_ != nullptr) {
                EVP_MD_CTX_free(context_);
                context_ = nullptr;
            }
#endif
        }

#if defined(NANDINA_RESOURCE_SHA256_BCRYPT)
        BCRYPT_ALG_HANDLE alg_ = nullptr;
        BCRYPT_HASH_HANDLE hash_ = nullptr;
#else
        EVP_MD_CTX* context_ = nullptr;
#endif
    };
} // namespace nandina::resource::detail

#endif // NANDINA_TOOLS_SHA256_HASHER_HPP
