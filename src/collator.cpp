#include "collator.h"
#include "crypto.h"
#include "debug.h"
#include "parser.h"
#include "html_templates.h"
#include "utils.h"
#include <filesystem>
#include <fstream>
#include <random>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <map>

namespace dcc {
namespace fs = std::filesystem;
using json = nlohmann::json;

struct ParsedSubmission {
    Submission submission;
    std::string raw_json;
};

// Question data structure for HTML export
struct QuestionData {
    std::string id;
    std::string type; // "mcq", "fill_blank", "short_answer"
    std::string prompt;
    int points = 1;
    std::vector<Option> options; // for MCQ
    std::string answer_key;
    bool case_sensitive = false;
};

static std::map<std::string, QuestionData> load_test_paper_questions(const std::string& test_paper_path) {
    std::map<std::string, QuestionData> question_map;

    if (test_paper_path.empty()) {
        return question_map;
    }

    try {
        TestPaper test_paper = TestParser::parse(test_paper_path);

        for (const auto& section : test_paper.sections) {
            for (const auto& question : section.questions) {
                QuestionData qd;
                qd.id = question.id;
                qd.type = question.type;
                qd.prompt = question.prompt;
                qd.points = question.points;
                qd.options = question.options;
                qd.answer_key = question.answer_key;
                // Note: case_sensitive is not in the parser Question struct, default to false
                question_map[question.id] = qd;
            }
        }

        DCC_INFO(Collator, "Loaded %zu questions from test paper: %s", question_map.size(), test_paper_path.c_str());
    } catch (const std::exception& e) {
        DCC_WARN(Collator, "Failed to load test paper: %s", e.what());
    }

    return question_map;
}

static std::string get_correct_answer_display(const QuestionData& qd) {
    if (qd.type == "mcq") {
        for (const auto& opt : qd.options) {
            if (opt.id == qd.answer_key) {
                return escape_html(opt.text) + " (" + escape_html(opt.id) + ")";
            }
        }
        return escape_html(qd.answer_key);
    } else if (qd.type == "fill_blank") {
        return escape_html(qd.answer_key);
    } else if (qd.type == "short_answer") {
        return escape_html(qd.answer_key);
    }
    return "";
}

static bool is_answer_correct(const QuestionData& qd, const std::string& student_answer) {
    if (qd.type == "mcq") {
        return student_answer == qd.answer_key;
    } else if (qd.type == "fill_blank") {
        if (qd.case_sensitive) {
            return student_answer == qd.answer_key;
        } else {
            // Case-insensitive comparison
            std::string s1 = student_answer;
            std::string s2 = qd.answer_key;
            std::transform(s1.begin(), s1.end(), s1.begin(), ::tolower);
            std::transform(s2.begin(), s2.end(), s2.begin(), ::tolower);
            return s1 == s2;
        }
    }
    // Short answer requires manual grading
    return false;
}

static void export_html_per_student(const std::vector<ParsedSubmission>& subs,
                                     const std::string& checker_dir,
                                     const std::map<std::string, QuestionData>& question_map,
                                     int checker_num) {
    // Initialize HTML templates
    HtmlTemplates templates;

    // Build index.html
    std::ostringstream rows_oss;
    for (size_t i = 0; i < subs.size(); ++i) {
        const auto& s = subs[i].submission;
        std::string filename = "submission_" + std::to_string(i + 1) + ".html";
        rows_oss << "<tr>";
        rows_oss << "<td>" << (i + 1) << "</td>";
        rows_oss << "<td>" << escape_html(s.student_name) << "</td>";
        rows_oss << "<td>" << escape_html(s.student_id) << "</td>";
        rows_oss << "<td>" << escape_html(s.test_title) << "</td>";
        rows_oss << "<td>" << escape_html(s.submitted_at) << "</td>";
        rows_oss << "<td><a href=\"" << filename << "\">View &amp; Grade</a></td>";
        rows_oss << "</tr>\n";
    }

    std::string index_html = templates.render_index(checker_num, subs.size(), !question_map.empty(), rows_oss.str());
    std::ofstream index_ofs(checker_dir + "/index.html");
    index_ofs << index_html;

    // Create individual HTML file for each student
    for (size_t i = 0; i < subs.size(); ++i) {
        const auto& ps = subs[i];
        const auto& s = ps.submission;

        // Parse answers JSON
        json answers_json;
        try {
            answers_json = json::parse(s.answers_json);
        } catch (...) {
            answers_json = json::object();
        }

        // Build questions HTML
        std::ostringstream questions_oss;
        int question_number = 0;
        int total_score = 0;
        int total_max = 0;

        if (!question_map.empty()) {
            questions_oss << "<div class=\"section\">\n";
            questions_oss << "<div class=\"section-title\">Questions</div>\n";

            for (auto it = answers_json.begin(); it != answers_json.end(); ++it) {
                const std::string& qid = it.key();
                const std::string& student_answer = it.value().is_string() ? it.value().get<std::string>() : it.value().dump();

                question_number++;
                auto q_it = question_map.find(qid);
                const QuestionData* qd_ptr = (q_it != question_map.end()) ? &q_it->second : nullptr;

                HtmlTemplates::QuestionHtmlParams params;
                params.qid = qid;
                params.student_answer = student_answer;
                params.question_number = question_number;

                if (qd_ptr) {
                    params.has_question_data = true;
                    params.question_type = qd_ptr->type;
                    params.prompt = qd_ptr->prompt;
                    params.points = qd_ptr->points;
                    params.answer_key = qd_ptr->answer_key;
                    params.is_auto_graded = (qd_ptr->type == "mcq" || qd_ptr->type == "fill_blank");
                    params.correct_answer_display = get_correct_answer_display(*qd_ptr);
                    params.is_correct = params.is_auto_graded ? is_answer_correct(*qd_ptr, student_answer) : false;
                }

                questions_oss << templates.build_question_html(params);

                if (params.is_auto_graded && params.is_correct) {
                    total_score += params.points;
                }
                total_max += params.points;
            }

            questions_oss << "</div>\n";
        } else {
            // No test paper - basic view
            questions_oss << "<div class=\"section\">\n";
            questions_oss << "<div class=\"section-title\">Answers (Test paper not loaded - limited view)</div>\n";

            for (auto it = answers_json.begin(); it != answers_json.end(); ++it) {
                const std::string& qid = it.key();
                const std::string& student_answer = it.value().is_string() ? it.value().get<std::string>() : it.value().dump();

                question_number++;

                HtmlTemplates::QuestionHtmlParams params;
                params.qid = qid;
                params.student_answer = student_answer;
                params.question_number = question_number;
                params.has_question_data = false;

                questions_oss << templates.build_question_html(params);
                total_max += 10;
            }

            questions_oss << "</div>\n";
        }

        // Render submission template
        std::string submission_html = templates.render_submission(
            s.student_name,
            s.student_id,
            s.test_title,
            s.submitted_at,
            questions_oss.str(),
            total_score,
            total_max
        );

        std::string filename = checker_dir + "/submission_" + std::to_string(i + 1) + ".html";
        std::ofstream ofs(filename);
        ofs << submission_html;
    }
}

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

    if (num_checkers <= 0) {
        DCC_ERROR(Collator, "Invalid checker count: %d", num_checkers);
        throw std::runtime_error("Number of checkers must be positive");
    }

    const size_t checker_count = static_cast<size_t>(num_checkers);
    std::vector<std::vector<ParsedSubmission>> buckets(checker_count);

    if (subs.empty()) {
        DCC_WARN(Collator, "Empty submissions");
        return buckets;
    }

    for (size_t i = 0; i < subs.size(); ++i) {
        buckets[i % checker_count].push_back(std::move(subs[i]));
    }

    for (size_t i = 0; i < buckets.size(); ++i) {
        DCC_DEBUG(Collator, "Bucket %zu (Checker %zu): %zu submissions",
                  i, i + 1, buckets[i].size());
    }

    return buckets;
}

static std::string csv_escape(const std::string& value) {
    std::string escaped = "\"";
    for (char ch : value) {
        if (ch == '"') {
            escaped += "\"\"";
        } else {
            escaped += ch;
        }
    }
    escaped += '"';
    return escaped;
}

static void export_csv(
    const std::vector<ParsedSubmission>& subs,
    const std::string& out_path) {

    DCC_DEBUG(Collator, "Exporting CSV: %s (%zu submissions)",
              out_path.c_str(), subs.size());

    DCC_assert_msg(!out_path.empty(), "Output path cannot be empty");

    std::ofstream ofs(out_path);
    if (!ofs) {
        throw std::runtime_error("export_csv: cannot open " + out_path);
    }

    ofs << "student_name,student_id,test_title,answers_json,submitted_at\n";

    for (const auto& ps : subs) {
        const auto& s = ps.submission;
        ofs << csv_escape(s.student_name) << ','
            << csv_escape(s.student_id) << ','
            << csv_escape(s.test_title) << ','
            << csv_escape(s.answers_json) << ','
            << csv_escape(s.submitted_at) << '\n';
    }

    if (!ofs) {
        throw std::runtime_error("export_csv: failed writing " + out_path);
    }

    DCC_DEBUG(Collator, "CSV export complete: %s", out_path.c_str());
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
                   const std::string& format,
                   const std::string& test_paper_path) {

    DCC_SCOPED_TIMER_CAT("Collator::run", Collator, Info);
    DCC_INFO(Collator, "Starting collation: input=%s, output=%s, checkers=%d, format=%s, test_paper=%s",
             input_dir.c_str(), output_dir.c_str(), num_checkers, format.c_str(), test_paper_path.c_str());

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

    // Load test paper questions if path provided
    std::map<std::string, QuestionData> question_map;
    if (!test_paper_path.empty()) {
        question_map = load_test_paper_questions(test_paper_path);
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

        if (format == "csv" || format == "all") {
            DCC_DEBUG(Collator, "Exporting CSV for checker %zu", i + 1);
            export_csv(bucket, checker_dir + "/submissions.csv");
        }

        if (format == "html" || format == "all") {
            std::string html_dir = checker_dir + "/grading";
            fs::create_directories(html_dir);
            DCC_DEBUG(Collator, "Created HTML grading directory: %s",
                      html_dir.c_str());

            DCC_DEBUG(Collator, "Exporting HTML for checker %zu", i + 1);
            export_html_per_student(bucket, html_dir, question_map, i + 1);
        }

        if (format != "csv" && format != "html" && format != "all") {
            DCC_ERROR(Collator, "Unsupported export format: %s", format.c_str());
            throw std::runtime_error(
                "Unsupported export format: " + format +
                " (supported formats: csv, html, all)");
        }

        // Also save raw JSON for each submission (in checker_dir, not html_dir)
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
