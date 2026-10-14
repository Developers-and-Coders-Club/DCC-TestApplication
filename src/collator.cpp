#include "collator.h"
#include "crypto.h"
#include <filesystem>
#include <fstream>
#include <random>
#include <algorithm>
#include <sstream>
#include <iomanip>

namespace dcc {
namespace fs = std::filesystem;

static std::vector<Submission> load_and_decrypt(const std::string& input_dir, const std::string& master_password) {
    std::vector<Submission> subs;
    for (const auto& entry : fs::directory_iterator(input_dir)) {
        if (entry.path().extension() != ".exam") continue;
        std::ifstream ifs(entry.path(), std::ios::binary);
        // Stub: real impl reads EncryptedBlob binary format
        // For now, skip actual decryption - will implement in Task 5
    }
    return subs;
}

static void export_csv(const std::vector<Submission>& subs, const std::string& out_path) {
    std::ofstream ofs(out_path);
    ofs << "student_name,student_id,test_title,answers_json,submitted_at\n";
    for (const auto& s : subs) {
        ofs << s.student_name << ',' << s.student_id << ',' << s.test_title << ','
            << '"' << s.answers_json << '"' << ',' << s.submitted_at << '\n';
    }
}

void Collator::run(const std::string& input_dir,
                   const std::string& output_dir,
                   const std::string& master_password,
                   int num_checkers,
                   const std::string& format) {
    // Stub implementation - full implementation in Task 5
    (void)input_dir; (void)output_dir; (void)master_password; (void)num_checkers; (void)format;
}

} // namespace dcc