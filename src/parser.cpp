#include "parser.h"
#include "debug.h"
#include <yaml-cpp/yaml.h>
#include <fstream>
#include <sstream>
#include <algorithm>

namespace dcc {

// --- Helpers ---

void TestParser::validate_required(const YAML::Node& node, const std::string& key, const std::string& context) {
    DCC_DEBUG(Parser, "validate_required: context='%s', key='%s'", context.c_str(), key.c_str());
    DCC_assert_msg(node[key], "Required field missing in YAML");
    DCC_assert_msg(node[key].IsDefined(), "Required field is null/undefined in YAML");
    
    if (!node[key]) {
        throw ParseError(context + ": missing required field '" + key + "'");
    }
    if (!node[key].IsDefined()) {
        throw ParseError(context + ": field '" + key + "' is null/undefined");
    }
}

std::string TestParser::as_string(const YAML::Node& node, const std::string& key, const std::string& context, const std::string& default_val) {
    if (!node[key] || !node[key].IsDefined()) return default_val;
    if (!node[key].IsScalar()) {
        throw ParseError(context + ": field '" + key + "' must be a string");
    }
    return node[key].as<std::string>();
}

int TestParser::as_int(const YAML::Node& node, const std::string& key, const std::string& context, int default_val) {
    if (!node[key] || !node[key].IsDefined()) return default_val;
    if (!node[key].IsScalar()) {
        throw ParseError(context + ": field '" + key + "' must be an integer");
    }
    return node[key].as<int>();
}

// --- available_from validation ---

bool TestParser::is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int TestParser::days_in_month(int year, int month) {
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && is_leap_year(year)) return 29;
    return days[month - 1];
}

bool TestParser::validate_available_from(const std::string& s) {
    // Exact format: YYYY-MM-DDTHH:MM:SS (19 chars)
    if (s.size() != 19) return false;
    if (s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':') return false;

    auto to_int = [&](int start, int len) -> int {
        int val = 0;
        for (int i = 0; i < len; ++i) {
            char c = s[start + i];
            if (c < '0' || c > '9') return -1;
            val = val * 10 + (c - '0');
        }
        return val;
    };

    int year  = to_int(0, 4);
    int month = to_int(5, 2);
    int day   = to_int(8, 2);
    int hour  = to_int(11, 2);
    int min   = to_int(14, 2);
    int sec   = to_int(17, 2);

    if (year < 1900 || year > 2100) return false;
    if (month < 1 || month > 12) return false;
    if (day < 1 || day > days_in_month(year, month)) return false;
    if (hour < 0 || hour > 23) return false;
    if (min < 0 || min > 59) return false;
    if (sec < 0 || sec > 59) return false;

    return true;
}

void TestParser::parse_options(const YAML::Node& node, Question& q, const std::string& context) {
    if (!node["options"] || !node["options"].IsDefined()) {
        throw ParseError(context + ": MCQ question requires 'options' list");
    }
    if (!node["options"].IsSequence()) {
        throw ParseError(context + ": 'options' must be a sequence");
    }
    if (node["options"].size() < 2) {
        throw ParseError(context + ": MCQ question requires at least 2 options");
    }

    std::vector<std::string> seen_ids;
    for (size_t i = 0; i < node["options"].size(); ++i) {
        const auto& opt_node = node["options"][i];
        if (!opt_node.IsMap()) {
            throw ParseError(context + ": option " + std::to_string(i) + " must be a map with 'id' and 'text'");
        }
        Option opt;
        opt.id = as_string(opt_node, "id", context + ":option[" + std::to_string(i) + "]");
        opt.text = as_string(opt_node, "text", context + ":option[" + std::to_string(i) + "]");
        
        if (opt.id.empty()) {
            throw ParseError(context + ": option " + std::to_string(i) + " has empty 'id'");
        }
        if (opt.text.empty()) {
            throw ParseError(context + ": option " + std::to_string(i) + " has empty 'text'");
        }
        
        // Check for duplicate option IDs
        if (std::find(seen_ids.begin(), seen_ids.end(), opt.id) != seen_ids.end()) {
            throw ParseError(context + ": duplicate option id '" + opt.id + "'");
        }
        seen_ids.push_back(opt.id);
        
        q.options.push_back(std::move(opt));
    }
    
    // Validate answer_key references a valid option
    if (!q.answer_key.empty()) {
        bool valid = false;
        for (const auto& opt : q.options) {
            if (opt.id == q.answer_key) { valid = true; break; }
        }
        if (!valid) {
            throw ParseError(context + ": answer_key '" + q.answer_key + "' does not match any option id");
        }
    }
}

Question TestParser::parse_question(const YAML::Node& node, const std::string& context) {
    if (!node.IsMap()) {
        throw ParseError(context + ": question must be a map");
    }
    
    Question q;
    q.id = as_string(node, "id", context);
    q.type = as_string(node, "type", context);
    q.prompt = as_string(node, "prompt", context);
    q.answer_key = as_string(node, "answer_key", context);
    q.points = as_int(node, "points", context, 1);
    q.max_length = as_int(node, "max_length", context, 2000);
    if (q.max_length <= 0) {
        throw ParseError(context + ": 'max_length' must be positive");
    }
    if (q.max_length > 2000) {
        q.max_length = 2000;
    }
    
    if (q.id.empty()) {
        throw ParseError(context + ": question 'id' cannot be empty");
    }
    if (q.type.empty()) {
        throw ParseError(context + ": question 'type' cannot be empty");
    }
    if (q.prompt.empty()) {
        throw ParseError(context + ": question 'prompt' cannot be empty");
    }
    
    const std::vector<std::string> valid_types = {"mcq", "fill_blank", "short_answer"};
    if (std::find(valid_types.begin(), valid_types.end(), q.type) == valid_types.end()) {
        throw ParseError(context + ": invalid question type '" + q.type + 
                         "' (must be: mcq, fill_blank, short_answer)");
    }
    
    if (q.type == "mcq") {
        parse_options(node, q, context);
        if (q.answer_key.empty()) {
            throw ParseError(context + ": MCQ question requires 'answer_key'");
        }
    } else {
        // For fill_blank and short_answer, answer_key is optional but recommended
        if (!node["options"] && q.type == "mcq") {
            // already handled above
        }
        // Non-MCQ questions should not have options
        if (node["options"] && node["options"].IsDefined()) {
            throw ParseError(context + ": question type '" + q.type + "' must not have 'options'");
        }
    }
    
    return q;
}

Section TestParser::parse_section(const YAML::Node& node, const std::string& context) {
    if (!node.IsMap()) {
        throw ParseError(context + ": section must be a map");
    }
    
    Section section;
    section.name = as_string(node, "name", context);
    
    if (section.name.empty()) {
        throw ParseError(context + ": section 'name' cannot be empty");
    }
    
    validate_required(node, "questions", context);
    if (!node["questions"].IsSequence()) {
        throw ParseError(context + ": 'questions' must be a sequence");
    }
    if (node["questions"].size() == 0) {
        throw ParseError(context + ": section must have at least one question");
    }
    
    std::vector<std::string> seen_qids;
    for (size_t i = 0; i < node["questions"].size(); ++i) {
        const auto& q_node = node["questions"][i];
        std::string q_context = context + ":question[" + std::to_string(i) + "]";
        Question q = parse_question(q_node, q_context);
        
        // Check for duplicate question IDs within section
        if (std::find(seen_qids.begin(), seen_qids.end(), q.id) != seen_qids.end()) {
            throw ParseError(context + ": duplicate question id '" + q.id + "' in section");
        }
        seen_qids.push_back(q.id);
        
        section.questions.push_back(std::move(q));
    }
    
    return section;
}

// --- Main Parse Function ---

TestPaper TestParser::parse(const std::string& yaml_path) {
    DCC_SCOPED_TIMER("TestParser::parse");
    DCC_INFO(Parser, "Parsing YAML file: %s", yaml_path.c_str());
    
    DCC_assert_msg(!yaml_path.empty(), "YAML path cannot be empty");
    
    // Load file
    YAML::Node root;
    try {
        root = YAML::LoadFile(yaml_path);
        DCC_DEBUG(Parser, "YAML file loaded successfully");
    } catch (const YAML::BadFile& e) {
        DCC_ERROR(Parser, "Cannot open YAML file: %s", yaml_path.c_str());
        throw ParseError("Cannot open YAML file: " + yaml_path);
    } catch (const YAML::ParserException& e) {
        DCC_ERROR(Parser, "YAML syntax error: %s", e.what());
        throw ParseError("YAML syntax error: " + std::string(e.what()));
    }
    
    DCC_assert_msg(root, "YAML file is empty or contains only comments");
    DCC_assert_msg(root.IsMap(), "Root must be a YAML map");
    
    if (!root) {
        DCC_ERROR(Parser, "YAML file is empty or contains only comments");
        throw ParseError("YAML file is empty or contains only comments");
    }
    if (!root.IsMap()) {
        DCC_ERROR(Parser, "Root must be a YAML map");
        throw ParseError("Root must be a YAML map");
    }
    
    TestPaper paper;
    
    // Required fields
    validate_required(root, "title", "root");
    paper.title = as_string(root, "title", "root");
    DCC_assert_msg(!paper.title.empty(), "Title cannot be empty");
    DCC_DEBUG(Parser, "Test title: %s", paper.title.c_str());
    
    if (paper.title.empty()) {
        throw ParseError("root: 'title' cannot be empty");
    }
    
    // Optional fields
    paper.description = as_string(root, "description", "root");
    paper.duration_minutes = as_int(root, "duration_minutes", "root", 0);
    DCC_DEBUG(Parser, "Duration: %d minutes", paper.duration_minutes);
    DCC_assert_msg(paper.duration_minutes >= 0, "Duration cannot be negative");
    
    if (paper.duration_minutes < 0) {
        throw ParseError("root: 'duration_minutes' cannot be negative");
    }

    // Optional available_from - strict local datetime format: YYYY-MM-DDTHH:MM:SS
    paper.available_from = as_string(root, "available_from", "root");
    if (!paper.available_from.empty()) {
        if (!validate_available_from(paper.available_from)) {
            throw ParseError("root: 'available_from' must be a valid local date/time in YYYY-MM-DDTHH:MM:SS format");
        }
        DCC_DEBUG(Parser, "Available from: %s", paper.available_from.c_str());
    }
    
    // Sections
    validate_required(root, "sections", "root");
    DCC_assert_msg(root["sections"].IsSequence(), "Sections must be a sequence");
    DCC_assert_msg(root["sections"].size() > 0, "Test must have at least one section");
    
    if (!root["sections"].IsSequence()) {
        throw ParseError("root: 'sections' must be a sequence");
    }
    if (root["sections"].size() == 0) {
        throw ParseError("root: test must have at least one section");
    }
    
    std::vector<std::string> seen_section_names;
    for (size_t i = 0; i < root["sections"].size(); ++i) {
        const auto& sec_node = root["sections"][i];
        std::string sec_context = "root:section[" + std::to_string(i) + "]";
        DCC_DEBUG(Parser, "Parsing section %zu: %s", i, sec_context.c_str());
        Section section = parse_section(sec_node, sec_context);
        
        // Check for duplicate section names
        DCC_assert_msg(std::find(seen_section_names.begin(), seen_section_names.end(), section.name) == seen_section_names.end(),
                       "Duplicate section name");
        
        if (std::find(seen_section_names.begin(), seen_section_names.end(), section.name) != seen_section_names.end()) {
            throw ParseError("root: duplicate section name '" + section.name + "'");
        }
        seen_section_names.push_back(section.name);
        
        paper.sections.push_back(std::move(section));
    }
    
    // Validate total question count > 0
    size_t total_questions = 0;
    for (const auto& sec : paper.sections) {
        total_questions += sec.questions.size();
    }
    DCC_INFO(Parser, "Parsed test: %zu sections, %zu total questions", paper.sections.size(), total_questions);
    DCC_assert_msg(total_questions > 0, "Test must have at least one question total");
    
    if (total_questions == 0) {
        throw ParseError("root: test must have at least one question total");
    }
    
    return paper;
}

// --- Parse from String (In-Memory) ---

TestPaper TestParser::parse_from_string(const std::string& yaml_content) {
    DCC_SCOPED_TIMER("TestParser::parse_from_string");
    DCC_INFO(Parser, "Parsing YAML from string (%zu bytes)", yaml_content.size());
    
    DCC_assert_msg(!yaml_content.empty(), "YAML content cannot be empty");
    
    // Parse from string
    YAML::Node root;
    try {
        root = YAML::Load(yaml_content);
        DCC_DEBUG(Parser, "YAML string parsed successfully");
    } catch (const YAML::ParserException& e) {
        DCC_ERROR(Parser, "YAML syntax error: %s", e.what());
        throw ParseError("YAML syntax error: " + std::string(e.what()));
    }
    
    DCC_assert_msg(root, "YAML content is empty or contains only comments");
    DCC_assert_msg(root.IsMap(), "Root must be a YAML map");
    
    if (!root) {
        DCC_ERROR(Parser, "YAML content is empty or contains only comments");
        throw ParseError("YAML content is empty or contains only comments");
    }
    if (!root.IsMap()) {
        DCC_ERROR(Parser, "Root must be a YAML map");
        throw ParseError("Root must be a YAML map");
    }
    
    TestPaper paper;
    
    // Required fields
    validate_required(root, "title", "root");
    paper.title = as_string(root, "title", "root");
    DCC_assert_msg(!paper.title.empty(), "Title cannot be empty");
    DCC_DEBUG(Parser, "Test title: %s", paper.title.c_str());
    
    if (paper.title.empty()) {
        throw ParseError("root: 'title' cannot be empty");
    }
    
    // Optional fields
    paper.description = as_string(root, "description", "root");
    paper.duration_minutes = as_int(root, "duration_minutes", "root", 0);
    DCC_DEBUG(Parser, "Duration: %d minutes", paper.duration_minutes);
    DCC_assert_msg(paper.duration_minutes >= 0, "Duration cannot be negative");
    
    if (paper.duration_minutes < 0) {
        throw ParseError("root: 'duration_minutes' cannot be negative");
    }

    // Optional available_from - strict local datetime format: YYYY-MM-DDTHH:MM:SS
    paper.available_from = as_string(root, "available_from", "root");
    if (!paper.available_from.empty()) {
        if (!validate_available_from(paper.available_from)) {
            throw ParseError("root: 'available_from' must be a valid local date/time in YYYY-MM-DDTHH:MM:SS format");
        }
        DCC_DEBUG(Parser, "Available from: %s", paper.available_from.c_str());
    }
    
    // Sections
    validate_required(root, "sections", "root");
    DCC_assert_msg(root["sections"].IsSequence(), "Sections must be a sequence");
    DCC_assert_msg(root["sections"].size() > 0, "Test must have at least one section");
    
    if (!root["sections"].IsSequence()) {
        throw ParseError("root: 'sections' must be a sequence");
    }
    if (root["sections"].size() == 0) {
        throw ParseError("root: test must have at least one section");
    }
    
    std::vector<std::string> seen_section_names;
    for (size_t i = 0; i < root["sections"].size(); ++i) {
        const auto& sec_node = root["sections"][i];
        std::string sec_context = "root:section[" + std::to_string(i) + "]";
        DCC_DEBUG(Parser, "Parsing section %zu: %s", i, sec_context.c_str());
        Section section = parse_section(sec_node, sec_context);
        
        // Check for duplicate section names
        DCC_assert_msg(std::find(seen_section_names.begin(), seen_section_names.end(), section.name) == seen_section_names.end(),
                       "Duplicate section name");
        
        if (std::find(seen_section_names.begin(), seen_section_names.end(), section.name) != seen_section_names.end()) {
            throw ParseError("root: duplicate section name '" + section.name + "'");
        }
        seen_section_names.push_back(section.name);
        
        paper.sections.push_back(std::move(section));
    }
    
    // Validate total question count > 0
    size_t total_questions = 0;
    for (const auto& sec : paper.sections) {
        total_questions += sec.questions.size();
    }
    DCC_INFO(Parser, "Parsed test: %zu sections, %zu total questions", paper.sections.size(), total_questions);
    DCC_assert_msg(total_questions > 0, "Test must have at least one question total");
    
    if (total_questions == 0) {
        throw ParseError("root: test must have at least one question total");
    }
    
    return paper;
}

} // namespace dcc