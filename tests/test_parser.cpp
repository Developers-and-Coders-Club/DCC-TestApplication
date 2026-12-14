#include "parser.h"
#include <iostream>
#include <fstream>
#include <cassert>

int main() {
    // Create a sample YAML for testing
    const char* yaml = R"(
title: "Sample Test"
description: "Demo test for scaffolding"
duration_minutes: 60
available_from: "2026-01-01T00:00:00"
sections:
  - name: "Section A"
    questions:
      - id: "q1"
        type: "mcq"
        prompt: "What is 2+2?"
        answer_key: "a"
        options:
          - id: "a"
            text: "4"
          - id: "b"
            text: "5"
      - id: "q2"
        type: "fill_blank"
        prompt: "The capital of France is ___."
        answer_key: "Paris"
      - id: "q3"
        type: "short_answer"
        prompt: "Explain photosynthesis briefly."
        answer_key: "Process by which plants convert light to chemical energy."
        max_length: 2000
)";

    std::ofstream ofs("sample_test.yaml");
    ofs << yaml;
    ofs.close();

    try {
        auto paper = dcc::TestParser::parse("sample_test.yaml");
        std::cout << "Parsed: " << paper.title << " (" << paper.sections.size() << " sections)\n";
        std::cout << "Available from: " << paper.available_from << "\n";
        for (const auto& sec : paper.sections) {
            std::cout << "  Section: " << sec.name << " (" << sec.questions.size() << " questions)\n";
            for (const auto& q : sec.questions) {
                std::cout << "    Q" << q.id << " [" << q.type << "]: " << q.prompt << "\n";
            }
        }

        for (const auto& sec : paper.sections) {
            for (const auto& q : sec.questions) {
                if (q.id == "q3") {
                    assert(q.max_length > 0 && q.max_length <= 2000);
                }
            }
        }
        // Verify available_from was parsed
        assert(paper.available_from == "2026-01-01T00:00:00");
        std::cout << "SUCCESS: Parser works.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
}