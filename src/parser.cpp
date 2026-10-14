#include "parser.h"
#include <yaml-cpp/yaml.h>
#include <stdexcept>

namespace dcc {

TestPaper TestParser::parse(const std::string& yaml_path) {
    YAML::Node root = YAML::LoadFile(yaml_path);
    TestPaper paper;
    paper.title = root["title"].as<std::string>("");
    paper.description = root["description"].as<std::string>("");
    paper.duration_minutes = root["duration_minutes"].as<int>(0);

    for (const auto& sec_node : root["sections"]) {
        Section section;
        section.name = sec_node["name"].as<std::string>("");
        for (const auto& q_node : sec_node["questions"]) {
            Question q;
            q.id = q_node["id"].as<std::string>("");
            q.type = q_node["type"].as<std::string>("");
            q.prompt = q_node["prompt"].as<std::string>("");
            q.answer_key = q_node["answer_key"].as<std::string>("");

            if (q.type == "mcq") {
                for (const auto& opt_node : q_node["options"]) {
                    Option opt;
                    opt.id = opt_node["id"].as<std::string>("");
                    opt.text = opt_node["text"].as<std::string>("");
                    q.options.push_back(std::move(opt));
                }
            }
            section.questions.push_back(std::move(q));
        }
        paper.sections.push_back(std::move(section));
    }
    return paper;
}

} // namespace dcc