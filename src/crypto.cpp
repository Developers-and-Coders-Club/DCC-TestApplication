#include "crypto.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/kdf.h>
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <stdexcept>
#include <cstring>

namespace dcc {

static const size_t KEY_LEN = 32;   // 256-bit
static const size_t IV_LEN = 12;    // 96-bit for GCM
static const size_t TAG_LEN = 16;   // 128-bit
static const size_t SALT_LEN = 16;
static const int PBKDF2_ITER = 100000;

std::vector<uint8_t> CryptoEngine::derive_key(const std::string& password, const std::vector<uint8_t>& salt) {
    std::vector<uint8_t> key(KEY_LEN);
    
    // Use PKCS5_PBKDF2_HMAC (legacy but available in OpenSSL 3.0)
    if (PKCS5_PBKDF2_HMAC(password.c_str(), password.size(),
                          salt.data(), salt.size(),
                          PBKDF2_ITER, EVP_sha256(),
                          KEY_LEN, key.data()) != 1) {
        throw std::runtime_error("PKCS5_PBKDF2_HMAC failed");
    }
    return key;
}

EncryptedBlob CryptoEngine::encrypt(const std::vector<uint8_t>& plaintext, const std::string& password) {
    EncryptedBlob blob;
    blob.salt.resize(SALT_LEN);
    blob.iv.resize(IV_LEN);
    blob.tag.resize(TAG_LEN);
    blob.ciphertext.resize(plaintext.size());

    if (RAND_bytes(blob.salt.data(), SALT_LEN) != 1) throw std::runtime_error("RAND_bytes salt failed");
    if (RAND_bytes(blob.iv.data(), IV_LEN) != 1) throw std::runtime_error("RAND_bytes iv failed");

    auto key = derive_key(password, blob.salt);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) throw std::runtime_error("EVP_CIPHER_CTX_new failed");
    if (EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("EncryptInit failed"); }
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, IV_LEN, nullptr) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("SET_IVLEN failed"); }
    if (EVP_EncryptInit_ex(ctx, nullptr, nullptr, key.data(), blob.iv.data()) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("EncryptInit key/iv failed"); }

    int len = 0;
    if (EVP_EncryptUpdate(ctx, blob.ciphertext.data(), &len, plaintext.data(), plaintext.size()) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("EncryptUpdate failed"); }
    int ciphertext_len = len;
    if (EVP_EncryptFinal_ex(ctx, blob.ciphertext.data() + len, &len) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("EncryptFinal failed"); }
    ciphertext_len += len;
    blob.ciphertext.resize(ciphertext_len);

    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, TAG_LEN, blob.tag.data()) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("GET_TAG failed"); }
    EVP_CIPHER_CTX_free(ctx);
    return blob;
}

std::vector<uint8_t> CryptoEngine::decrypt(const EncryptedBlob& blob, const std::string& password) {
    auto key = derive_key(password, blob.salt);
    std::vector<uint8_t> plaintext(blob.ciphertext.size());

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) throw std::runtime_error("EVP_CIPHER_CTX_new failed");
    if (EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("DecryptInit failed"); }
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, IV_LEN, nullptr) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("SET_IVLEN failed"); }
    if (EVP_DecryptInit_ex(ctx, nullptr, nullptr, key.data(), blob.iv.data()) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("DecryptInit key/iv failed"); }

    int len = 0;
    if (EVP_DecryptUpdate(ctx, plaintext.data(), &len, blob.ciphertext.data(), blob.ciphertext.size()) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("DecryptUpdate failed"); }
    int plaintext_len = len;
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, TAG_LEN, (void*)blob.tag.data()) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("SET_TAG failed"); }
    if (EVP_DecryptFinal_ex(ctx, plaintext.data() + len, &len) != 1) { EVP_CIPHER_CTX_free(ctx); throw std::runtime_error("DecryptFinal failed (auth tag mismatch)"); }
    plaintext_len += len;
    plaintext.resize(plaintext_len);
    EVP_CIPHER_CTX_free(ctx);
    return plaintext;
}

EncryptedBlob CryptoEngine::encryptSubmission(const std::string& json, const std::string& password) {
    std::vector<uint8_t> data(json.begin(), json.end());
    return encrypt(data, password);
}

std::string CryptoEngine::decryptSubmission(const EncryptedBlob& blob, const std::string& password) {
    auto data = decrypt(blob, password);
    return std::string(data.begin(), data.end());
}

} // namespace dcc