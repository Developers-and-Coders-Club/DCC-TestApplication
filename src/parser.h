#pragma once
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <yaml-cpp/yaml.h>

namespace dcc {

struct Option {
    std::string id;
    std::string text;
};

struct Question {
    std::string id;
    std::string type; // "mcq", "fill_blank", "short_answer"
    std::string prompt;
    std::vector<Option> options; // for MCQ
    std::string answer_key;      // for grading reference
    int points = 1;              // default 1 point per question
    int max_length = 2000;       // max characters for short_answer (capped at 2000)
};

struct Section {
    std::string name;
    std::vector<Question> questions;
};

struct TestPaper {
    std::string title;
    std::string description;
    int duration_minutes = 0;
    std::string available_from;  // Optional scheduled start time (local, ISO-like: YYYY-MM-DDTHH:MM:SS)
    std::vector<Section> sections;
};

class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& msg) : std::runtime_error(msg) {}
};

class TestParser {
public:
    static TestPaper parse(const std::string& yaml_path);
    static TestPaper parse_from_string(const std::string& yaml_content);

private:
    static void validate_required(const YAML::Node& node, const std::string& key, const std::string& context);
    static std::string as_string(const YAML::Node& node, const std::string& key, const std::string& context, const std::string& default_val = "");
    static int as_int(const YAML::Node& node, const std::string& key, const std::string& context, int default_val = 0);
    static void parse_options(const YAML::Node& node, Question& q, const std::string& context);
    static Question parse_question(const YAML::Node& node, const std::string& context);
    static Section parse_section(const YAML::Node& node, const std::string& context);

    // available_from validation
    static bool is_leap_year(int year);
    static int days_in_month(int year, int month);
    static bool validate_available_from(const std::string& s);
};

} // namespace dcc