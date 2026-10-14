#pragma once
#include <string>
#include <vector>
#include <optional>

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
};

struct Section {
    std::string name;
    std::vector<Question> questions;
};

struct TestPaper {
    std::string title;
    std::string description;
    int duration_minutes = 0;
    std::vector<Section> sections;
};

class TestParser {
public:
    static TestPaper parse(const std::string& yaml_path);
};

} // namespace dcc