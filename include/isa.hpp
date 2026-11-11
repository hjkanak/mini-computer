// Instruction set shared by the compiler and the processor.
//
// Every instruction is 4 bytes: | opcode | dest | src1 | src2 |
//
//   math      dest = result, src1 = first operand, src2 = second operand
//             (a register number, or the constant itself for *_CONST)
//   move      dest = target register, src1 = 0, src2 = register or constant
//   read      dest = target register, src1 = 0, src2 = address register
//             (READ_REG) or constant address (READ_CONST)
//   write     dest = address register (WRITE_REG) or constant address
//             (WRITE_CONST), src1 = 0, src2 = register holding the value
//   print     dest = 0, src1 = 0, src2 = register to print
//   branch    dest = 0, src1 = 0, src2 = signed distance in instructions
//             from the branch to its target
//   vector    same layout as the scalar forms, dest and src1 are vector
//             registers, src2 is a vector register (_VEC), an x register
//             (_SCALAR) or a constant (_CONST)

#ifndef ISA_HPP
#define ISA_HPP

#include <cstdint>

constexpr int NUM_INT_REGS = 256;
constexpr int NUM_VECTOR_REGS = 32;
constexpr int VECTOR_LANES = 8;
constexpr int WORD_SIZE = 4;
constexpr int INSTRUCTION_SIZE = 4;
constexpr int MAX_CONSTANT = 255;

enum Opcode : uint8_t {
    OP_HALT = 0x00,

    OP_ADD_REG = 0x01,
    OP_SUB_REG = 0x02,
    OP_MUL_REG = 0x03,
    OP_DIV_REG = 0x04,
    OP_READ_REG = 0x05,
    OP_WRITE_REG = 0x06,
    OP_MOVE_REG = 0x07,
    OP_PRINT = 0x08,

    OP_ADD_CONST = 0x09,
    OP_SUB_CONST = 0x0A,
    OP_MUL_CONST = 0x0B,
    OP_DIV_CONST = 0x0C,
    OP_READ_CONST = 0x0D,
    OP_WRITE_CONST = 0x0E,
    OP_MOVE_CONST = 0x0F,

    // branch opcode = OP_BRANCH_BASE + condition
    OP_BRANCH_BASE = 0x10,

    OP_VADD_VEC = 0x21,
    OP_VSUB_VEC = 0x22,
    OP_VMUL_VEC = 0x23,
    OP_VREAD_REG = 0x25,
    OP_VWRITE_REG = 0x26,

    OP_VADD_CONST = 0x29,
    OP_VSUB_CONST = 0x2A,
    OP_VMUL_CONST = 0x2B,
    OP_VREAD_CONST = 0x2D,
    OP_VWRITE_CONST = 0x2E,

    OP_VADD_SCALAR = 0x31,
    OP_VSUB_SCALAR = 0x32,
    OP_VMUL_SCALAR = 0x33
};

// distance between the register form and the constant form of an opcode
constexpr uint8_t CONST_FORM_OFFSET = 0x08;
// distance between the vector form and the x-register form of a vector opcode
constexpr uint8_t VECTOR_SCALAR_OFFSET = 0x10;

enum Condition : uint8_t {
    COND_EQ = 0,
    COND_NE,
    COND_CS,
    COND_CC,
    COND_MI,
    COND_PL,
    COND_VS,
    COND_VC,
    COND_HI,
    COND_LS,
    COND_GE,
    COND_LT,
    COND_GT,
    COND_LE,
    COND_AL
};

struct Instruction {
    uint8_t opcode;
    uint8_t dest;
    uint8_t src1;
    uint8_t src2;
};

constexpr uint8_t branchOpcode(Condition condition) {
    return static_cast<uint8_t>(OP_BRANCH_BASE + condition);
}

constexpr bool isBranch(uint8_t opcode) {
    return opcode >= OP_BRANCH_BASE && opcode <= branchOpcode(COND_AL);
}

constexpr Condition branchCondition(uint8_t opcode) {
    return static_cast<Condition>(opcode - OP_BRANCH_BASE);
}

#endif
