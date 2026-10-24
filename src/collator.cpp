#include "collator.h"
#include "crypto.h"
#include "debug.h"
#include <filesystem>
#include <fstream>
#include <random>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <nlohmann/json.hpp>

namespace dcc {
namespace fs = std::filesystem;
using json = nlohmann::json;

struct ParsedSubmission {
    Submission submission;
    std::string raw_json;
};

static std::vector<ParsedSubmission> load_and_decrypt(const std::string& input_dir, const std::string& master_password) {
    DCC_SCOPED_TIMER_CAT("Collator::load_and_decrypt", Collator, Info);
    DCC_INFO(Collator, "Loading submissions from: %s", input_dir.c_str());
    
    DCC_assert_msg(!input_dir.empty(), "Input directory cannot be empty");
    DCC_assert_msg(!master_password.empty(), "Master password cannot be empty");
    
    std::vector<ParsedSubmission> subs;
    
    try {
        for (const auto& entry : fs::directory_iterator(input_dir)) {
            if (entry.path().extension() != ".exam") continue;
            
            DCC_DEBUG(Collator, "Processing file: %s", entry.path().string().c_str());
            
            try {
                // Load encrypted blob
                EncryptedBlob blob = EncryptedBlob::loadFromFile(entry.path().string());
                DCC_DEBUG(Collator, "Loaded blob: %zu bytes ciphertext", blob.ciphertext.size());
                
                // Decrypt
                std::string decrypted_json = CryptoEngine::decryptSubmission(blob, master_password);
                DCC_DEBUG(Collator, "Decrypted JSON: %zu chars", decrypted_json.size());
                
                // Parse JSON
                json j = json::parse(decrypted_json);
                
                ParsedSubmission ps;
                ps.raw_json = decrypted_json;
                ps.submission.student_name = j.value("student_name", "");
                ps.submission.student_id = j.value("student_id", "");
                // Support both test_title (legacy) and exam_title (from student UI)
                ps.submission.test_title = j.value("test_title", j.value("exam_title", ""));
                ps.submission.answers_json = j.value("answers", json::object()).dump();
                
                // Handle submitted_at which could be number or string
                if (j.contains("submitted_at")) {
                    if (j["submitted_at"].is_number()) {
                        ps.submission.submitted_at = std::to_string(j["submitted_at"].get<int64_t>());
                    } else {
                        ps.submission.submitted_at = j["submitted_at"].get<std::string>();
                    }
                } else {
                    ps.submission.submitted_at = "";
                }
                
                DCC_DEBUG(Collator, "Parsed submission: student=%s, id=%s, test=%s", 
                         ps.submission.student_name.c_str(), 
                         ps.submission.student_id.c_str(),
                         ps.submission.test_title.c_str());
                
                subs.push_back(std::move(ps));
            } catch (const std::exception& e) {
                DCC_WARN(Collator, "Failed to process %s: %s", entry.path().string().c_str(), e.what());
                // Skip files that can't be decrypted/parsed
                continue;
            }
        }
    } catch (const std::exception& e) {
        DCC_ERROR(Collator, "Directory iteration failed: %s", e.what());
        throw;
    }
    
    DCC_INFO(Collator, "Loaded %zu valid submissions", subs.size());
    return subs;
}

static void shuffle_submissions(std::vector<ParsedSubmission>& subs) {
    DCC_DEBUG(Collator, "Shuffling %zu submissions", subs.size());
    DCC_assert_msg(!subs.empty(), "Cannot shuffle empty submission list");
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::shuffle(subs.begin(), subs.end(), gen);
}

static std::vector<std::vector<ParsedSubmission>> split_into_buckets(
    std::vector<ParsedSubmission>& subs, int num_checkers) {
    
    DCC_DEBUG(Collator, "Splitting %zu submissions into %d buckets", subs.size(), num_checkers);
    DCC_assert_msg(num_checkers > 0, "Number of checkers must be positive");
    
    std::vector<std::vector<ParsedSubmission>> buckets(num_checkers);
    
    if (subs.empty() || num_checkers <= 0) {
        DCC_WARN(Collator, "Empty submissions or invalid checker count");
        return buckets;
    }
    
    // Distribute evenly using round-robin
    for (size_t i = 0; i < subs.size(); ++i) {
        buckets[i % static_cast<size_t>(num_checkers)].push_back(std::move(subs[i]));
    }
    
    // Log bucket sizes
    for (size_t i = 0; i < buckets.size(); ++i) {
        DCC_DEBUG(Collator, "Bucket %zu (Checker %zu): %zu submissions", i, i + 1, buckets[i].size());
    }
    
    return buckets;
}

static void export_csv(const std::vector<ParsedSubmission>& subs, const std::string& out_path) {
    DCC_DEBUG(Collator, "Exporting CSV: %s (%zu submissions)", out_path.c_str(), subs.size());
    DCC_assert_msg(!out_path.empty(), "Output path cannot be empty");
    
    std::ofstream ofs(out_path);
    DCC_assert_msg(ofs.is_open(), "Failed to open CSV output file");
    if (!ofs) throw std::runtime_error("export_csv: cannot open " + out_path);
    
    ofs << "student_name,student_id,test_title,answers_json,submitted_at\n";
    for (const auto& ps : subs) {
        const auto& s = ps.submission;
        // Escape quotes in answers_json for CSV
        std::string escaped_answers = s.answers_json;
        std::replace(escaped_answers.begin(), escaped_answers.end(), '"', '\'');
        ofs << s.student_name << ',' << s.student_id << ',' << s.test_title << ','
            << '"' << escaped_answers << '"' << ',' << s.submitted_at << '\n';
    }
    DCC_DEBUG(Collator, "CSV export complete: %s", out_path.c_str());
}

static void export_html(const std::vector<ParsedSubmission>& subs, const std::string& out_path, int checker_num) {
    std::ofstream ofs(out_path);
    ofs << "<!DOCTYPE html>\n<html>\n<head>\n";
    ofs << "<meta charset=\"UTF-8\">\n";
    ofs << "<title>Checker " << checker_num << " - Submissions</title>\n";
    ofs << "<style>\n";
    ofs << "body { font-family: Arial, sans-serif; margin: 20px; }\n";
    ofs << "table { border-collapse: collapse; width: 100%; }\n";
    ofs << "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n";
    ofs << "th { background-color: #4CAF50; color: white; }\n";
    ofs << "tr:nth-child(even) { background-color: #f2f2f2; }\n";
    ofs << ".answers { font-family: monospace; font-size: 12px; max-width: 400px; overflow-wrap: break-word; }\n";
    ofs << "</style>\n</head>\n<body>\n";
    ofs << "<h1>Checker " << checker_num << " - Submissions (" << subs.size() << ")</h1>\n";
    ofs << "<table>\n";
    ofs << "<tr><th>#</th><th>Student Name</th><th>Student ID</th><th>Test Title</th><th>Submitted At</th><th>Answers</th></tr>\n";
    
    for (size_t i = 0; i < subs.size(); ++i) {
        const auto& s = subs[i].submission;
        ofs << "<tr>";
        ofs << "<td>" << (i + 1) << "</td>";
        ofs << "<td>" << s.student_name << "</td>";
        ofs << "<td>" << s.student_id << "</td>";
        ofs << "<td>" << s.test_title << "</td>";
        ofs << "<td>" << s.submitted_at << "</td>";
        ofs << "<td class=\"answers\">" << s.answers_json << "</td>";
        ofs << "</tr>\n";
    }
    
    ofs << "</table>\n</body>\n</html>\n";
}

static void export_pdf(const std::vector<ParsedSubmission>& subs, const std::string& out_path, int checker_num) {
    // For PDF, we'll generate a simple HTML and note that external tool needed
    // In production, you'd use a library like wkhtmltopdf or libharu
    std::string html_path = out_path.substr(0, out_path.size() - 4) + ".html";
    export_html(subs, html_path, checker_num);
    
    // Create a simple text-based PDF placeholder
    std::ofstream ofs(out_path);
    ofs << "%PDF-1.4\n";
    ofs << "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";
    ofs << "2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n";
    ofs << "3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] ";
    ofs << "/Contents 4 0 R /Resources << /Font << /F1 5 0 R >> >> >>\nendobj\n";
    ofs << "4 0 obj\n<< /Length 44 >>\nstream\nBT /F1 12 Tf 72 720 Td (Checker " << checker_num;
    ofs << " - " << subs.size() << " submissions) Tj ET\nendstream\nendobj\n";
    ofs << "5 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>\nendobj\n";
    ofs << "xref\n0 6\n0000000000 65535 f \n0000000010 00000 n \n0000000060 00000 n \n";
    ofs << "0000000117 00000 n \n0000000225 00000 n \n0000000320 00000 n \n";
    ofs << "trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n400\n%%EOF\n";
}

static void write_manifest(const std::vector<std::vector<ParsedSubmission>>& buckets, 
                           const std::string& output_dir) {
    json manifest;
    manifest["total_submissions"] = 0;
    manifest["num_checkers"] = static_cast<int>(buckets.size());
    manifest["checkers"] = json::array();
    
    for (size_t i = 0; i < buckets.size(); ++i) {
        json checker_info;
        checker_info["checker_id"] = static_cast<int>(i + 1);
        checker_info["folder"] = "Checker_" + std::to_string(i + 1);
        checker_info["submission_count"] = static_cast<int>(buckets[i].size());
        checker_info["students"] = json::array();
        
        for (const auto& ps : buckets[i]) {
            json student;
            student["student_name"] = ps.submission.student_name;
            student["student_id"] = ps.submission.student_id;
            checker_info["students"].push_back(student);
        }
        
        manifest["checkers"].push_back(checker_info);
        int current = manifest["total_submissions"].get<int>();
        manifest["total_submissions"] = current + static_cast<int>(buckets[i].size());
    }
    
    std::ofstream ofs(output_dir + "/manifest.json");
    ofs << manifest.dump(2);
}

void Collator::run(const std::string& input_dir,
                   const std::string& output_dir,
                   const std::string& master_password,
                   int num_checkers,
                   const std::string& format) {
    
    DCC_SCOPED_TIMER_CAT("Collator::run", Collator, Info);
    DCC_INFO(Collator, "Starting collation: input=%s, output=%s, checkers=%d, format=%s", 
             input_dir.c_str(), output_dir.c_str(), num_checkers, format.c_str());
    
    DCC_assert_msg(!input_dir.empty(), "Input directory cannot be empty");
    DCC_assert_msg(!output_dir.empty(), "Output directory cannot be empty");
    DCC_assert_msg(!master_password.empty(), "Master password cannot be empty");
    DCC_assert_msg(num_checkers > 0, "Number of checkers must be positive");
    
    if (!fs::exists(input_dir) || !fs::is_directory(input_dir)) {
        DCC_ERROR(Collator, "Input directory does not exist: %s", input_dir.c_str());
        throw std::runtime_error("Input directory does not exist: " + input_dir);
    }
    
    if (num_checkers <= 0) {
        DCC_ERROR(Collator, "Number of checkers must be positive: %d", num_checkers);
        throw std::runtime_error("Number of checkers must be positive");
    }
    
    // Create output directory
    fs::create_directories(output_dir);
    DCC_DEBUG(Collator, "Created output directory: %s", output_dir.c_str());
    
    // Load and decrypt all submissions
    auto submissions = load_and_decrypt(input_dir, master_password);
    
    if (submissions.empty()) {
        DCC_ERROR(Collator, "No valid .exam files found or all failed to decrypt");
        throw std::runtime_error("No valid .exam files found or all failed to decrypt");
    }
    
    // Shuffle
    shuffle_submissions(submissions);
    
    // Split into buckets
    auto buckets = split_into_buckets(submissions, num_checkers);
    
    // Export each bucket
    for (size_t i = 0; i < buckets.size(); ++i) {
        std::string checker_dir = output_dir + "/Checker_" + std::to_string(i + 1);
        fs::create_directories(checker_dir);
        DCC_DEBUG(Collator, "Created checker directory: %s", checker_dir.c_str());
        
        const auto& bucket = buckets[i];
        std::string base_name = "submissions";
        
        if (format == "csv" || format == "all") {
            DCC_DEBUG(Collator, "Exporting CSV for checker %zu", i + 1);
            export_csv(bucket, checker_dir + "/" + base_name + ".csv");
        }
        if (format == "html" || format == "all") {
            DCC_DEBUG(Collator, "Exporting HTML for checker %zu", i + 1);
            export_html(bucket, checker_dir + "/" + base_name + ".html", i + 1);
        }
        if (format == "pdf" || format == "all") {
            DCC_DEBUG(Collator, "Exporting PDF for checker %zu", i + 1);
            export_pdf(bucket, checker_dir + "/" + base_name + ".pdf", i + 1);
        }
        
        // Also save raw JSON for each submission
        for (size_t j = 0; j < bucket.size(); ++j) {
            std::ofstream ofs(checker_dir + "/submission_" + std::to_string(j + 1) + ".json");
            ofs << bucket[j].raw_json;
        }
    }
    
    // Write manifest
    DCC_DEBUG(Collator, "Writing manifest");
    write_manifest(buckets, output_dir);
    
    DCC_INFO(Collator, "Collation complete: %zu submissions distributed to %zu checkers", 
             submissions.size(), buckets.size());
}

} // namespace dcc