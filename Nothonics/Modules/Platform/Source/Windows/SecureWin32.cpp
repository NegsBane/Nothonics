#include "Win32Common.h"

#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Platform/Secure.h>

#include <bcrypt.h>

namespace nt::platform {

namespace {
UCHAR* bytes(const void* p) { return static_cast<UCHAR*>(const_cast<void*>(p)); }
bool hash(BCRYPT_ALG_HANDLE method, Span<const u8> key, Span<const u8> data, u8* out, u32 size) {
    return BCryptHash(method, key.empty() ? nullptr : bytes(key.data()), static_cast<ULONG>(key.size()), bytes(data.data()), static_cast<ULONG>(data.size()), out, size) >= 0;
}
struct PublicBlob {
    BCRYPT_ECCKEY_BLOB head;
    u8 open[64];
};
} // namespace

bool sha256(Span<const u8> data, u8 (&out)[32]) { return hash(BCRYPT_SHA256_ALG_HANDLE, {}, data, out, 32); }
bool hmacSha256(Span<const u8> key, Span<const u8> data, u8 (&out)[32]) { return hash(BCRYPT_HMAC_SHA256_ALG_HANDLE, key, data, out, 32); }
bool hmacSha1(Span<const u8> key, Span<const u8> data, u8 (&out)[20]) { return hash(BCRYPT_HMAC_SHA1_ALG_HANDLE, key, data, out, 20); }

Aes128::Aes128(Aes128&& other) noexcept : m_gcm(other.m_gcm), m_ecb(other.m_ecb) { other.m_gcm = other.m_ecb = nullptr; }
Aes128& Aes128::operator=(Aes128&& other) noexcept {
    swap(m_gcm, other.m_gcm);
    swap(m_ecb, other.m_ecb);
    return *this;
}
void Aes128::clear() {
    if (m_gcm) BCryptDestroyKey(m_gcm);
    if (m_ecb) BCryptDestroyKey(m_ecb);
    m_gcm = m_ecb = nullptr;
}
bool Aes128::set(Span<const u8> key) {
    clear();
    if (key.size() != 16) return false;
    const bool ok = BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &m_gcm, nullptr, 0, bytes(key.data()), 16, 0) >= 0 &&
                    BCryptGenerateSymmetricKey(BCRYPT_AES_ECB_ALG_HANDLE, &m_ecb, nullptr, 0, bytes(key.data()), 16, 0) >= 0;
    if (!ok) clear();
    return ok;
}
bool Aes128::seal(const u8 (&nonce)[12], Span<const u8> also, Span<u8> data, u8* tag) const {
    if (!m_gcm) return false;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = bytes(nonce), info.cbNonce = 12;
    info.pbAuthData = bytes(also.data()), info.cbAuthData = static_cast<ULONG>(also.size());
    info.pbTag = tag, info.cbTag = 16;
    ULONG done = 0;
    const ULONG size = static_cast<ULONG>(data.size());
    return BCryptEncrypt(m_gcm, data.data(), size, &info, nullptr, 0, data.data(), size, &done, 0) >= 0 && done == size;
}
bool Aes128::open(const u8 (&nonce)[12], Span<const u8> also, Span<u8> data, const u8* tag) const {
    if (!m_gcm) return false;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = bytes(nonce), info.cbNonce = 12;
    info.pbAuthData = bytes(also.data()), info.cbAuthData = static_cast<ULONG>(also.size());
    info.pbTag = bytes(tag), info.cbTag = 16;
    ULONG done = 0;
    const ULONG size = static_cast<ULONG>(data.size());
    return BCryptDecrypt(m_gcm, data.data(), size, &info, nullptr, 0, data.data(), size, &done, 0) >= 0 && done == size;
}
bool Aes128::block(const u8* in, u8 (&out)[16]) const {
    ULONG done = 0;
    return m_ecb && BCryptEncrypt(m_ecb, bytes(in), 16, nullptr, nullptr, 0, out, 16, &done, 0) >= 0 && done == 16;
}

SigningKey::~SigningKey() {
    if (m_key) BCryptDestroyKey(m_key);
}
SigningKey::SigningKey(SigningKey&& other) noexcept : m_key(other.m_key) {
    copyMemory(m_open, other.m_open, sizeof(m_open));
    other.m_key = nullptr;
}
SigningKey& SigningKey::operator=(SigningKey&& other) noexcept {
    swap(m_key, other.m_key);
    copyMemory(m_open, other.m_open, sizeof(m_open));
    return *this;
}
bool SigningKey::create() {
    if (m_key) BCryptDestroyKey(m_key);
    m_key = nullptr;
    PublicBlob blob;
    ULONG size = 0;
    if (BCryptGenerateKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, &m_key, 256, 0) < 0 || BCryptFinalizeKeyPair(m_key, 0) < 0 ||
        BCryptExportKey(m_key, nullptr, BCRYPT_ECCPUBLIC_BLOB, reinterpret_cast<UCHAR*>(&blob), sizeof(blob), &size, 0) < 0 || size != sizeof(blob)) {
        if (m_key) BCryptDestroyKey(m_key);
        m_key = nullptr;
        return false;
    }
    copyMemory(m_open, blob.open, sizeof(m_open));
    return true;
}
bool SigningKey::sign(const u8 (&hash)[32], u8 (&signature)[64]) const {
    ULONG size = 0;
    return m_key && BCryptSignHash(m_key, nullptr, bytes(hash), 32, signature, 64, &size, 0) >= 0 && size == 64;
}
bool verifySignature(const u8 (&open)[64], const u8 (&hash)[32], const u8 (&signature)[64]) {
    PublicBlob blob;
    blob.head.dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
    blob.head.cbKey = 32;
    copyMemory(blob.open, open, sizeof(blob.open));
    BCRYPT_KEY_HANDLE key = nullptr;
    if (BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, reinterpret_cast<UCHAR*>(&blob), sizeof(blob), 0) < 0) return false;
    const bool ok = BCryptVerifySignature(key, nullptr, bytes(hash), 32, bytes(signature), 64, 0) >= 0;
    BCryptDestroyKey(key);
    return ok;
}

} // namespace nt::platform
