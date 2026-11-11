#include "parser.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

#include "compiler.hpp"

namespace {

enum class OperandKind { IntRegister, VectorRegister, Constant, MemoryAtRegister, MemoryAtConstant };

struct Operand {
    OperandKind kind;
    int value;
};

struct BinaryExpression {
    Operand left;
    char op;
    Operand right;
};

const std::map<std::string, Condition> BRANCH_SUFFIXES = {
    {"EQ", COND_EQ}, {"NE", COND_NE}, {"CS", COND_CS}, {"CC", COND_CC}, {"MI", COND_MI},
    {"PL", COND_PL}, {"VS", COND_VS}, {"VC", COND_VC}, {"HI", COND_HI}, {"LS", COND_LS},
    {"GE", COND_GE}, {"LT", COND_LT}, {"GT", COND_GT}, {"LE", COND_LE}, {"AL", COND_AL},
};

std::string trim(const std::string& text) {
    const char* whitespace = " \t\r\n";
    const size_t first = text.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        return "";
    }
    const size_t last = text.find_last_not_of(whitespace);
    return text.substr(first, last - first + 1);
}

std::string toUpper(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

std::string stripComment(const std::string& line) {
    return line.substr(0, line.find('%'));
}

bool isNumber(const std::string& text) {
    return !text.empty() && std::all_of(text.begin(), text.end(),
                                        [](unsigned char c) { return std::isdigit(c) != 0; });
}

bool isName(const std::string& text) {
    return !text.empty() && std::all_of(text.begin(), text.end(),
                                        [](unsigned char c) { return std::isalnum(c) != 0; });
}

Instruction makeInstruction(uint8_t opcode, int dest, int src1, int src2) {
    return Instruction{opcode, static_cast<uint8_t>(dest), static_cast<uint8_t>(src1),
                       static_cast<uint8_t>(src2)};
}

class LineParser {
public:
    LineParser(const std::string& text, int line_number) : raw_(text), line_(line_number) {}

    ParsedLine parse() {
        const std::string code = trim(stripComment(raw_));
        if (code.empty()) {
            return ParsedLine{};
        }
        if (code[0] == '.') {
            return parseLabel(code);
        }

        const size_t keyword_end = code.find_first_of(" \t");
        const std::string keyword = toUpper(code.substr(0, keyword_end));
        const std::string rest = keyword_end == std::string::npos ? "" : trim(code.substr(keyword_end));

        if (keyword == "PRINT") {
            return instruction(parsePrint(rest));
        }
        if (keyword == "READ" || keyword == "WRITE") {
            return instruction(parseLegacyMemory(keyword == "READ", rest));
        }
        if (keyword.size() == 3 && keyword[0] == 'B' && BRANCH_SUFFIXES.count(keyword.substr(1)) != 0) {
            return parseBranch(keyword, rest);
        }
        return instruction(parseAssignment(code));
    }

private:
    [[noreturn]] void fail(const std::string& message) const { throw CompileError(line_, message); }

    static ParsedLine instruction(const Instruction& inst) {
        ParsedLine parsed;
        parsed.kind = ParsedLine::Kind::Instruction;
        parsed.instruction = inst;
        return parsed;
    }

    ParsedLine parseLabel(const std::string& code) const {
        if (raw_[0] != '.') {
            fail("a label must start in the first column");
        }
        const std::string name = code.substr(1);
        if (!isName(name)) {
            fail("a label may only contain letters and digits after the dot");
        }
        ParsedLine parsed;
        parsed.kind = ParsedLine::Kind::Label;
        parsed.label = name;
        return parsed;
    }

    ParsedLine parseBranch(const std::string& keyword, const std::string& target) const {
        if (target.size() < 2 || target[0] != '.' || !isName(target.substr(1))) {
            fail("expected a label like .loop after " + keyword);
        }
        ParsedLine parsed;
        parsed.kind = ParsedLine::Kind::Branch;
        parsed.label = target.substr(1);
        parsed.instruction = makeInstruction(branchOpcode(BRANCH_SUFFIXES.at(keyword.substr(1))), 0, 0, 0);
        return parsed;
    }

    Instruction parsePrint(const std::string& rest) const {
        const Operand reg = parseOperand(rest);
        if (reg.kind != OperandKind::IntRegister) {
            fail("print needs an x register");
        }
        return makeInstruction(OP_PRINT, 0, 0, reg.value);
    }

    // Read x1, 0   or   Write x1, 0
    Instruction parseLegacyMemory(bool is_read, const std::string& rest) const {
        std::string spaced = rest;
        std::replace(spaced.begin(), spaced.end(), ',', ' ');
        std::istringstream words(spaced);
        std::string reg_text;
        std::string address_text;
        std::string extra;
        if (!(words >> reg_text >> address_text) || (words >> extra)) {
            fail(std::string("expected: ") + (is_read ? "Read" : "Write") + " x<n>, <address>");
        }
        const Operand reg = parseOperand(reg_text);
        const Operand address = parseOperand(address_text);
        if (reg.kind != OperandKind::IntRegister || address.kind != OperandKind::Constant) {
            fail("the register must be an x register and the address a constant");
        }
        return is_read ? makeInstruction(OP_READ_CONST, reg.value, 0, address.value)
                       : makeInstruction(OP_WRITE_CONST, address.value, 0, reg.value);
    }

    Instruction parseAssignment(const std::string& code) const {
        const size_t equals = code.find('=');
        if (equals == std::string::npos) {
            fail("unknown statement '" + code + "'");
        }
        const Operand dest = parseOperand(trim(code.substr(0, equals)));
        const std::string rhs = trim(code.substr(equals + 1));

        switch (dest.kind) {
            case OperandKind::IntRegister:
                return assignToIntRegister(dest.value, rhs);
            case OperandKind::VectorRegister:
                return assignToVectorRegister(dest.value, rhs);
            case OperandKind::MemoryAtRegister:
            case OperandKind::MemoryAtConstant:
                return storeToMemory(dest, rhs);
            case OperandKind::Constant:
                break;
        }
        fail("cannot assign to a constant");
    }

    Instruction assignToIntRegister(int dest, const std::string& rhs) const {
        const size_t op_position = rhs.find_first_of("+-*/");
        if (op_position == std::string::npos) {
            return loadIntRegister(dest, parseOperand(rhs));
        }

        const BinaryExpression expr = splitBinary(rhs, op_position);
        if (expr.left.kind != OperandKind::IntRegister) {
            fail("the first operand must be an x register");
        }
        if (expr.right.kind != OperandKind::IntRegister && expr.right.kind != OperandKind::Constant) {
            fail("the second operand must be an x register or a constant");
        }

        uint8_t opcode = integerOpcode(expr.op);
        if (expr.right.kind == OperandKind::Constant) {
            opcode += CONST_FORM_OFFSET;
        }
        return makeInstruction(opcode, dest, expr.left.value, expr.right.value);
    }

    // x1 = 5, x1 = x2, x1 = [x2], x1 = [40]
    Instruction loadIntRegister(int dest, const Operand& source) const {
        switch (source.kind) {
            case OperandKind::Constant:
                return makeInstruction(OP_MOVE_CONST, dest, 0, source.value);
            case OperandKind::IntRegister:
                return makeInstruction(OP_MOVE_REG, dest, 0, source.value);
            case OperandKind::MemoryAtRegister:
                return makeInstruction(OP_READ_REG, dest, 0, source.value);
            case OperandKind::MemoryAtConstant:
                return makeInstruction(OP_READ_CONST, dest, 0, source.value);
            case OperandKind::VectorRegister:
                break;
        }
        fail("a vector cannot be assigned to an x register");
    }

    Instruction assignToVectorRegister(int dest, const std::string& rhs) const {
        const size_t op_position = rhs.find_first_of("+-*/");
        if (op_position == std::string::npos) {
            const Operand source = parseOperand(rhs);
            if (source.kind == OperandKind::MemoryAtRegister) {
                return makeInstruction(OP_VREAD_REG, dest, 0, source.value);
            }
            if (source.kind == OperandKind::MemoryAtConstant) {
                return makeInstruction(OP_VREAD_CONST, dest, 0, source.value);
            }
            fail("a vector register can only be loaded from memory or computed from vectors");
        }

        const BinaryExpression expr = splitBinary(rhs, op_position);
        if (expr.left.kind != OperandKind::VectorRegister) {
            fail("the first operand of a vector operation must be a v register");
        }

        uint8_t opcode = vectorOpcode(expr.op);
        switch (expr.right.kind) {
            case OperandKind::VectorRegister:
                break;
            case OperandKind::IntRegister:
                opcode += VECTOR_SCALAR_OFFSET;
                break;
            case OperandKind::Constant:
                opcode += CONST_FORM_OFFSET;
                break;
            default:
                fail("the second operand must be a v register, an x register or a constant");
        }
        return makeInstruction(opcode, dest, expr.left.value, expr.right.value);
    }

    // [x2] = x1, [40] = x1, [x2] = v1, [40] = v1
    Instruction storeToMemory(const Operand& address, const std::string& rhs) const {
        const Operand source = parseOperand(rhs);
        const bool register_address = address.kind == OperandKind::MemoryAtRegister;

        if (source.kind == OperandKind::IntRegister) {
            return makeInstruction(register_address ? OP_WRITE_REG : OP_WRITE_CONST, address.value, 0,
                                   source.value);
        }
        if (source.kind == OperandKind::VectorRegister) {
            return makeInstruction(register_address ? OP_VWRITE_REG : OP_VWRITE_CONST, address.value, 0,
                                   source.value);
        }
        fail("only a register can be stored to memory");
    }

    BinaryExpression splitBinary(const std::string& rhs, size_t op_position) const {
        return BinaryExpression{parseOperand(trim(rhs.substr(0, op_position))), rhs[op_position],
                                parseOperand(trim(rhs.substr(op_position + 1)))};
    }

    uint8_t integerOpcode(char op) const {
        switch (op) {
            case '+': return OP_ADD_REG;
            case '-': return OP_SUB_REG;
            case '*': return OP_MUL_REG;
            default: return OP_DIV_REG;
        }
    }

    uint8_t vectorOpcode(char op) const {
        switch (op) {
            case '+': return OP_VADD_VEC;
            case '-': return OP_VSUB_VEC;
            case '*': return OP_VMUL_VEC;
            default: break;
        }
        fail("vectors do not support division");
    }

    Operand parseOperand(const std::string& text) const {
        if (text.empty()) {
            fail("missing operand");
        }
        return text.front() == '[' ? parseMemoryOperand(text) : parseSimpleOperand(text);
    }

    Operand parseSimpleOperand(const std::string& text) const {
        if (text.empty()) {
            fail("missing operand");
        }
        const char prefix = static_cast<char>(std::tolower(static_cast<unsigned char>(text[0])));
        const std::string digits = text.substr(1);

        if (prefix == 'x' && isNumber(digits)) {
            return Operand{OperandKind::IntRegister, toNumber(digits, NUM_INT_REGS - 1, "register number")};
        }
        if (prefix == 'v' && isNumber(digits)) {
            return Operand{OperandKind::VectorRegister,
                           toNumber(digits, NUM_VECTOR_REGS - 1, "vector register number")};
        }
        if (isNumber(text)) {
            return Operand{OperandKind::Constant, toNumber(text, MAX_CONSTANT, "constant")};
        }
        fail("unknown operand '" + text + "'");
    }

    // [x2] or [40]
    Operand parseMemoryOperand(const std::string& text) const {
        if (text.back() != ']') {
            fail("missing ']' in '" + text + "'");
        }
        const Operand address = parseSimpleOperand(trim(text.substr(1, text.size() - 2)));
        if (address.kind == OperandKind::IntRegister) {
            return Operand{OperandKind::MemoryAtRegister, address.value};
        }
        if (address.kind == OperandKind::Constant) {
            return Operand{OperandKind::MemoryAtConstant, address.value};
        }
        fail("an address must be an x register or a constant");
    }

    int toNumber(const std::string& digits, int max, const std::string& what) const {
        if (digits.size() > 4 || std::stoi(digits) > max) {
            fail(what + " " + digits + " is out of range (0 to " + std::to_string(max) + ")");
        }
        return std::stoi(digits);
    }

    const std::string& raw_;
    int line_;
};

}  // namespace

ParsedLine parseLine(const std::string& text, int line_number) {
    return LineParser(text, line_number).parse();
}
