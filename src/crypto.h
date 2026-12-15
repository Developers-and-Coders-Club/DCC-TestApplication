#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <functional>
#include <fstream>
#include "parser.h"

namespace dcc {

struct EncryptedBlob {
    std::vector<uint8_t> ciphertext;
    std::vector<uint8_t> iv;
    std::vector<uint8_t> tag;
    std::vector<uint8_t> salt; // for PBKDF2

    // Binary serialization (length-prefixed format)
    std::vector<uint8_t> serialize() const;
    static EncryptedBlob deserialize(const std::vector<uint8_t>& data);
    static EncryptedBlob deserialize(const uint8_t* data, size_t size);
    
    // File I/O
    void saveToFile(const std::string& path) const;
    static EncryptedBlob loadFromFile(const std::string& path);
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

    // File encryption/decryption for large payloads (streaming)
    static void encryptFile(const std::string& input_path, const std::string& output_path, const std::string& password);
    static void decryptFile(const std::string& input_path, const std::string& output_path, const std::string& password);

    // In-memory decrypt and parse (for encrypted question papers)
    static TestPaper decrypt_and_parse(const std::string& enc_path, const std::string& password);

    // Test vectors for PBKDF2 validation
    struct TestVector {
        std::string password;
        std::vector<uint8_t> salt;
        int iterations;
        std::vector<uint8_t> expected_key;
    };
    static std::vector<TestVector> getPBKDF2TestVectors();
    static bool verifyTestVectors();

    // Secure memory utilities
    static void secureClear(std::vector<uint8_t>& data);
    static void secureClear(std::string& data);
    static bool constantTimeEqual(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b);
    static bool constantTimeEqual(const uint8_t* a, const uint8_t* b, size_t len);

private:
    static constexpr size_t KEY_LEN = 32;
    static constexpr size_t IV_LEN = 12;
    static constexpr size_t TAG_LEN = 16;
    static constexpr size_t SALT_LEN = 16;
    static constexpr int PBKDF2_ITER = 100000;
    static constexpr size_t CHUNK_SIZE = 64 * 1024; // 64KB chunks for file streaming
};

} // namespace dcc