#ifndef COMPILER_HPP
#define COMPILER_HPP

#include <stdexcept>
#include <string>
#include <vector>

#include "isa.hpp"

class CompileError : public std::runtime_error {
public:
    // line is 1-based, 0 means the error is not tied to one line
    CompileError(int line, const std::string& message)
        : std::runtime_error(line > 0 ? "line " + std::to_string(line) + ": " + message : message),
          line_(line) {}

    int line() const { return line_; }

private:
    int line_;
};

// Translates a program to bytecode. A halt instruction is added at the end.
std::vector<Instruction> compileSource(const std::string& source);

// throws std::runtime_error if the file cannot be read
std::vector<Instruction> compileFile(const std::string& path);

#endif
