#pragma once
#include <string>
#include <vector>

namespace dcc {

struct Submission {
    std::string student_name;
    std::string student_id;
    std::string test_title;
    std::string answers_json; // serialized answers
    std::string submitted_at; // ISO8601
};

class Collator {
public:
    // Process all .exam files in input_dir, decrypt with master_password,
    // shuffle, split into num_checkers buckets, export each bucket to output_dir/Checker_N/
    // test_paper_path: optional path to question paper YAML for detailed HTML export with questions and scoring
    static void run(const std::string& input_dir,
                    const std::string& output_dir,
                    const std::string& master_password,
                    int num_checkers,
                    const std::string& format = "html",
                    const std::string& test_paper_path = "");
};

} // namespace dcc