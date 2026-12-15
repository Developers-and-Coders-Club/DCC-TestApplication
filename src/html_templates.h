#pragma once

#include <string>
#include <map>
#include <filesystem>

namespace dcc {

// HTML Template handling for grading reports
class HtmlTemplates {
public:
    // Initialize with template directory path
    explicit HtmlTemplates(const std::string& template_dir = "");

    // Render index page (checker submission list)
    std::string render_index(int checker_num, size_t total_submissions, 
                              bool has_test_paper, const std::string& rows_html) const;

    // Render submission page (individual student grading view)
    std::string render_submission(const std::string& student_name,
                                   const std::string& student_id,
                                   const std::string& exam_title,
                                   const std::string& submitted_at,
                                   const std::string& questions_html,
                                   int total_score, int total_max) const;

    // Build question HTML for a single question
    struct QuestionHtmlParams {
        std::string qid;
        std::string student_answer;
        bool has_question_data = false;
        std::string question_type;        // "mcq", "fill_blank", "short_answer"
        std::string prompt;
        int points = 1;
        std::string correct_answer_display; // For auto-graded
        std::string answer_key;           // For manual grading
        bool is_correct = false;          // For auto-graded
        bool is_auto_graded = false;
        int question_number = 0;
    };
    std::string build_question_html(const QuestionHtmlParams& params) const;

private:
    std::string template_dir_;
    std::string index_template_;
    std::string submission_template_;
    std::string css_styles_;

    void load_templates();
    std::string load_file(const std::string& filename) const;
    std::string render(const std::string& tmpl, const std::map<std::string, std::string>& vars) const;
    std::string get_fallback_index_template() const;
    std::string get_fallback_submission_template() const;
    std::string get_fallback_css() const;
};

} // namespace dcc