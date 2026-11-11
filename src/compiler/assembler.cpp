#include <fstream>
#include <map>
#include <sstream>

#include "compiler.hpp"
#include "config.hpp"
#include "parser.hpp"

namespace {

constexpr int MAX_BRANCH_DISTANCE_BACK = -128;
constexpr int MAX_BRANCH_DISTANCE_FORWARD = 127;
constexpr size_t MAX_INSTRUCTIONS = INSTRUCTION_SPACE_SIZE / INSTRUCTION_SIZE;

struct PendingBranch {
    size_t index;  // position of the branch in the program
    std::string label;
    int line;
};

}  // namespace

// Pass 1 parses every line, remembers where the labels are and which
// branches still need a target. Pass 2 fills in the branch distances.
std::vector<Instruction> compileSource(const std::string& source) {
    std::vector<Instruction> program;
    std::map<std::string, size_t> labels;
    std::vector<PendingBranch> pending;

    std::istringstream lines(source);
    std::string text;
    int line_number = 0;
    while (std::getline(lines, text)) {
        ++line_number;
        const ParsedLine parsed = parseLine(text, line_number);

        switch (parsed.kind) {
            case ParsedLine::Kind::Blank:
                break;
            case ParsedLine::Kind::Label:
                if (!labels.emplace(parsed.label, program.size()).second) {
                    throw CompileError(line_number, "label ." + parsed.label + " is defined twice");
                }
                break;
            case ParsedLine::Kind::Branch:
                pending.push_back({program.size(), parsed.label, line_number});
                program.push_back(parsed.instruction);
                break;
            case ParsedLine::Kind::Instruction:
                program.push_back(parsed.instruction);
                break;
        }
    }

    for (const PendingBranch& branch : pending) {
        const auto target = labels.find(branch.label);
        if (target == labels.end()) {
            throw CompileError(branch.line, "label ." + branch.label + " is not defined");
        }
        const long distance = static_cast<long>(target->second) - static_cast<long>(branch.index);
        if (distance < MAX_BRANCH_DISTANCE_BACK || distance > MAX_BRANCH_DISTANCE_FORWARD) {
            throw CompileError(branch.line, "label ." + branch.label + " is too far from the branch");
        }
        program[branch.index].src2 = static_cast<uint8_t>(static_cast<int8_t>(distance));
    }

    program.push_back(Instruction{OP_HALT, 0, 0, 0});
    if (program.size() > MAX_INSTRUCTIONS) {
        throw CompileError(0, "the program has " + std::to_string(program.size()) +
                                  " instructions, the limit is " + std::to_string(MAX_INSTRUCTIONS));
    }
    return program;
}

std::vector<Instruction> compileFile(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("cannot open '" + path + "'");
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return compileSource(buffer.str());
}
