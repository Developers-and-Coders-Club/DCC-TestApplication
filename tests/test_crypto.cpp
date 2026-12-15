#include "crypto.h"
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#  include <unistd.h>
#endif

namespace {

struct TestFailure : public std::exception {
    std::string message;
    explicit TestFailure(std::string msg) : message(std::move(msg)) {}
    const char* what() const noexcept override { return message.c_str(); }
};

void check_true(bool cond, const char* expr, int line) {
    if (!cond) {
        std::ostringstream oss;
        oss << "FAIL (" << __FILE__ << ":" << line << "): " << expr;
        throw TestFailure(oss.str());
    }
}

#define DCC_TEST_CHECK(expr) check_true(static_cast<bool>(expr), #expr, __LINE__)

template <typename Fn>
void expect_throws(Fn&& fn, const char* description) {
    bool threw = false;
    try {
        fn();
    } catch (const std::runtime_error&) {
        threw = true;
    }
    if (!threw) {
        throw TestFailure(std::string("FAIL: expected exception for ") + description);
    }
}

class UniqueTempDirGuard {
public:
    explicit UniqueTempDirGuard(const char* prefix) {
        namespace fs = std::filesystem;
        const fs::path base_tmp = fs::temp_directory_path();
        std::random_device rd;
        const auto seed = static_cast<uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count()) ^
            (static_cast<uint64_t>(rd()) << 32) ^ static_cast<uint64_t>(rd());
        std::mt19937_64 rng(seed);

        for (int attempt = 0; attempt < 64; ++attempt) {
            std::ostringstream name;
            name << prefix << "_" << std::hex << std::setw(16) << std::setfill('0') << rng();
            fs::path candidate = base_tmp / name.str();
            std::error_code ec;
            if (fs::create_directory(candidate, ec) && !ec) {
                dir_ = std::move(candidate);
                return;
            }
            if (ec) {
                throw std::runtime_error("Failed to create unique temp directory: " + ec.message());
            }
        }
        throw std::runtime_error("Failed to allocate unique temp directory after retries");
    }

    ~UniqueTempDirGuard() {
        if (!dir_.empty()) {
            std::error_code ec;
            std::filesystem::remove_all(dir_, ec);
        }
    }

    UniqueTempDirGuard(const UniqueTempDirGuard&) = delete;
    UniqueTempDirGuard& operator=(const UniqueTempDirGuard&) = delete;

    const std::filesystem::path& path() const noexcept { return dir_; }

private:
    std::filesystem::path dir_;
};

} // namespace

int main() try {
    // 1. Verify PBKDF2-HMAC-SHA256 test vectors (4-byte "salt") in both Debug and Release
    DCC_TEST_CHECK(dcc::CryptoEngine::verifyTestVectors());
    auto vectors = dcc::CryptoEngine::getPBKDF2TestVectors();
    DCC_TEST_CHECK(vectors.size() == 3);
    for (const auto& tv : vectors) {
        DCC_TEST_CHECK(tv.salt.size() == 4);
        DCC_TEST_CHECK(tv.expected_key.size() == 32);
    }

    // 2. Verify production derive_key enforces 16-byte salt and non-empty password
    expect_throws([]() {
        dcc::CryptoEngine::derive_key("", std::vector<uint8_t>(16, 0x01));
    }, "derive_key empty password");
    expect_throws([]() {
        dcc::CryptoEngine::derive_key("secret", {});
    }, "derive_key empty salt");
    expect_throws([]() {
        dcc::CryptoEngine::derive_key("secret", {0x73, 0x61, 0x6c, 0x74});
    }, "derive_key 4-byte salt");
    expect_throws([]() {
        dcc::CryptoEngine::derive_key("secret", std::vector<uint8_t>(15, 0x01));
    }, "derive_key 15-byte salt");
    expect_throws([]() {
        dcc::CryptoEngine::derive_key("secret", std::vector<uint8_t>(17, 0x01));
    }, "derive_key 17-byte salt");

    auto valid_key = dcc::CryptoEngine::derive_key("secret", std::vector<uint8_t>(16, 0x42));
    DCC_TEST_CHECK(valid_key.size() == 32);

    // 3. constantTimeEqual length & content checks
    DCC_TEST_CHECK(dcc::CryptoEngine::constantTimeEqual({}, {}));
    DCC_TEST_CHECK(dcc::CryptoEngine::constantTimeEqual({1, 2, 3}, {1, 2, 3}));
    DCC_TEST_CHECK(!dcc::CryptoEngine::constantTimeEqual({1, 2, 3}, {1, 2, 4}));
    DCC_TEST_CHECK(!dcc::CryptoEngine::constantTimeEqual({}, {1, 2, 3}));
    DCC_TEST_CHECK(!dcc::CryptoEngine::constantTimeEqual({1, 2}, {1, 2, 3}));
    DCC_TEST_CHECK(!dcc::CryptoEngine::constantTimeEqual({1, 2, 3}, {1, 2}));

    // 3b. secureClear cleans vector and string (SSO + heap) cleanly without throwing
    {
        std::vector<uint8_t> secret_vec{0xDE, 0xAD, 0xBE, 0xEF};
        dcc::CryptoEngine::secureClear(secret_vec);
        DCC_TEST_CHECK(secret_vec.empty());
        dcc::CryptoEngine::secureClear(secret_vec); // idempotent on empty

        std::string short_secret = "sso-secret";
        dcc::CryptoEngine::secureClear(short_secret);
        DCC_TEST_CHECK(short_secret.empty());

        std::string long_secret(256, 'S');
        dcc::CryptoEngine::secureClear(long_secret);
        DCC_TEST_CHECK(long_secret.empty());
        dcc::CryptoEngine::secureClear(long_secret); // idempotent on empty
    }

    // 4. Encrypt / decrypt round-trip and validation
    const std::string payload = R"({"student_id":"S001","answers":{"q1":"a"}})";
    const std::string password = "correct-horse-battery-staple";

    auto blob = dcc::CryptoEngine::encryptSubmission(payload, password);
    DCC_TEST_CHECK(blob.salt.size() == 16);
    DCC_TEST_CHECK(blob.iv.size() == 12);
    DCC_TEST_CHECK(blob.tag.size() == 16);
    DCC_TEST_CHECK(blob.ciphertext.size() == payload.size());

    auto decrypted = dcc::CryptoEngine::decryptSubmission(blob, password);
    DCC_TEST_CHECK(decrypted == payload);

    // Serialization round-trip
    auto raw = blob.serialize();
    auto roundtrip = dcc::EncryptedBlob::deserialize(raw);
    DCC_TEST_CHECK(dcc::CryptoEngine::decryptSubmission(roundtrip, password) == payload);

    // Malformed serialized blob checks
    expect_throws([]() {
        dcc::EncryptedBlob::deserialize(std::vector<uint8_t>{});
    }, "deserialize empty buffer");
    expect_throws([]() {
        dcc::EncryptedBlob::deserialize(nullptr, 4);
    }, "deserialize null pointer");
    expect_throws([]() {
        dcc::EncryptedBlob::deserialize(std::vector<uint8_t>{0x01, 0x00});
    }, "deserialize truncated length prefix");
    {
        auto truncated = raw;
        truncated.pop_back();
        expect_throws([&]() {
            dcc::EncryptedBlob::deserialize(truncated);
        }, "deserialize truncated payload");
    }
    {
        auto trailing = raw;
        trailing.push_back(0x00);
        expect_throws([&]() {
            dcc::EncryptedBlob::deserialize(trailing);
        }, "deserialize trailing data");
    }

    // Reject malformed inputs in both Debug and Release
    expect_throws([&]() {
        dcc::CryptoEngine::encrypt({}, password);
    }, "encrypt empty plaintext");
    expect_throws([&]() {
        dcc::CryptoEngine::encrypt(std::vector<uint8_t>{1, 2, 3}, "");
    }, "encrypt empty password");
    expect_throws([&]() {
        dcc::CryptoEngine::decrypt(blob, "");
    }, "decrypt empty password");

    {
        auto bad = blob;
        bad.ciphertext.clear();
        expect_throws([&]() { dcc::CryptoEngine::decrypt(bad, password); }, "decrypt empty ciphertext");
    }
    {
        auto bad = blob;
        bad.salt.resize(4);
        expect_throws([&]() { dcc::CryptoEngine::decrypt(bad, password); }, "decrypt invalid salt size");
    }
    {
        auto bad = blob;
        bad.iv.resize(8);
        expect_throws([&]() { dcc::CryptoEngine::decrypt(bad, password); }, "decrypt invalid iv size");
    }
    {
        auto bad = blob;
        bad.tag.resize(12);
        expect_throws([&]() { dcc::CryptoEngine::decrypt(bad, password); }, "decrypt invalid tag size");
    }
    {
        auto bad = blob;
        bad.ciphertext[0] ^= 0xFF;
        expect_throws([&]() { dcc::CryptoEngine::decrypt(bad, password); }, "decrypt tampered ciphertext");
    }
    {
        auto bad = blob;
        bad.tag[0] ^= 0xFF;
        expect_throws([&]() { dcc::CryptoEngine::decrypt(bad, password); }, "decrypt tampered tag");
    }

    // 5. File encryption / decryption round-trip (normal + multi-chunk >64KB + empty)
    namespace fs = std::filesystem;
    UniqueTempDirGuard root_tmp("dcc_crypto_tests");
    const fs::path roundtrip_dir = root_tmp.path() / "roundtrip";
    DCC_TEST_CHECK(fs::create_directory(roundtrip_dir));
    const auto plain_path = (roundtrip_dir / "plain.bin").string();
    const auto enc_path = (roundtrip_dir / "enc.bin").string();
    const auto dec_path = (roundtrip_dir / "dec.bin").string();

    {
        std::ofstream ofs(plain_path, std::ios::binary);
        DCC_TEST_CHECK(static_cast<bool>(ofs));
        ofs << payload;
        DCC_TEST_CHECK(static_cast<bool>(ofs));
    }
    dcc::CryptoEngine::encryptFile(plain_path, enc_path, password);
    dcc::CryptoEngine::decryptFile(enc_path, dec_path, password);

    {
        std::ifstream ifs(dec_path, std::ios::binary);
        DCC_TEST_CHECK(static_cast<bool>(ifs));
        std::string recovered((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        DCC_TEST_CHECK(recovered == payload);
    }

    expect_throws([&]() {
        dcc::CryptoEngine::decryptFile(enc_path, dec_path, "wrong-password");
    }, "decryptFile wrong password");

    // Multi-chunk (> 64KB) streaming test
    const std::string large_payload(150 * 1024, 'X');
    {
        std::ofstream ofs(plain_path, std::ios::binary | std::ios::trunc);
        DCC_TEST_CHECK(static_cast<bool>(ofs));
        ofs.write(large_payload.data(), static_cast<std::streamsize>(large_payload.size()));
        DCC_TEST_CHECK(static_cast<bool>(ofs));
    }
    dcc::CryptoEngine::encryptFile(plain_path, enc_path, password);
    dcc::CryptoEngine::decryptFile(enc_path, dec_path, password);
    {
        std::ifstream ifs(dec_path, std::ios::binary);
        DCC_TEST_CHECK(static_cast<bool>(ifs));
        std::string recovered((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        DCC_TEST_CHECK(recovered == large_payload);
    }

    // Empty file round-trip
    {
        std::ofstream ofs(plain_path, std::ios::binary | std::ios::trunc);
        DCC_TEST_CHECK(static_cast<bool>(ofs));
    }
    dcc::CryptoEngine::encryptFile(plain_path, enc_path, password);
    dcc::CryptoEngine::decryptFile(enc_path, dec_path, password);
    {
        std::ifstream ifs(dec_path, std::ios::binary);
        DCC_TEST_CHECK(static_cast<bool>(ifs));
        std::string recovered((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        DCC_TEST_CHECK(recovered.empty());
    }

    // 6. Security & error-handling regression tests for encryptFile / decryptFile
    {
        const fs::path test_dir = root_tmp.path() / "security";
        DCC_TEST_CHECK(fs::create_directory(test_dir));
        DCC_TEST_CHECK(fs::create_directory(test_dir / "sub"));

        auto write_bytes = [](const fs::path& p, const std::vector<uint8_t>& bytes) {
            std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
            DCC_TEST_CHECK(static_cast<bool>(ofs));
            if (!bytes.empty()) {
                ofs.write(reinterpret_cast<const char*>(bytes.data()),
                          static_cast<std::streamsize>(bytes.size()));
            }
            DCC_TEST_CHECK(static_cast<bool>(ofs));
        };

        auto read_bytes = [](const fs::path& p) -> std::vector<uint8_t> {
            std::ifstream ifs(p, std::ios::binary | std::ios::ate);
            DCC_TEST_CHECK(static_cast<bool>(ifs));
            const auto pos = ifs.tellg();
            DCC_TEST_CHECK(pos >= 0);
            const auto sz = static_cast<size_t>(pos);
            ifs.seekg(0);
            std::vector<uint8_t> out(sz);
            if (sz > 0) {
                ifs.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(sz));
                DCC_TEST_CHECK(static_cast<bool>(ifs));
            }
            return out;
        };

        auto has_temp_files = [&]() -> bool {
            for (const auto& entry : fs::directory_iterator(test_dir)) {
                const std::string name = entry.path().filename().string();
                if (name.find(".dcc_tmp.") != std::string::npos) {
                    return true;
                }
            }
            return false;
        };

        // Build >150KB non-uniform plaintext to exercise multi-chunk streaming
        std::vector<uint8_t> multi_plain(150 * 1024 + 137);
        for (size_t i = 0; i < multi_plain.size(); ++i) {
            multi_plain[i] = static_cast<uint8_t>((i * 131 + 17) & 0xFF);
        }

        const fs::path multi_plain_path = test_dir / "multi_plain.bin";
        const fs::path multi_enc_path = test_dir / "multi_enc.bin";
        const fs::path recovered_path = test_dir / "recovered.bin";
        const fs::path missing_dest_path = test_dir / "should_not_exist.bin";
        const fs::path existing_dest_path = test_dir / "existing_dest.bin";
        const std::vector<uint8_t> sentinel = {'S', 'E', 'N', 'T', 'I', 'N', 'E', 'L', '-', 'O', 'K'};

        write_bytes(multi_plain_path, multi_plain);
        dcc::CryptoEngine::encryptFile(multi_plain_path.string(), multi_enc_path.string(), password);

        // 7. Large multi-chunk streaming round-trip
        dcc::CryptoEngine::decryptFile(multi_enc_path.string(), recovered_path.string(), password);
        DCC_TEST_CHECK(read_bytes(recovered_path) == multi_plain);
        DCC_TEST_CHECK(!has_temp_files());

        // 1. Wrong-password decryption leaves no partial plaintext and preserves existing dest
        write_bytes(existing_dest_path, sentinel);
        expect_throws([&]() {
            dcc::CryptoEngine::decryptFile(multi_enc_path.string(), missing_dest_path.string(), "wrong-pw");
        }, "decryptFile wrong password missing dest");
        DCC_TEST_CHECK(!fs::exists(missing_dest_path));
        expect_throws([&]() {
            dcc::CryptoEngine::decryptFile(multi_enc_path.string(), existing_dest_path.string(), "wrong-pw");
        }, "decryptFile wrong password existing dest");
        DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);
        DCC_TEST_CHECK(!has_temp_files());

        // 2. Tampered authentication tag (and ciphertext) fails without publishing plaintext
        const std::vector<uint8_t> valid_enc = read_bytes(multi_enc_path);
        {
            auto tampered = valid_enc;
            tampered.back() ^= 0xFF;
            const fs::path tampered_path = test_dir / "tampered_tag.bin";
            write_bytes(tampered_path, tampered);

            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(tampered_path.string(), missing_dest_path.string(), password);
            }, "decryptFile tampered tag missing dest");
            DCC_TEST_CHECK(!fs::exists(missing_dest_path));

            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(tampered_path.string(), existing_dest_path.string(), password);
            }, "decryptFile tampered tag existing dest");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);
            DCC_TEST_CHECK(!has_temp_files());
        }
        {
            auto tampered = valid_enc;
            // Flip byte inside ciphertext region (after 36-byte header)
            tampered[40] ^= 0xFF;
            const fs::path tampered_ct_path = test_dir / "tampered_ct.bin";
            write_bytes(tampered_ct_path, tampered);

            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(tampered_ct_path.string(), existing_dest_path.string(), password);
            }, "decryptFile tampered ciphertext existing dest");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);
            DCC_TEST_CHECK(!has_temp_files());
        }

        // 3. Truncated encrypted input fails without modifying existing destination
        {
            auto truncated = valid_enc;
            truncated.resize(truncated.size() - 10);
            const fs::path trunc_path = test_dir / "truncated_ct.bin";
            write_bytes(trunc_path, truncated);

            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(trunc_path.string(), existing_dest_path.string(), password);
            }, "decryptFile truncated ciphertext existing dest");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);

            const fs::path tiny_path = test_dir / "tiny.bin";
            write_bytes(tiny_path, {1, 2, 3, 4, 5});
            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(tiny_path.string(), existing_dest_path.string(), password);
            }, "decryptFile tiny truncated input");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);
            DCC_TEST_CHECK(!has_temp_files());
        }

        // 4. Invalid encrypted headers / tag length fail without truncating existing destination
        {
            auto bad_salt = valid_enc;
            bad_salt[0] = 4; // invalid salt_len
            const fs::path bad_salt_path = test_dir / "bad_salt_hdr.bin";
            write_bytes(bad_salt_path, bad_salt);
            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(bad_salt_path.string(), existing_dest_path.string(), password);
            }, "decryptFile invalid salt_len header");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);

            auto bad_iv = valid_enc;
            bad_iv[20] = 8; // invalid iv_len (at offset 4 + 16)
            const fs::path bad_iv_path = test_dir / "bad_iv_hdr.bin";
            write_bytes(bad_iv_path, bad_iv);
            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(bad_iv_path.string(), existing_dest_path.string(), password);
            }, "decryptFile invalid iv_len header");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);

            auto bad_tag = valid_enc;
            bad_tag[bad_tag.size() - 20] = 8; // invalid trailing tag_len
            const fs::path bad_tag_path = test_dir / "bad_tag_hdr.bin";
            write_bytes(bad_tag_path, bad_tag);
            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(bad_tag_path.string(), existing_dest_path.string(), password);
            }, "decryptFile invalid trailing tag_len");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);
            DCC_TEST_CHECK(!has_temp_files());
        }

        // 5. Input/output path collisions rejected for both encryptFile and decryptFile
        {
            const fs::path eq_plain = test_dir / "sub" / ".." / "multi_plain.bin";
            const fs::path eq_enc = test_dir / "sub" / ".." / "multi_enc.bin";

            expect_throws([&]() {
                dcc::CryptoEngine::encryptFile(multi_plain_path.string(), multi_plain_path.string(), password);
            }, "encryptFile identical path");
            DCC_TEST_CHECK(read_bytes(multi_plain_path) == multi_plain);

            expect_throws([&]() {
                dcc::CryptoEngine::encryptFile(multi_plain_path.string(), eq_plain.string(), password);
            }, "encryptFile equivalent relative path");
            DCC_TEST_CHECK(read_bytes(multi_plain_path) == multi_plain);

            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(multi_enc_path.string(), multi_enc_path.string(), password);
            }, "decryptFile identical path");
            DCC_TEST_CHECK(read_bytes(multi_enc_path) == valid_enc);

            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(multi_enc_path.string(), eq_enc.string(), password);
            }, "decryptFile equivalent relative path");
            DCC_TEST_CHECK(read_bytes(multi_enc_path) == valid_enc);

#if !defined(_WIN32)
            const fs::path sym_plain = test_dir / "sym_plain.bin";
            const fs::path sym_enc = test_dir / "sym_enc.bin";
            fs::create_symlink(multi_plain_path, sym_plain);
            fs::create_symlink(multi_enc_path, sym_enc);

            expect_throws([&]() {
                dcc::CryptoEngine::encryptFile(multi_plain_path.string(), sym_plain.string(), password);
            }, "encryptFile symlink collision");
            DCC_TEST_CHECK(read_bytes(multi_plain_path) == multi_plain);

            expect_throws([&]() {
                dcc::CryptoEngine::decryptFile(sym_enc.string(), multi_enc_path.string(), password);
            }, "decryptFile symlink collision");
            DCC_TEST_CHECK(read_bytes(multi_enc_path) == valid_enc);
#endif
            DCC_TEST_CHECK(!has_temp_files());
        }

        // 6. Encryption input failures do not create partial output or overwrite existing dest
        {
            const fs::path missing_in = test_dir / "no_such_input.bin";
            expect_throws([&]() {
                dcc::CryptoEngine::encryptFile(missing_in.string(), missing_dest_path.string(), password);
            }, "encryptFile missing input missing dest");
            DCC_TEST_CHECK(!fs::exists(missing_dest_path));

            expect_throws([&]() {
                dcc::CryptoEngine::encryptFile(missing_in.string(), existing_dest_path.string(), password);
            }, "encryptFile missing input existing dest");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);

            // Directory input previously caused read_bytes <= 0 break without error
            expect_throws([&]() {
                dcc::CryptoEngine::encryptFile((test_dir / "sub").string(), missing_dest_path.string(), password);
            }, "encryptFile directory input missing dest");
            DCC_TEST_CHECK(!fs::exists(missing_dest_path));

            expect_throws([&]() {
                dcc::CryptoEngine::encryptFile((test_dir / "sub").string(), existing_dest_path.string(), password);
            }, "encryptFile directory input existing dest");
            DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);

#if !defined(_WIN32)
            struct PermRestore {
                fs::path target;
                fs::perms perms;
                ~PermRestore() {
                    std::error_code ec;
                    fs::permissions(target, perms, ec);
                }
            };
            if (::geteuid() != 0) {
                const fs::path unreadable = test_dir / "unreadable.bin";
                write_bytes(unreadable, {'A', 'B', 'C'});
                PermRestore restore_unreadable{unreadable, fs::perms::owner_read | fs::perms::owner_write};
                fs::permissions(unreadable, fs::perms::none);
                expect_throws([&]() {
                    dcc::CryptoEngine::encryptFile(unreadable.string(), existing_dest_path.string(), password);
                }, "encryptFile unreadable input");
                DCC_TEST_CHECK(read_bytes(existing_dest_path) == sentinel);
            }
#endif
            DCC_TEST_CHECK(!has_temp_files());
        }

        // 7. Secure temporary-file permissions and overwrite/readonly-dir preservation
        {
#if !defined(_WIN32)
            const auto check_restrictive_perms = [](const fs::path& p) {
                const fs::perms perms = fs::status(p).permissions();
                DCC_TEST_CHECK((perms & fs::perms::owner_read) != fs::perms::none);
                DCC_TEST_CHECK((perms & fs::perms::owner_write) != fs::perms::none);
                DCC_TEST_CHECK((perms & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none);
            };
            check_restrictive_perms(multi_enc_path);
            check_restrictive_perms(recovered_path);

            // Overwrite existing permissive destination and confirm atomic replacement sets 0600
            const fs::path permissive_dest = test_dir / "permissive_dest.bin";
            write_bytes(permissive_dest, sentinel);
            fs::permissions(permissive_dest,
                fs::perms::owner_read | fs::perms::owner_write |
                fs::perms::group_read | fs::perms::others_read);
            dcc::CryptoEngine::decryptFile(multi_enc_path.string(), permissive_dest.string(), password);
            DCC_TEST_CHECK(read_bytes(permissive_dest) == multi_plain);
            check_restrictive_perms(permissive_dest);

            if (::geteuid() != 0) {
                const fs::path ro_dir = test_dir / "ro_dir";
                DCC_TEST_CHECK(fs::create_directories(ro_dir));
                const fs::path protected_dest = ro_dir / "protected.bin";
                write_bytes(protected_dest, sentinel);
                {
                    struct DirPermRestore {
                        fs::path target;
                        ~DirPermRestore() {
                            std::error_code ec;
                            fs::permissions(target, fs::perms::owner_all, ec);
                        }
                    } restore_ro_dir{ro_dir};
                    fs::permissions(ro_dir, fs::perms::owner_read | fs::perms::owner_exec);

                    expect_throws([&]() {
                        dcc::CryptoEngine::decryptFile(multi_enc_path.string(), protected_dest.string(), password);
                    }, "decryptFile read-only destination dir");
                    expect_throws([&]() {
                        dcc::CryptoEngine::encryptFile(multi_plain_path.string(), protected_dest.string(), password);
                    }, "encryptFile read-only destination dir");
                }

                DCC_TEST_CHECK(read_bytes(protected_dest) == sentinel);
                for (const auto& entry : fs::directory_iterator(ro_dir)) {
                    DCC_TEST_CHECK(entry.path().filename().string().find(".dcc_tmp.") == std::string::npos);
                }
            }
#endif
            DCC_TEST_CHECK(!has_temp_files());
        }
    }

    std::cout << "SUCCESS: Crypto tests and PBKDF2 vectors passed.\n";
    return 0;
} catch (const TestFailure& e) {
    std::cerr << e.what() << "\n";
    return 1;
} catch (const std::exception& e) {
    std::cerr << "FAIL: unexpected exception: " << e.what() << "\n";
    return 1;
}
