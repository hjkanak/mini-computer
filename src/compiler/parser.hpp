#ifndef PARSER_HPP
#define PARSER_HPP

#include <string>

#include "isa.hpp"

struct ParsedLine {
    enum class Kind { Blank, Label, Instruction, Branch };

    Kind kind = Kind::Blank;
    std::string label;          // the label (Label) or the jump target (Branch), without the dot
    Instruction instruction{};  // for a Branch the offset is filled in by the assembler
};

// throws CompileError
ParsedLine parseLine(const std::string& text, int line_number);

#endif
