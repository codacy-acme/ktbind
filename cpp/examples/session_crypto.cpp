// Native counterpart of SessionCrypto.kt: signs payloads with the RSA identity key and
// agrees on session keys with ephemeral P-256 keys, using the OpenSSL 3 EVP API.
#include <openssl/evp.h>
#include <openssl/obj_mac.h>
#include <memory>
#include <stdexcept>
#include <vector>

namespace ktbind_crypto {

struct PkeyDeleter {
    void operator()(EVP_PKEY* key) const { EVP_PKEY_free(key); }
};
struct PkeyCtxDeleter {
    void operator()(EVP_PKEY_CTX* ctx) const { EVP_PKEY_CTX_free(ctx); }
};
struct MdCtxDeleter {
    void operator()(EVP_MD_CTX* ctx) const { EVP_MD_CTX_free(ctx); }
};

using Pkey = std::unique_ptr<EVP_PKEY, PkeyDeleter>;
using PkeyCtx = std::unique_ptr<EVP_PKEY_CTX, PkeyCtxDeleter>;
using MdCtx = std::unique_ptr<EVP_MD_CTX, MdCtxDeleter>;

constexpr unsigned int rsa_key_bits = 3072;

void check(int rc, const char* what) {
    if (rc <= 0) {
        throw std::runtime_error(what);
    }
}

/// Generates the long-term identity key used to sign payloads.
Pkey generate_identity_key() {
    Pkey key{EVP_PKEY_Q_keygen(nullptr, nullptr, "RSA", static_cast<size_t>(rsa_key_bits))};
    if (!key) {
        throw std::runtime_error("identity key generation failed");
    }
    return key;
}

/// Generates an ephemeral key pair for one session key agreement.
Pkey generate_ephemeral_key() {
    PkeyCtx ctx{EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr)};
    if (!ctx) {
        throw std::runtime_error("EVP_PKEY_CTX_new_id failed");
    }
    check(EVP_PKEY_keygen_init(ctx.get()), "EVP_PKEY_keygen_init");
    check(EVP_PKEY_CTX_set_ec_paramgen_curve_nid(ctx.get(), NID_X9_62_prime256v1), "EVP_PKEY_CTX_set_ec_paramgen_curve_nid");
    EVP_PKEY* key = nullptr;
    check(EVP_PKEY_keygen(ctx.get(), &key), "EVP_PKEY_keygen");
    return Pkey{key};
}

/// Derives the shared secret from our ephemeral key and the peer's ephemeral public key.
std::vector<unsigned char> derive_shared_secret(EVP_PKEY* ephemeral, EVP_PKEY* peer) {
    PkeyCtx ctx{EVP_PKEY_CTX_new(ephemeral, nullptr)};
    if (!ctx) {
        throw std::runtime_error("EVP_PKEY_CTX_new failed");
    }
    check(EVP_PKEY_derive_init(ctx.get()), "EVP_PKEY_derive_init");
    check(EVP_PKEY_derive_set_peer(ctx.get(), peer), "EVP_PKEY_derive_set_peer");
    size_t length = 0;
    check(EVP_PKEY_derive(ctx.get(), nullptr, &length), "EVP_PKEY_derive");
    std::vector<unsigned char> secret(length);
    check(EVP_PKEY_derive(ctx.get(), secret.data(), &length), "EVP_PKEY_derive");
    secret.resize(length);
    return secret;
}

/// Signs a payload with the identity key (RSA PKCS#1 v1.5 with SHA-256, as on the JVM side).
std::vector<unsigned char> sign(const std::vector<unsigned char>& payload, EVP_PKEY* identity) {
    MdCtx ctx{EVP_MD_CTX_new()};
    if (!ctx) {
        throw std::runtime_error("EVP_MD_CTX_new failed");
    }
    check(EVP_DigestSignInit(ctx.get(), nullptr, EVP_sha256(), nullptr, identity), "EVP_DigestSignInit");
    size_t length = 0;
    check(EVP_DigestSign(ctx.get(), nullptr, &length, payload.data(), payload.size()), "EVP_DigestSign");
    std::vector<unsigned char> signature(length);
    check(EVP_DigestSign(ctx.get(), signature.data(), &length, payload.data(), payload.size()), "EVP_DigestSign");
    signature.resize(length);
    return signature;
}

}  // namespace ktbind_crypto
