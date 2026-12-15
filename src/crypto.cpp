#include "crypto.h"
#include "debug.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/kdf.h>
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <stdexcept>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <limits>
#include <memory>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <cerrno>
#  include <fcntl.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

namespace dcc {

namespace {

int checked_int_size(size_t len, const char* context) {
    if (len > static_cast<size_t>(std::numeric_limits<int>::max())) {
        throw std::runtime_error(std::string(context) + ": length exceeds int maximum");
    }
    return static_cast<int>(len);
}

std::streamsize checked_streamsize(size_t len, const char* context) {
    if (len > static_cast<size_t>(std::numeric_limits<std::streamsize>::max())) {
        throw std::runtime_error(std::string(context) + ": length exceeds streamsize maximum");
    }
    return static_cast<std::streamsize>(len);
}

std::streamoff checked_streamoff(size_t pos, const char* context) {
    if (pos > static_cast<size_t>(std::numeric_limits<std::streamoff>::max())) {
        throw std::runtime_error(std::string(context) + ": offset exceeds streamoff maximum");
    }
    return static_cast<std::streamoff>(pos);
}

size_t checked_tellg_size(std::ifstream& ifs, const char* context) {
    std::streampos pos = ifs.tellg();
    if (!ifs || pos < 0) {
        throw std::runtime_error(std::string(context) + ": failed to determine stream size");
    }
    std::streamoff offset = pos;
    if (static_cast<unsigned long long>(offset) > static_cast<unsigned long long>(std::numeric_limits<size_t>::max())) {
        throw std::runtime_error(std::string(context) + ": file size exceeds size_t maximum");
    }
    return static_cast<size_t>(offset);
}

std::vector<uint8_t> pbkdf2_hmac_sha256(
    const std::string& password,
    const std::vector<uint8_t>& salt,
    int iterations,
    size_t key_len
) {
    if (password.empty()) {
        throw std::runtime_error("PBKDF2: password cannot be empty");
    }
    if (salt.empty()) {
        throw std::runtime_error("PBKDF2: salt cannot be empty");
    }
    if (iterations <= 0) {
        throw std::runtime_error("PBKDF2: iterations must be positive");
    }
    if (key_len == 0) {
        throw std::runtime_error("PBKDF2: key length must be positive");
    }

    int pass_len = checked_int_size(password.size(), "PBKDF2 password");
    int salt_len = checked_int_size(salt.size(), "PBKDF2 salt");
    int out_len = checked_int_size(key_len, "PBKDF2 key");

    std::vector<uint8_t> key(key_len);
    if (PKCS5_PBKDF2_HMAC(password.c_str(), pass_len,
                          salt.data(), salt_len,
                          iterations, EVP_sha256(),
                          out_len, key.data()) != 1) {
        CryptoEngine::secureClear(key);
        throw std::runtime_error("PKCS5_PBKDF2_HMAC failed");
    }
    return key;
}

struct EvpCipherCtxDeleter {
    void operator()(EVP_CIPHER_CTX* ctx) const noexcept {
        EVP_CIPHER_CTX_free(ctx);
    }
};

using EvpCipherCtxPtr = std::unique_ptr<EVP_CIPHER_CTX, EvpCipherCtxDeleter>;

class SecretVectorGuard {
public:
    explicit SecretVectorGuard(std::vector<uint8_t>& buf) noexcept : buf_(&buf) {}
    ~SecretVectorGuard() {
        if (buf_) {
            CryptoEngine::secureClear(*buf_);
        }
    }
    SecretVectorGuard(const SecretVectorGuard&) = delete;
    SecretVectorGuard& operator=(const SecretVectorGuard&) = delete;

    void release() noexcept { buf_ = nullptr; }

private:
    std::vector<uint8_t>* buf_;
};

EvpCipherCtxPtr create_gcm_ctx(
    bool encrypt_mode,
    const std::vector<uint8_t>& key,
    const uint8_t* iv_data,
    int iv_len
) {
    EvpCipherCtxPtr ctx(EVP_CIPHER_CTX_new());
    if (!ctx) {
        DCC_ERROR(Crypto, "EVP_CIPHER_CTX_new failed");
        throw std::runtime_error("EVP_CIPHER_CTX_new failed");
    }
    auto init_fn = encrypt_mode ? EVP_EncryptInit_ex : EVP_DecryptInit_ex;
    if (init_fn(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) {
        throw std::runtime_error(encrypt_mode ? "EncryptInit failed" : "DecryptInit failed");
    }
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN, iv_len, nullptr) != 1) {
        throw std::runtime_error("SET_IVLEN failed");
    }
    if (init_fn(ctx.get(), nullptr, nullptr, key.data(), iv_data) != 1) {
        throw std::runtime_error(encrypt_mode ? "EncryptInit key/iv failed" : "DecryptInit key/iv failed");
    }
    return ctx;
}

void ensure_valid_file_paths(
    const std::string& input_path,
    const std::string& output_path,
    const char* context
) {
    namespace fs = std::filesystem;
    const fs::path in_p(input_path);
    const fs::path out_p(output_path);

    std::error_code ec;
    if (fs::equivalent(in_p, out_p, ec) && !ec) {
        throw std::runtime_error(
            std::string(context) + ": input and output paths refer to the same file");
    }

    if (in_p.lexically_normal() == out_p.lexically_normal()) {
        throw std::runtime_error(
            std::string(context) + ": input and output paths refer to the same file");
    }

    std::error_code ec_in;
    std::error_code ec_out;
    const fs::path can_in = fs::weakly_canonical(in_p, ec_in);
    const fs::path can_out = fs::weakly_canonical(out_p, ec_out);
    if (!ec_in && !ec_out && can_in == can_out) {
        throw std::runtime_error(
            std::string(context) + ": input and output paths refer to the same file");
    }

    ec.clear();
    if (fs::is_directory(in_p, ec) && !ec) {
        throw std::runtime_error(
            std::string(context) + ": input path is a directory");
    }

    ec.clear();
    if (fs::is_directory(out_p, ec) && !ec) {
        throw std::runtime_error(
            std::string(context) + ": output path is a directory");
    }
}

class TempOutputFile {
public:
    TempOutputFile(const std::filesystem::path& output_path, const char* context) {
        namespace fs = std::filesystem;
        const fs::path parent = output_path.parent_path();
        const std::string base = output_path.filename().string();
        static constexpr char kHex[] = "0123456789abcdef";

        for (int attempt = 0; attempt < 16; ++attempt) {
            uint8_t rnd[8]{};
            if (RAND_bytes(rnd, static_cast<int>(sizeof(rnd))) != 1) {
                throw std::runtime_error(std::string(context) + ": RAND_bytes temp filename failed");
            }
            std::string suffix;
            suffix.reserve(sizeof(rnd) * 2);
            for (uint8_t byte : rnd) {
                suffix.push_back(kHex[(byte >> 4) & 0x0F]);
                suffix.push_back(kHex[byte & 0x0F]);
            }
            fs::path candidate = parent / ("." + base + ".dcc_tmp." + suffix);
#if defined(_WIN32)
            HANDLE h = ::CreateFileW(
                candidate.c_str(),
                GENERIC_WRITE,
                0, // Exclusive sharing while open
                nullptr,
                CREATE_NEW,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                handle_ = h;
                path_ = std::move(candidate);
                return;
            }
            const DWORD err = ::GetLastError();
            if (err == ERROR_FILE_EXISTS || err == ERROR_ALREADY_EXISTS) {
                continue;
            }
            throw std::runtime_error(
                std::string(context) + ": cannot create temporary output file (Win32 error " +
                std::to_string(err) + ")");
#else
            int flags = O_WRONLY | O_CREAT | O_EXCL;
#  ifdef O_CLOEXEC
            flags |= O_CLOEXEC;
#  endif
            int fd = ::open(candidate.c_str(), flags, S_IRUSR | S_IWUSR);
            if (fd >= 0) {
                fd_ = fd;
                path_ = std::move(candidate);
                return;
            }
            if (errno == EEXIST) {
                continue;
            }
            throw std::runtime_error(
                std::string(context) + ": cannot create temporary output file: " + std::strerror(errno));
#endif
        }
        throw std::runtime_error(
            std::string(context) + ": failed to allocate unique temporary output file");
    }

    ~TempOutputFile() {
        close_noexcept();
        if (!committed_ && !path_.empty()) {
            std::error_code ec;
            std::filesystem::remove(path_, ec);
        }
    }

    TempOutputFile(const TempOutputFile&) = delete;
    TempOutputFile& operator=(const TempOutputFile&) = delete;

    const std::filesystem::path& path() const noexcept { return path_; }

    void write_all(const void* data, size_t size, const char* context) {
        if (size == 0) {
            return;
        }
        const auto* ptr = static_cast<const uint8_t*>(data);
        size_t remaining = size;
#if defined(_WIN32)
        while (remaining > 0) {
            const DWORD to_write = static_cast<DWORD>(
                std::min<size_t>(remaining, static_cast<size_t>(std::numeric_limits<DWORD>::max())));
            DWORD written = 0;
            if (!::WriteFile(handle_, ptr, to_write, &written, nullptr) || written == 0) {
                throw std::runtime_error(
                    std::string(context) + ": write failed (Win32 error " +
                    std::to_string(::GetLastError()) + ")");
            }
            ptr += written;
            remaining -= static_cast<size_t>(written);
        }
#else
        while (remaining > 0) {
            const size_t chunk = std::min<size_t>(
                remaining, static_cast<size_t>(std::numeric_limits<ssize_t>::max()));
            const ssize_t written = ::write(fd_, ptr, chunk);
            if (written < 0) {
                if (errno == EINTR) {
                    continue;
                }
                throw std::runtime_error(
                    std::string(context) + ": write failed: " + std::strerror(errno));
            }
            if (written == 0) {
                throw std::runtime_error(std::string(context) + ": write returned zero bytes");
            }
            ptr += static_cast<size_t>(written);
            remaining -= static_cast<size_t>(written);
        }
#endif
    }

    void write_u32(uint32_t value, const char* context) {
        write_all(&value, sizeof(value), context);
    }

    void publish(const std::filesystem::path& output_path, const char* context) {
        close_checked(context);
#if defined(_WIN32)
        if (!::MoveFileExW(path_.c_str(), output_path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            throw std::runtime_error(
                std::string(context) + ": failed to publish output file (Win32 error " +
                std::to_string(::GetLastError()) + ")");
        }
#else
        std::error_code ec;
        std::filesystem::rename(path_, output_path, ec);
        if (ec) {
            throw std::runtime_error(
                std::string(context) + ": failed to publish output file: " + ec.message());
        }
#endif
        committed_ = true;
    }

private:
    void close_noexcept() noexcept {
#if defined(_WIN32)
        if (handle_ != INVALID_HANDLE_VALUE) {
            ::CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
#else
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
#endif
    }

    void close_checked(const char* context) {
#if defined(_WIN32)
        if (handle_ != INVALID_HANDLE_VALUE) {
            const HANDLE h = handle_;
            handle_ = INVALID_HANDLE_VALUE;
            if (!::CloseHandle(h)) {
                throw std::runtime_error(
                    std::string(context) + ": close failed (Win32 error " +
                    std::to_string(::GetLastError()) + ")");
            }
        }
#else
        if (fd_ >= 0) {
            const int fd = fd_;
            fd_ = -1;
            if (::close(fd) != 0) {
                throw std::runtime_error(
                    std::string(context) + ": close failed: " + std::strerror(errno));
            }
        }
#endif
    }

    std::filesystem::path path_;
#if defined(_WIN32)
    HANDLE handle_ = INVALID_HANDLE_VALUE;
#else
    int fd_ = -1;
#endif
    bool committed_ = false;
};

} // namespace

// --- EncryptedBlob Serialization ---

std::vector<uint8_t> EncryptedBlob::serialize() const {
    std::vector<uint8_t> out;
    out.reserve(4 * 4 + salt.size() + iv.size() + tag.size() + ciphertext.size());

    auto write_len_prefixed = [&out](const std::vector<uint8_t>& vec) {
        if (vec.size() > std::numeric_limits<uint32_t>::max()) {
            throw std::runtime_error("Serialize: field length exceeds uint32_t maximum");
        }
        uint32_t len = static_cast<uint32_t>(vec.size());
        out.insert(out.end(),
            reinterpret_cast<const uint8_t*>(&len),
            reinterpret_cast<const uint8_t*>(&len) + 4);
        out.insert(out.end(), vec.begin(), vec.end());
    };

    write_len_prefixed(salt);
    write_len_prefixed(iv);
    write_len_prefixed(tag);
    write_len_prefixed(ciphertext);

    return out;
}

EncryptedBlob EncryptedBlob::deserialize(const std::vector<uint8_t>& data) {
    return deserialize(data.data(), data.size());
}

EncryptedBlob EncryptedBlob::deserialize(const uint8_t* data, size_t size) {
    if (size > 0 && !data) {
        throw std::runtime_error("Deserialize: null data pointer");
    }
    EncryptedBlob blob;
    size_t offset = 0;

    auto read_len_prefixed = [&data, &offset, size](std::vector<uint8_t>& vec) {
        if (size - offset < 4) throw std::runtime_error("Deserialize: truncated length prefix");
        uint32_t len;
        std::memcpy(&len, data + offset, 4);
        offset += 4;
        if (len > size - offset) throw std::runtime_error("Deserialize: truncated data");
        vec.assign(data + offset, data + offset + len);
        offset += len;
    };

    read_len_prefixed(blob.salt);
    read_len_prefixed(blob.iv);
    read_len_prefixed(blob.tag);
    read_len_prefixed(blob.ciphertext);

    if (offset != size) {
        throw std::runtime_error("Deserialize: trailing data after blob");
    }
    return blob;
}

void EncryptedBlob::saveToFile(const std::string& path) const {
    auto data = serialize();
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) throw std::runtime_error("saveToFile: cannot open " + path);
    if (!data.empty()) {
        ofs.write(reinterpret_cast<const char*>(data.data()), checked_streamsize(data.size(), "saveToFile"));
    }
    if (!ofs) throw std::runtime_error("saveToFile: write failed");
}

EncryptedBlob EncryptedBlob::loadFromFile(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) throw std::runtime_error("loadFromFile: cannot open " + path);
    size_t size = checked_tellg_size(ifs, "loadFromFile");
    ifs.seekg(0);
    std::vector<uint8_t> data(size);
    if (size > 0) {
        ifs.read(reinterpret_cast<char*>(data.data()), checked_streamsize(size, "loadFromFile"));
    }
    if (!ifs) throw std::runtime_error("loadFromFile: read failed");
    return deserialize(data);
}

// --- CryptoEngine Implementation ---

std::vector<uint8_t> CryptoEngine::derive_key(const std::string& password, const std::vector<uint8_t>& salt) {
    DCC_SCOPED_TIMER_CAT("CryptoEngine::derive_key", Crypto, Debug);
    DCC_DEBUG(Crypto, "Deriving key: password_len=%zu, salt_len=%zu, iterations=%d",
              password.size(), salt.size(), PBKDF2_ITER);

    if (password.empty()) {
        DCC_ERROR(Crypto, "Password cannot be empty");
        throw std::runtime_error("Password cannot be empty");
    }
    if (salt.size() != SALT_LEN) {
        DCC_ERROR(Crypto, "Invalid salt size: %zu", salt.size());
        throw std::runtime_error("Salt must be 16 bytes");
    }

    std::vector<uint8_t> key;
    try {
        key = pbkdf2_hmac_sha256(password, salt, PBKDF2_ITER, KEY_LEN);
    } catch (const std::exception& e) {
        DCC_ERROR(Crypto, "PKCS5_PBKDF2_HMAC failed: %s", e.what());
        throw;
    }
    DCC_TRACE(Crypto, "Key derived successfully");
    return key;
}

EncryptedBlob CryptoEngine::encrypt(const std::vector<uint8_t>& plaintext, const std::string& password) {
    DCC_SCOPED_TIMER_CAT("CryptoEngine::encrypt", Crypto, Debug);
    DCC_DEBUG(Crypto, "Encrypting: plaintext_size=%zu, password_len=%zu", plaintext.size(), password.size());

    if (password.empty()) {
        DCC_ERROR(Crypto, "Password cannot be empty");
        throw std::runtime_error("Password cannot be empty");
    }
    if (plaintext.empty()) {
        DCC_ERROR(Crypto, "Plaintext cannot be empty");
        throw std::runtime_error("Plaintext cannot be empty");
    }
    int plaintext_in_len = checked_int_size(plaintext.size(), "encrypt plaintext");

    EncryptedBlob blob;
    blob.salt.resize(SALT_LEN);
    blob.iv.resize(IV_LEN);
    blob.tag.resize(TAG_LEN);
    blob.ciphertext.resize(plaintext.size());

    if (RAND_bytes(blob.salt.data(), SALT_LEN) != 1) {
        DCC_ERROR(Crypto, "RAND_bytes salt failed");
        throw std::runtime_error("RAND_bytes salt failed");
    }
    if (RAND_bytes(blob.iv.data(), IV_LEN) != 1) {
        DCC_ERROR(Crypto, "RAND_bytes iv failed");
        throw std::runtime_error("RAND_bytes iv failed");
    }

    auto key = derive_key(password, blob.salt);
    SecretVectorGuard key_guard{key};

    EvpCipherCtxPtr ctx = create_gcm_ctx(true, key, blob.iv.data(), checked_int_size(IV_LEN, "encrypt IV"));

    int len = 0;
    if (EVP_EncryptUpdate(ctx.get(), blob.ciphertext.data(), &len, plaintext.data(), plaintext_in_len) != 1 || len < 0) {
        throw std::runtime_error("EncryptUpdate failed");
    }
    int ciphertext_len = len;
    if (EVP_EncryptFinal_ex(ctx.get(), blob.ciphertext.data() + len, &len) != 1 ||
        len < 0 ||
        len > std::numeric_limits<int>::max() - ciphertext_len) {
        throw std::runtime_error("EncryptFinal failed");
    }
    ciphertext_len += len;
    blob.ciphertext.resize(static_cast<size_t>(ciphertext_len));

    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, checked_int_size(TAG_LEN, "encrypt tag"), blob.tag.data()) != 1) {
        throw std::runtime_error("GET_TAG failed");
    }
    DCC_DEBUG(Crypto, "Encryption complete: ciphertext=%zu bytes", blob.ciphertext.size());
    return blob;
}

std::vector<uint8_t> CryptoEngine::decrypt(const EncryptedBlob& blob, const std::string& password) {
    DCC_SCOPED_TIMER_CAT("CryptoEngine::decrypt", Crypto, Debug);
    DCC_DEBUG(Crypto, "Decrypting: ciphertext=%zu bytes, password_len=%zu",
              blob.ciphertext.size(), password.size());

    if (password.empty()) {
        DCC_ERROR(Crypto, "Password cannot be empty");
        throw std::runtime_error("Password cannot be empty");
    }
    if (blob.ciphertext.empty()) {
        DCC_ERROR(Crypto, "Ciphertext cannot be empty");
        throw std::runtime_error("Ciphertext cannot be empty");
    }
    if (blob.salt.size() != SALT_LEN) {
        DCC_ERROR(Crypto, "Invalid salt size: %zu", blob.salt.size());
        throw std::runtime_error("Invalid salt size");
    }
    if (blob.iv.size() != IV_LEN) {
        DCC_ERROR(Crypto, "Invalid IV size: %zu", blob.iv.size());
        throw std::runtime_error("Invalid IV size");
    }
    if (blob.tag.size() != TAG_LEN) {
        DCC_ERROR(Crypto, "Invalid tag size: %zu", blob.tag.size());
        throw std::runtime_error("Invalid tag size");
    }
    int ciphertext_in_len = checked_int_size(blob.ciphertext.size(), "decrypt ciphertext");

    auto key = derive_key(password, blob.salt);
    SecretVectorGuard key_guard{key};
    std::vector<uint8_t> plaintext(blob.ciphertext.size());
    SecretVectorGuard plaintext_guard{plaintext};

    EvpCipherCtxPtr ctx = create_gcm_ctx(false, key, blob.iv.data(), checked_int_size(IV_LEN, "decrypt IV"));

    int len = 0;
    if (EVP_DecryptUpdate(ctx.get(), plaintext.data(), &len, blob.ciphertext.data(), ciphertext_in_len) != 1 || len < 0) {
        throw std::runtime_error("DecryptUpdate failed");
    }
    int plaintext_len = len;
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, checked_int_size(TAG_LEN, "decrypt tag"), const_cast<uint8_t*>(blob.tag.data())) != 1) {
        throw std::runtime_error("SET_TAG failed");
    }
    if (EVP_DecryptFinal_ex(ctx.get(), plaintext.data() + len, &len) != 1 ||
        len < 0 ||
        len > std::numeric_limits<int>::max() - plaintext_len) {
        DCC_ERROR(Crypto, "DecryptFinal failed (auth tag mismatch)");
        throw std::runtime_error("DecryptFinal failed (auth tag mismatch)");
    }
    plaintext_len += len;
    plaintext.resize(static_cast<size_t>(plaintext_len));
    plaintext_guard.release();

    DCC_DEBUG(Crypto, "Decryption complete: plaintext=%zu bytes", plaintext.size());
    return plaintext;
}

EncryptedBlob CryptoEngine::encryptSubmission(const std::string& json, const std::string& password) {
    std::vector<uint8_t> data(json.begin(), json.end());
    SecretVectorGuard data_guard{data};
    return encrypt(data, password);
}

std::string CryptoEngine::decryptSubmission(const EncryptedBlob& blob, const std::string& password) {
    auto data = decrypt(blob, password);
    SecretVectorGuard data_guard{data};
    return std::string(data.begin(), data.end());
}

// --- File Encryption/Decryption (Streaming) ---

void CryptoEngine::encryptFile(const std::string& input_path, const std::string& output_path, const std::string& password) {
    DCC_SCOPED_TIMER_CAT("CryptoEngine::encryptFile", Crypto, Info);
    DCC_INFO(Crypto, "Encrypting file: %s -> %s", input_path.c_str(), output_path.c_str());

    if (input_path.empty()) throw std::runtime_error("encryptFile: input path cannot be empty");
    if (output_path.empty()) throw std::runtime_error("encryptFile: output path cannot be empty");
    if (password.empty()) throw std::runtime_error("encryptFile: password cannot be empty");
    static_assert(CHUNK_SIZE <= static_cast<size_t>(std::numeric_limits<int>::max()), "CHUNK_SIZE must fit in int");
    static_assert(CHUNK_SIZE <= static_cast<size_t>(std::numeric_limits<std::streamsize>::max()), "CHUNK_SIZE must fit in streamsize");

    ensure_valid_file_paths(input_path, output_path, "encryptFile");

    std::ifstream ifs(input_path, std::ios::binary);
    if (!ifs) {
        DCC_ERROR(Crypto, "Cannot open input file: %s", input_path.c_str());
        throw std::runtime_error("encryptFile: cannot open input " + input_path);
    }

    // Generate salt and IV before creating output temp file
    std::vector<uint8_t> salt(SALT_LEN), iv(IV_LEN);
    SecretVectorGuard salt_guard{salt};
    SecretVectorGuard iv_guard{iv};
    if (RAND_bytes(salt.data(), checked_int_size(SALT_LEN, "encryptFile salt")) != 1) {
        DCC_ERROR(Crypto, "RAND_bytes salt failed");
        throw std::runtime_error("RAND_bytes salt failed");
    }
    if (RAND_bytes(iv.data(), checked_int_size(IV_LEN, "encryptFile IV")) != 1) {
        DCC_ERROR(Crypto, "RAND_bytes iv failed");
        throw std::runtime_error("RAND_bytes iv failed");
    }

    auto key = derive_key(password, salt);
    SecretVectorGuard key_guard{key};

    EvpCipherCtxPtr ctx = create_gcm_ctx(true, key, iv.data(), checked_int_size(IV_LEN, "encryptFile IV"));

    const std::filesystem::path out_p(output_path);
    TempOutputFile temp_out(out_p, "encryptFile");
    DCC_TRACE(Crypto, "Writing encrypted temp file: %s", temp_out.path().string().c_str());

    // Write header: salt_len(4) + salt + iv_len(4) + iv
    temp_out.write_u32(static_cast<uint32_t>(SALT_LEN), "encryptFile header");
    temp_out.write_all(salt.data(), SALT_LEN, "encryptFile header");
    temp_out.write_u32(static_cast<uint32_t>(IV_LEN), "encryptFile header");
    temp_out.write_all(iv.data(), IV_LEN, "encryptFile header");

    std::vector<uint8_t> in_buf(CHUNK_SIZE);
    SecretVectorGuard in_buf_guard{in_buf};
    std::vector<uint8_t> out_buf(CHUNK_SIZE + 16); // extra space for GCM
#if DCC_ENABLE_DEBUG_LOG
    size_t total_bytes = 0;
#endif

    const std::streamsize max_chunk = checked_streamsize(CHUNK_SIZE, "encryptFile");
    while (true) {
        ifs.read(reinterpret_cast<char*>(in_buf.data()), max_chunk);
        std::streamsize read_bytes = ifs.gcount();
        if (ifs.bad() || (ifs.fail() && !ifs.eof())) {
            DCC_ERROR(Crypto, "Input read failed in encryptFile");
            throw std::runtime_error("encryptFile: failed reading input file");
        }
        if (read_bytes < 0 || read_bytes > max_chunk) {
            throw std::runtime_error("encryptFile: read exceeded chunk size");
        }
        if (read_bytes > 0) {
            int out_len = 0;
            int in_len = checked_int_size(static_cast<size_t>(read_bytes), "encryptFile chunk");
            if (EVP_EncryptUpdate(ctx.get(), out_buf.data(), &out_len, in_buf.data(), in_len) != 1 || out_len < 0) {
                DCC_ERROR(Crypto, "EncryptUpdate failed");
                throw std::runtime_error("EncryptUpdate failed");
            }
            if (out_len > 0) {
                temp_out.write_all(out_buf.data(), static_cast<size_t>(out_len), "encryptFile chunk");
            }
#if DCC_ENABLE_DEBUG_LOG
            total_bytes += static_cast<size_t>(read_bytes);
#endif
        }
        if (ifs.eof()) {
            break;
        }
    }

    // Finalize
    int final_len = 0;
    if (EVP_EncryptFinal_ex(ctx.get(), out_buf.data(), &final_len) != 1 || final_len < 0) {
        throw std::runtime_error("EncryptFinal failed");
    }
    if (final_len > 0) {
        temp_out.write_all(out_buf.data(), static_cast<size_t>(final_len), "encryptFile final");
    }

    // Get and write tag at the end
    std::vector<uint8_t> tag(TAG_LEN);
    SecretVectorGuard tag_guard{tag};
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, checked_int_size(TAG_LEN, "encryptFile tag"), tag.data()) != 1) {
        throw std::runtime_error("GET_TAG failed");
    }

    // Write tag_len + tag at the end
    temp_out.write_u32(static_cast<uint32_t>(TAG_LEN), "encryptFile tag");
    temp_out.write_all(tag.data(), TAG_LEN, "encryptFile tag");

    temp_out.publish(out_p, "encryptFile");
    DCC_INFO(Crypto, "File encrypted: %zu bytes written", total_bytes);
}

void CryptoEngine::decryptFile(const std::string& input_path, const std::string& output_path, const std::string& password) {
    DCC_SCOPED_TIMER_CAT("CryptoEngine::decryptFile", Crypto, Info);
    DCC_INFO(Crypto, "Decrypting file: %s -> %s", input_path.c_str(), output_path.c_str());

    if (input_path.empty()) throw std::runtime_error("decryptFile: input path cannot be empty");
    if (output_path.empty()) throw std::runtime_error("decryptFile: output path cannot be empty");
    if (password.empty()) throw std::runtime_error("decryptFile: password cannot be empty");
    static_assert(CHUNK_SIZE <= static_cast<size_t>(std::numeric_limits<int>::max()), "CHUNK_SIZE must fit in int");
    static_assert(CHUNK_SIZE <= static_cast<size_t>(std::numeric_limits<std::streamsize>::max()), "CHUNK_SIZE must fit in streamsize");

    ensure_valid_file_paths(input_path, output_path, "decryptFile");

    std::ifstream ifs(input_path, std::ios::binary);
    if (!ifs) {
        DCC_ERROR(Crypto, "Cannot open input file: %s", input_path.c_str());
        throw std::runtime_error("decryptFile: cannot open input " + input_path);
    }

    // Read and validate header + tag BEFORE touching destination or temp file
    auto read_u32 = [&ifs]() -> uint32_t {
        uint32_t v;
        ifs.read(reinterpret_cast<char*>(&v), 4);
        if (!ifs || ifs.gcount() != 4) throw std::runtime_error("decryptFile: truncated header");
        return v;
    };

    uint32_t salt_len = read_u32();
    if (salt_len != SALT_LEN) throw std::runtime_error("decryptFile: invalid salt length");
    std::vector<uint8_t> salt(salt_len);
    SecretVectorGuard salt_guard{salt};
    ifs.read(reinterpret_cast<char*>(salt.data()), checked_streamsize(salt_len, "decryptFile salt"));
    if (!ifs || ifs.gcount() != checked_streamsize(salt_len, "decryptFile salt")) {
        throw std::runtime_error("decryptFile: truncated salt");
    }

    uint32_t iv_len = read_u32();
    if (iv_len != IV_LEN) throw std::runtime_error("decryptFile: invalid IV length");
    std::vector<uint8_t> iv(iv_len);
    SecretVectorGuard iv_guard{iv};
    ifs.read(reinterpret_cast<char*>(iv.data()), checked_streamsize(iv_len, "decryptFile IV"));
    if (!ifs || ifs.gcount() != checked_streamsize(iv_len, "decryptFile IV")) {
        throw std::runtime_error("decryptFile: truncated IV");
    }

    // Get file size to calculate ciphertext size (file - header - tag_len - tag)
    ifs.seekg(0, std::ios::end);
    size_t file_size = checked_tellg_size(ifs, "decryptFile");

    size_t header_size = 4 + salt_len + 4 + iv_len; // salt_len + salt + iv_len + iv
    if (file_size < header_size + 4 + TAG_LEN) throw std::runtime_error("decryptFile: file too small");

    // Read tag from end
    ifs.seekg(checked_streamoff(file_size - 4 - TAG_LEN, "decryptFile"));
    if (!ifs) throw std::runtime_error("decryptFile: failed to seek to tag");
    uint32_t tag_len = read_u32();
    if (tag_len != TAG_LEN) throw std::runtime_error("decryptFile: invalid tag length at end");
    std::vector<uint8_t> tag(TAG_LEN);
    SecretVectorGuard tag_guard{tag};
    ifs.read(reinterpret_cast<char*>(tag.data()), checked_streamsize(TAG_LEN, "decryptFile tag"));
    if (!ifs || ifs.gcount() != checked_streamsize(TAG_LEN, "decryptFile tag")) {
        throw std::runtime_error("decryptFile: truncated tag");
    }

    size_t ciphertext_size = file_size - header_size - 4 - TAG_LEN;
    DCC_DEBUG(Crypto, "Ciphertext size: %zu bytes", ciphertext_size);

    // Seek to ciphertext start (after header)
    ifs.seekg(checked_streamoff(header_size, "decryptFile"));
    if (!ifs) throw std::runtime_error("decryptFile: failed to seek to ciphertext");

    auto key = derive_key(password, salt);
    SecretVectorGuard key_guard{key};

    EvpCipherCtxPtr ctx = create_gcm_ctx(false, key, iv.data(), checked_int_size(IV_LEN, "decryptFile IV"));

    // Set expected tag
    if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, checked_int_size(TAG_LEN, "decryptFile tag"), tag.data()) != 1) {
        DCC_ERROR(Crypto, "SET_TAG failed");
        throw std::runtime_error("SET_TAG failed");
    }

    // Stream decrypted output to an exclusive temporary file; publish only after auth tag verification succeeds
    const std::filesystem::path out_p(output_path);
    TempOutputFile temp_out(out_p, "decryptFile");
    DCC_TRACE(Crypto, "Writing decrypted temp file: %s", temp_out.path().string().c_str());

    std::vector<uint8_t> in_buf(CHUNK_SIZE);
    std::vector<uint8_t> out_buf(CHUNK_SIZE);
    SecretVectorGuard out_buf_guard{out_buf};
#if DCC_ENABLE_DEBUG_LOG
    size_t total_bytes = 0;
#endif
    size_t remaining = ciphertext_size;

    while (remaining > 0) {
        size_t to_read = std::min(CHUNK_SIZE, remaining);
        std::streamsize expected_read = checked_streamsize(to_read, "decryptFile");
        ifs.read(reinterpret_cast<char*>(in_buf.data()), expected_read);
        std::streamsize read_bytes = ifs.gcount();
        if (ifs.bad() || ifs.fail() || read_bytes != expected_read) {
            throw std::runtime_error("decryptFile: unexpected EOF or read failure while reading ciphertext");
        }

        int out_len = 0;
        int in_len = checked_int_size(static_cast<size_t>(read_bytes), "decryptFile chunk");
        if (EVP_DecryptUpdate(ctx.get(), out_buf.data(), &out_len, in_buf.data(), in_len) != 1 || out_len < 0) {
            DCC_ERROR(Crypto, "DecryptUpdate failed");
            throw std::runtime_error("DecryptUpdate failed");
        }
        if (out_len > 0) {
            temp_out.write_all(out_buf.data(), static_cast<size_t>(out_len), "decryptFile chunk");
        }
        remaining -= static_cast<size_t>(read_bytes);
#if DCC_ENABLE_DEBUG_LOG
        total_bytes += static_cast<size_t>(read_bytes);
#endif
    }

    // Finalize (verifies authentication tag before publishing destination file)
    int final_len = 0;
    if (EVP_DecryptFinal_ex(ctx.get(), out_buf.data(), &final_len) != 1 || final_len < 0) {
        DCC_ERROR(Crypto, "DecryptFinal failed (auth tag mismatch)");
        throw std::runtime_error("DecryptFinal failed (auth tag mismatch)");
    }
    if (final_len > 0) {
        temp_out.write_all(out_buf.data(), static_cast<size_t>(final_len), "decryptFile final");
    }

    temp_out.publish(out_p, "decryptFile");
    DCC_INFO(Crypto, "File decrypted: %zu bytes written", total_bytes);
}

// --- Test Vectors ---

std::vector<CryptoEngine::TestVector> CryptoEngine::getPBKDF2TestVectors() {
    // PBKDF2-HMAC-SHA256 test vectors (RFC 6070 input patterns with SHA-256)
    return {
        {
            "password",
            {0x73, 0x61, 0x6c, 0x74}, // "salt"
            1,
            {0x12, 0x0f, 0xb6, 0xcf, 0xfc, 0xf8, 0xb3, 0x2c, 0x43, 0xe7, 0x22, 0x52, 0x56, 0xc4, 0xf8, 0x37, 0xa8, 0x65, 0x48, 0xc9, 0x2c, 0xcc, 0x35, 0x48, 0x08, 0x05, 0x98, 0x7c, 0xb7, 0x0b, 0xe1, 0x7b}
        },
        {
            "password",
            {0x73, 0x61, 0x6c, 0x74}, // "salt"
            2,
            {0xae, 0x4d, 0x0c, 0x95, 0xaf, 0x6b, 0x46, 0xd3, 0x2d, 0x0a, 0xdf, 0xf9, 0x28, 0xf0, 0x6d, 0xd0, 0x2a, 0x30, 0x3f, 0x8e, 0xf3, 0xc2, 0x51, 0xdf, 0xd6, 0xe2, 0xd8, 0x5a, 0x95, 0x47, 0x4c, 0x43}
        },
        {
            "password",
            {0x73, 0x61, 0x6c, 0x74}, // "salt"
            4096,
            {0xc5, 0xe4, 0x78, 0xd5, 0x92, 0x88, 0xc8, 0x41, 0xaa, 0x53, 0x0d, 0xb6, 0x84, 0x5c, 0x4c, 0x8d, 0x96, 0x28, 0x93, 0xa0, 0x01, 0xce, 0x4e, 0x11, 0xa4, 0x96, 0x38, 0x73, 0xaa, 0x98, 0x13, 0x4a}
        }
    };
}

bool CryptoEngine::verifyTestVectors() {
    auto vectors = getPBKDF2TestVectors();
    for (const auto& tv : vectors) {
        auto derived = pbkdf2_hmac_sha256(
            tv.password, tv.salt, tv.iterations, tv.expected_key.size());
        bool match = (derived.size() == tv.expected_key.size()) &&
                     constantTimeEqual(derived, tv.expected_key);
        secureClear(derived);
        if (!match) {
            DCC_ERROR(Crypto, "PBKDF2 test vector failed (iterations=%d)", tv.iterations);
            return false;
        }
    }
    return true;
}

// --- Secure Memory Utilities ---

void CryptoEngine::secureClear(std::vector<uint8_t>& data) {
    if (!data.empty()) {
        OPENSSL_cleanse(data.data(), data.size());
        data.clear();
    }
}

void CryptoEngine::secureClear(std::string& data) {
    if (!data.empty()) {
        OPENSSL_cleanse(data.data(), data.size());
        data.clear();
    }
}

bool CryptoEngine::constantTimeEqual(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    return constantTimeEqual(a.data(), b.data(), a.size());
}

bool CryptoEngine::constantTimeEqual(const uint8_t* a, const uint8_t* b, size_t len) {
    if (len == 0) {
        return true;
    }
    if (!a || !b) {
        return false;
    }
    // Use OpenSSL's constant-time comparison
    return CRYPTO_memcmp(a, b, len) == 0;
}

// --- In-Memory Decrypt and Parse (streaming format compatible with encryptFile) ---

TestPaper CryptoEngine::decrypt_and_parse(const std::string& enc_path, const std::string& password) {
    DCC_SCOPED_TIMER_CAT("CryptoEngine::decrypt_and_parse", Crypto, Info);
    DCC_INFO(Crypto, "Decrypting and parsing: %s", enc_path.c_str());
    
    DCC_assert_msg(!enc_path.empty(), "Encrypted file path cannot be empty");
    DCC_assert_msg(!password.empty(), "Password cannot be empty");
    
    std::ifstream ifs(enc_path, std::ios::binary);
    if (!ifs) {
        DCC_ERROR(Crypto, "Cannot open input file: %s", enc_path.c_str());
        throw std::runtime_error("decrypt_and_parse: cannot open input " + enc_path);
    }
    
    // Read header: salt_len(4) + salt + iv_len(4) + iv
    auto read_u32 = [&ifs]() -> uint32_t {
        uint32_t v;
        ifs.read(reinterpret_cast<char*>(&v), 4);
        if (!ifs) throw std::runtime_error("decrypt_and_parse: truncated header");
        return v;
    };
    
    uint32_t salt_len = read_u32();
    DCC_assert_msg(salt_len == SALT_LEN, "Invalid salt length in file");
    if (salt_len != SALT_LEN) throw std::runtime_error("decrypt_and_parse: invalid salt length");
    std::vector<uint8_t> salt(salt_len);
    ifs.read(reinterpret_cast<char*>(salt.data()), salt_len);
    
    uint32_t iv_len = read_u32();
    DCC_assert_msg(iv_len == IV_LEN, "Invalid IV length in file");
    if (iv_len != IV_LEN) throw std::runtime_error("decrypt_and_parse: invalid IV length");
    std::vector<uint8_t> iv(iv_len);
    ifs.read(reinterpret_cast<char*>(iv.data()), iv_len);
    
    // Get file size to calculate ciphertext size (file - header - tag_len - tag)
    ifs.seekg(0, std::ios::end);
    size_t file_size = ifs.tellg();
    
    size_t header_size = 4 + salt_len + 4 + iv_len; // salt_len + salt + iv_len + iv
    DCC_assert_msg(file_size >= header_size + 4 + TAG_LEN, "File too small for encrypted content");
    if (file_size < header_size + 4 + TAG_LEN) throw std::runtime_error("decrypt_and_parse: file too small");
    
    // Read tag from end
    ifs.seekg(file_size - 4 - TAG_LEN);
    uint32_t tag_len = read_u32();
    DCC_assert_msg(tag_len == TAG_LEN, "Invalid tag length at end of file");
    if (tag_len != TAG_LEN) throw std::runtime_error("decrypt_and_parse: invalid tag length at end");
    std::vector<uint8_t> tag(TAG_LEN);
    ifs.read(reinterpret_cast<char*>(tag.data()), TAG_LEN);
    
    size_t ciphertext_size = file_size - header_size - 4 - TAG_LEN;
    DCC_DEBUG(Crypto, "Ciphertext size: %zu bytes", ciphertext_size);
    
    // Seek to ciphertext start (after header)
    ifs.seekg(header_size);
    
    auto key = derive_key(password, salt);
    
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) { secureClear(key); DCC_ERROR(Crypto, "EVP_CIPHER_CTX_new failed"); throw std::runtime_error("EVP_CIPHER_CTX_new failed"); }
    if (EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) { EVP_CIPHER_CTX_free(ctx); secureClear(key); throw std::runtime_error("DecryptInit failed"); }
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, IV_LEN, nullptr) != 1) { EVP_CIPHER_CTX_free(ctx); secureClear(key); throw std::runtime_error("SET_IVLEN failed"); }
    if (EVP_DecryptInit_ex(ctx, nullptr, nullptr, key.data(), iv.data()) != 1) { EVP_CIPHER_CTX_free(ctx); secureClear(key); throw std::runtime_error("DecryptInit key/iv failed"); }
    
    // Set expected tag
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, TAG_LEN, tag.data()) != 1) { EVP_CIPHER_CTX_free(ctx); secureClear(key); DCC_ERROR(Crypto, "SET_TAG failed"); throw std::runtime_error("SET_TAG failed"); }
    
    // Decrypt directly into memory buffer
    std::vector<uint8_t> plaintext;
    plaintext.reserve(ciphertext_size);
    
    std::vector<uint8_t> in_buf(CHUNK_SIZE);
    std::vector<uint8_t> out_buf(CHUNK_SIZE);
    size_t remaining = ciphertext_size;
    
    while (remaining > 0) {
        size_t to_read = std::min(CHUNK_SIZE, remaining);
        ifs.read(reinterpret_cast<char*>(in_buf.data()), to_read);
        std::streamsize read_bytes = ifs.gcount();
        if (read_bytes <= 0) break;
        
        int out_len = 0;
        if (EVP_DecryptUpdate(ctx, out_buf.data(), &out_len, in_buf.data(), read_bytes) != 1) {
            EVP_CIPHER_CTX_free(ctx); secureClear(key); secureClear(plaintext); DCC_ERROR(Crypto, "DecryptUpdate failed"); throw std::runtime_error("DecryptUpdate failed");
        }
        plaintext.insert(plaintext.end(), out_buf.data(), out_buf.data() + out_len);
        remaining -= read_bytes;
    }
    
    // Finalize (will verify tag)
    int final_len = 0;
    if (EVP_DecryptFinal_ex(ctx, out_buf.data(), &final_len) != 1) { 
        EVP_CIPHER_CTX_free(ctx); secureClear(key); secureClear(plaintext); 
        DCC_ERROR(Crypto, "DecryptFinal failed (auth tag mismatch)");
        throw std::runtime_error("DecryptFinal failed (auth tag mismatch)"); 
    }
    plaintext.insert(plaintext.end(), out_buf.data(), out_buf.data() + final_len);
    EVP_CIPHER_CTX_free(ctx);
    
    // Convert to string for YAML parsing
    std::string yaml_content(plaintext.begin(), plaintext.end());
    
    // SECURELY CLEAR plaintext bytes IMMEDIATELY after use
    secureClear(plaintext);
    secureClear(key);
    secureClear(salt);
    secureClear(iv);
    secureClear(tag);
    
    // Parse YAML from string (in memory, no temp file)
    TestPaper paper = TestParser::parse_from_string(yaml_content);
    
    // Clear the YAML string too
    secureClear(yaml_content);
    
    DCC_INFO(Crypto, "Successfully decrypted and parsed test paper: %s", paper.title.c_str());
    return paper;
}

} // namespace dcc