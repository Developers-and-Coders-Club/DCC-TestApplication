#include "html_templates.h"
#include "utils.h"
#include <fstream>
#include <sstream>
#include <vector>

namespace dcc {

HtmlTemplates::HtmlTemplates(const std::string& template_dir) : template_dir_(template_dir) {
    load_templates();
}

void HtmlTemplates::load_templates() {
    // Try multiple locations for template files
    std::vector<std::string> search_paths;
    
    if (!template_dir_.empty()) {
        search_paths.push_back(template_dir_);
    }
    
    search_paths.push_back(".");  // Current directory
    search_paths.push_back("templates");  // Relative to cwd
    search_paths.push_back("../src/templates");  // From build dir
    search_paths.push_back("../../src/templates");  // From build subdir
    
    // Also check DCC_TEMPLATE_DIR if defined
    #ifdef DCC_TEMPLATE_DIR
    search_paths.push_back(DCC_TEMPLATE_DIR);
    #endif

    // Load index template
    for (const auto& path : search_paths) {
        std::string full_path = path + "/index.html.template";
        std::ifstream ifs(full_path);
        if (ifs) {
            std::stringstream buffer;
            buffer << ifs.rdbuf();
            index_template_ = buffer.str();
            break;
        }
    }
    if (index_template_.empty()) {
        index_template_ = get_fallback_index_template();
    }

    // Load submission template
    for (const auto& path : search_paths) {
        std::string full_path = path + "/submission.html.template";
        std::ifstream ifs(full_path);
        if (ifs) {
            std::stringstream buffer;
            buffer << ifs.rdbuf();
            submission_template_ = buffer.str();
            break;
        }
    }
    if (submission_template_.empty()) {
        submission_template_ = get_fallback_submission_template();
    }

    // Load CSS
    for (const auto& path : search_paths) {
        std::string full_path = path + "/style.css";
        std::ifstream ifs(full_path);
        if (ifs) {
            std::stringstream buffer;
            buffer << ifs.rdbuf();
            css_styles_ = buffer.str();
            break;
        }
    }
    if (css_styles_.empty()) {
        css_styles_ = get_fallback_css();
    }
}

std::string HtmlTemplates::load_file(const std::string& filename) const {
    std::ifstream ifs(filename);
    if (!ifs) return "";
    std::stringstream buffer;
    buffer << ifs.rdbuf();
    return buffer.str();
}

std::string HtmlTemplates::render(const std::string& tmpl, const std::map<std::string, std::string>& vars) const {
    std::string result = tmpl;
    for (const auto& [key, value] : vars) {
        std::string placeholder = "{{" + key + "}}";
        size_t pos = 0;
        while ((pos = result.find(placeholder, pos)) != std::string::npos) {
            result.replace(pos, placeholder.length(), value);
            pos += value.length();
        }
    }
    return result;
}

std::string HtmlTemplates::render_index(int checker_num, size_t total_submissions,
                                         bool has_test_paper, const std::string& rows_html) const {
    std::map<std::string, std::string> vars = {
        {"CHECKER_NUM", std::to_string(checker_num)},
        {"TOTAL_SUBMISSIONS", std::to_string(total_submissions)},
        {"TEST_PAPER_STATUS", has_test_paper ? "Loaded" : "Not provided (limited view)"},
        {"ROWS_HTML", rows_html},
        {"INDEX_STYLES", css_styles_}
    };
    return render(index_template_, vars);
}

std::string HtmlTemplates::render_submission(const std::string& student_name,
                                              const std::string& student_id,
                                              const std::string& exam_title,
                                              const std::string& submitted_at,
                                              const std::string& questions_html,
                                              int total_score, int total_max) const {
    std::map<std::string, std::string> vars = {
        {"STUDENT_NAME", escape_html(student_name)},
        {"STUDENT_ID", escape_html(student_id)},
        {"EXAM_TITLE", escape_html(exam_title)},
        {"SUBMITTED_AT", escape_html(submitted_at)},
        {"QUESTIONS_HTML", questions_html},
        {"TOTAL_SCORE", std::to_string(total_score)},
        {"TOTAL_MAX", std::to_string(total_max)},
        {"SUBMISSION_STYLES", css_styles_}
    };
    return render(submission_template_, vars);
}

std::string HtmlTemplates::build_question_html(const QuestionHtmlParams& params) const {
    std::ostringstream oss;
    
    if (!params.has_question_data) {
        oss << "<div class=\"question manual-graded\">\n";
        oss << "<div class=\"question-header\">Q" << params.question_number << ". " 
            << escape_html(params.qid) << " [? pts]";
        oss << " <span class=\"manual-badge\">Manual</span></div>\n";
        oss << "<div class=\"prompt\">Question text not available (not in test paper)</div>\n";
        oss << "<div class=\"answer-box\"><div class=\"answer-label\">Student Answer</div>";
        oss << "<div class=\"answer-text\">" << escape_html(params.student_answer) << "</div></div>\n";
        oss << "<div class=\"score-box\"><div class=\"score-row\">";
        oss << "<span class=\"score-label\">Score:</span>";
        oss << "<input type=\"number\" class=\"score-input\" name=\"q" << params.qid << "_score\" min=\"0\" max=\"10\" value=\"0\" step=\"1\" data-max=\"10\">";
        oss << "<span class=\"score-max\">/ 10</span>";
        oss << "</div></div>\n";
        oss << "</div>\n";
        return oss.str();
    }
    
    std::string badge_class = params.is_auto_graded ? "auto-graded" : "manual-graded";
    std::string badge_html = params.is_auto_graded 
        ? " <span class=\"auto-badge\">Auto-graded</span>"
        : " <span class=\"manual-badge\">Manual</span>";
    
    oss << "<div class=\"question " << badge_class << "\">\n";
    oss << "<div class=\"question-header\">Q" << params.question_number << ". " 
        << escape_html(params.prompt.size() > 80 ? params.prompt.substr(0, 80) + "..." : params.prompt) 
        << " [" << params.points << " pts]" << badge_html << "</div>\n";
    oss << "<div class=\"prompt\">" << escape_html(params.prompt) << "</div>\n";
    
    // Student answer
    oss << "<div class=\"answer-box\"><div class=\"answer-label\">Student Answer</div>";
    oss << "<div class=\"answer-text\">" << escape_html(params.student_answer) << "</div></div>\n";
    
    // Correct answer / answer key
    if (params.is_auto_graded) {
        oss << "<div class=\"correct-box\"><div class=\"correct-label\">Correct Answer</div>";
        oss << "<div class=\"correct-text\">" << params.correct_answer_display << " ";
        if (params.is_correct) {
            oss << "✓ Student answer is correct";
        } else {
            oss << "✗ Student answer is incorrect";
        }
        oss << "</div></div>\n";
    } else if (!params.answer_key.empty()) {
        oss << "<div class=\"answer-key-box\"><div class=\"answer-key-label\">Answer Key (Reference)</div>";
        oss << "<div class=\"answer-key-text\">" << escape_html(params.answer_key) << "</div></div>\n";
    }
    
    // Score input
    int auto_score = (params.is_auto_graded && params.is_correct) ? params.points : 0;
    oss << "<div class=\"score-box\"><div class=\"score-row\">";
    oss << "<span class=\"score-label\">Score:</span>";
    oss << "<input type=\"number\" class=\"score-input\" name=\"q" << params.qid << "_score\" min=\"0\" max=\"" << params.points << "\" value=\"" << auto_score << "\" step=\"1\" data-max=\"" << params.points << "\">";
    oss << "<span class=\"score-max\">/ " << params.points << "</span>";
    oss << "</div></div>\n";
    
    oss << "</div>\n";
    return oss.str();
}

// Fallback templates (embedded for when files not found)
std::string HtmlTemplates::get_fallback_index_template() const {
    return R"(<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <title>Checker {{CHECKER_NUM}} - Submissions Index</title>
    <style>{{INDEX_STYLES}}</style>
</head>
<body>
    <h1>Checker {{CHECKER_NUM}} - Submissions ({{TOTAL_SUBMISSIONS}})</h1>
    <div class="summary">
        <strong>Total Submissions:</strong> {{TOTAL_SUBMISSIONS}}<br>
        <strong>Test Paper:</strong> {{TEST_PAPER_STATUS}}
    </div>
    <table>
        <tr><th>#</th><th>Student Name</th><th>Student ID</th><th>Exam Title</th><th>Submitted At</th><th>Action</th></tr>
        {{ROWS_HTML}}
    </table>
</body>
</html>)";
}

std::string HtmlTemplates::get_fallback_submission_template() const {
    return R"(<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <title>Submission - {{STUDENT_NAME}} ({{STUDENT_ID}})</title>
    <style>{{SUBMISSION_STYLES}}</style>
</head>
<body>
    <div class="header">
        <div class="student-info">
            <div class="info-item"><span class="info-label">Student</span><span class="info-value">{{STUDENT_NAME}}</span></div>
            <div class="info-item"><span class="info-label">ID</span><span class="info-value">{{STUDENT_ID}}</span></div>
            <div class="info-item"><span class="info-label">Exam</span><span class="info-value">{{EXAM_TITLE}}</span></div>
            <div class="info-item"><span class="info-label">Submitted</span><span class="info-value">{{SUBMITTED_AT}}</span></div>
        </div>
    </div>
    {{QUESTIONS_HTML}}
    <div class="total-box">
        <div class="total-row">
            <span class="total-label">Total Score</span>
            <div><span class="total-score-display" id="total-score">{{TOTAL_SCORE}}</span><span class="total-max"> / {{TOTAL_MAX}}</span></div>
        </div>
    </div>
    <div class="footer-note">
        <strong>Note:</strong> Scores are saved in the browser only. To persist grades, implement a backend or copy scores manually. Auto-graded questions (MCQ, Fill-in-the-blank) are pre-filled based on the answer key. Short answer questions require manual grading.
    </div>
    <script>
        document.querySelectorAll('.score-input').forEach(input => {
            input.addEventListener('input', () => {
                let total = 0;
                let maxTotal = 0;
                document.querySelectorAll('.score-input').forEach(i => {
                    total += parseInt(i.value) || 0;
                    maxTotal += parseInt(i.dataset.max) || 0;
                });
                document.getElementById('total-score').textContent = total;
            });
        });
    </script>
</body>
</html>)";
}

std::string HtmlTemplates::get_fallback_css() const {
    return R"(body { font-family: Arial, sans-serif; margin: 20px; max-width: 1000px; margin: 0 auto; padding: 20px; }
h1 { color: #333; }
table { border-collapse: collapse; width: 100%; margin-top: 20px; }
th, td { border: 1px solid #ddd; padding: 12px; text-align: left; }
th { background-color: #3b82f6; color: white; }
tr:nth-child(even) { background-color: #f9fafb; }
tr:hover { background-color: #f3f4f6; }
a { color: #3b82f6; text-decoration: none; }
a:hover { text-decoration: underline; }
.summary { background: #f0f9ff; border: 1px solid #bae6fd; border-radius: 8px; padding: 16px; margin-bottom: 20px; }
.header { background: white; padding: 24px; border-radius: 12px; margin-bottom: 24px; box-shadow: 0 1px 3px rgba(0,0,0,0.1); }
.student-info { display: flex; flex-wrap: wrap; gap: 24px; }
.info-item { display: flex; flex-direction: column; }
.info-label { font-size: 12px; color: #6b7280; text-transform: uppercase; letter-spacing: 0.5px; margin-bottom: 4px; }
.info-value { font-size: 16px; font-weight: 500; color: #111827; }
.section { margin-bottom: 32px; }
.section-title { font-size: 18px; font-weight: 600; color: #111827; border-bottom: 2px solid #3b82f6; padding-bottom: 10px; margin-bottom: 20px; }
.question { background: white; border-radius: 10px; padding: 24px; margin-bottom: 16px; box-shadow: 0 1px 3px rgba(0,0,0,0.1); }
.question.auto-graded { border-left: 4px solid #22c55e; }
.question.manual-graded { border-left: 4px solid #f97316; }
.question-header { font-weight: 600; font-size: 15px; color: #111827; margin-bottom: 12px; }
.prompt { color: #374151; line-height: 1.7; margin-bottom: 16px; }
.answer-box { background: #f9fafb; border: 1px solid #e5e7eb; border-radius: 8px; padding: 16px; margin-bottom: 16px; }
.answer-label { font-size: 12px; color: #6b7280; text-transform: uppercase; letter-spacing: 0.5px; margin-bottom: 8px; }
.answer-text { color: #111827; white-space: pre-wrap; word-wrap: break-word; }
.correct-box { background: #f0fdf4; border: 1px solid #bbf7d0; border-radius: 8px; padding: 16px; margin-bottom: 16px; }
.correct-label { font-size: 12px; color: #166534; text-transform: uppercase; letter-spacing: 0.5px; margin-bottom: 8px; }
.correct-text { color: #166534; }
.answer-key-box { background: #fffbeb; border: 1px solid #fde68a; border-radius: 8px; padding: 16px; margin-bottom: 16px; }
.answer-key-label { font-size: 12px; color: #92400e; text-transform: uppercase; letter-spacing: 0.5px; margin-bottom: 8px; }
.answer-key-text { color: #92400e; white-space: pre-wrap; word-wrap: break-word; }
.score-box { background: #eff6ff; border: 1px solid #bfdbfe; border-radius: 8px; padding: 16px; }
.score-row { display: flex; align-items: center; gap: 16px; flex-wrap: wrap; }
.score-label { font-size: 14px; font-weight: 500; color: #1e40af; }
.score-input { width: 90px; padding: 10px 12px; font-size: 16px; border: 2px solid #d1d5db; border-radius: 6px; text-align: center; }
.score-input:focus { outline: none; border-color: #3b82f6; box-shadow: 0 0 0 3px rgba(59,130,246,0.2); }
.score-max { font-size: 14px; color: #6b7280; }
.auto-badge { display: inline-block; background: #dcfce7; color: #166534; padding: 2px 8px; border-radius: 999px; font-size: 11px; font-weight: 600; margin-left: 8px; }
.manual-badge { display: inline-block; background: #fed7aa; color: #9a3412; padding: 2px 8px; border-radius: 999px; font-size: 11px; font-weight: 600; margin-left: 8px; }
.total-box { background: #111827; color: white; border-radius: 12px; padding: 24px; margin-top: 24px; }
.total-row { display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 16px; }
.total-label { font-size: 18px; font-weight: 600; }
.total-score-display { font-size: 28px; font-weight: 700; color: #3b82f6; }
.total-max { font-size: 18px; color: #9ca3af; }
.footer-note { margin-top: 24px; padding: 16px; background: #fef3c7; border: 1px solid #fde68a; border-radius: 8px; color: #92400e; font-size: 14px; }
@media print { .score-input { border: none; background: transparent; } .footer-note { display: none; } })";
}

} // namespace dcc