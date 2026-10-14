#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

namespace dcc {

struct EncryptedBlob {
    std::vector<uint8_t> ciphertext;
    std::vector<uint8_t> iv;
    std::vector<uint8_t> tag;
    std::vector<uint8_t> salt; // for PBKDF2
};

class CryptoEngine {
public:
    // Derive key from password (PBKDF2-HMAC-SHA256, 100k iterations)
    static std::vector<uint8_t> derive_key(const std::string& password, const std::vector<uint8_t>& salt);

    // Encrypt plaintext with password (AES-256-GCM)
    static EncryptedBlob encrypt(const std::vector<uint8_t>& plaintext, const std::string& password);

    // Decrypt with password
    static std::vector<uint8_t> decrypt(const EncryptedBlob& blob, const std::string& password);

    // High-level: encrypt a submission JSON string
    static EncryptedBlob encryptSubmission(const std::string& json, const std::string& password);

    // High-level: decrypt to JSON string
    static std::string decryptSubmission(const EncryptedBlob& blob, const std::string& password);
};

} // namespace dcc