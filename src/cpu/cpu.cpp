#include "cpu.hpp"

#include <sstream>

#include "faults.hpp"

Processor::Processor(int id, Mmu& mmu, std::ostream& log) : id_(id), mmu_(mmu), log_(log) {}

void Processor::reset(int pid) {
    state_ = CpuState{};
    pid_ = pid;
}

void Processor::release() {
    state_ = CpuState{};
    pid_ = NO_PROCESS;
}

void Processor::run(int instruction_count) {
    if (isIdle()) {
        return;
    }
    for (int i = 0; i < instruction_count && !state_.halted; ++i) {
        step();
    }
}

// The pc moves on before the instruction runs, a branch measures its
// distance from the address the instruction was fetched from.
void Processor::step() {
    const uint32_t address = state_.pc;
    const Instruction inst = fetch();
    state_.pc += INSTRUCTION_SIZE;
    execute(inst, address);
}

Instruction Processor::fetch() { return mmu_.fetchInstruction(pid_, state_.pc); }

void Processor::execute(const Instruction& inst, uint32_t address) {
    if (isBranch(inst.opcode)) {
        executeBranch(inst, address);
        return;
    }

    auto& x = state_.x;
    Flags& flags = state_.flags;
    const uint8_t d = inst.dest;
    const uint8_t a = inst.src1;
    const uint8_t b = inst.src2;
    const int32_t constant = b;

    switch (inst.opcode) {
        case OP_HALT: state_.halted = true; break;

        case OP_ADD_REG: x[d] = addWithFlags(x[a], x[b], flags); break;
        case OP_SUB_REG: x[d] = subtractWithFlags(x[a], x[b], flags); break;
        case OP_MUL_REG: x[d] = wrapMultiply(x[a], x[b]); break;
        case OP_DIV_REG: x[d] = divide(x[a], x[b]); break;
        case OP_ADD_CONST: x[d] = addWithFlags(x[a], constant, flags); break;
        case OP_SUB_CONST: x[d] = subtractWithFlags(x[a], constant, flags); break;
        case OP_MUL_CONST: x[d] = wrapMultiply(x[a], constant); break;
        case OP_DIV_CONST: x[d] = divide(x[a], constant); break;

        case OP_MOVE_REG: x[d] = x[b]; break;
        case OP_MOVE_CONST: x[d] = constant; break;

        case OP_READ_REG: x[d] = static_cast<int32_t>(mmu_.readWord(pid_, addressFrom(b))); break;
        case OP_READ_CONST: x[d] = static_cast<int32_t>(mmu_.readWord(pid_, b)); break;
        case OP_WRITE_REG: mmu_.writeWord(pid_, addressFrom(d), static_cast<uint32_t>(x[b])); break;
        case OP_WRITE_CONST: mmu_.writeWord(pid_, d, static_cast<uint32_t>(x[b])); break;

        case OP_PRINT: print(b); break;

        case OP_VADD_VEC: executeVectorMath(inst, wrapAdd, OperandMode::Vector); break;
        case OP_VSUB_VEC: executeVectorMath(inst, wrapSubtract, OperandMode::Vector); break;
        case OP_VMUL_VEC: executeVectorMath(inst, wrapMultiply, OperandMode::Vector); break;
        case OP_VADD_SCALAR: executeVectorMath(inst, wrapAdd, OperandMode::Scalar); break;
        case OP_VSUB_SCALAR: executeVectorMath(inst, wrapSubtract, OperandMode::Scalar); break;
        case OP_VMUL_SCALAR: executeVectorMath(inst, wrapMultiply, OperandMode::Scalar); break;
        case OP_VADD_CONST: executeVectorMath(inst, wrapAdd, OperandMode::Constant); break;
        case OP_VSUB_CONST: executeVectorMath(inst, wrapSubtract, OperandMode::Constant); break;
        case OP_VMUL_CONST: executeVectorMath(inst, wrapMultiply, OperandMode::Constant); break;

        case OP_VREAD_REG: loadVector(d, addressFrom(b)); break;
        case OP_VREAD_CONST: loadVector(d, b); break;
        case OP_VWRITE_REG: storeVector(addressFrom(d), b); break;
        case OP_VWRITE_CONST: storeVector(d, b); break;

        default: {
            std::ostringstream message;
            message << "illegal instruction 0x" << std::hex << static_cast<int>(inst.opcode) << " at address "
                    << std::dec << address;
            throw CpuFault(message.str());
        }
    }
}

void Processor::executeBranch(const Instruction& inst, uint32_t address) {
    if (!conditionHolds(branchCondition(inst.opcode), state_.flags)) {
        return;
    }
    const int distance = static_cast<int8_t>(inst.src2);
    const int64_t target = static_cast<int64_t>(address) + static_cast<int64_t>(distance) * INSTRUCTION_SIZE;
    if (target < 0) {
        throw CpuFault("branch to an address before the start of the program");
    }
    state_.pc = static_cast<uint32_t>(target);
}

void Processor::executeVectorMath(const Instruction& inst, BinaryOperation operation, OperandMode mode) {
    VectorRegister& dest = vectorRegister(inst.dest);
    const VectorRegister& first = vectorRegister(inst.src1);

    const VectorRegister* second_vector = nullptr;
    int32_t second_scalar = 0;
    if (mode == OperandMode::Vector) {
        second_vector = &vectorRegister(inst.src2);
    } else if (mode == OperandMode::Scalar) {
        second_scalar = state_.x[inst.src2];
    } else {
        second_scalar = inst.src2;
    }

    for (int lane = 0; lane < VECTOR_LANES; ++lane) {
        const int32_t second = second_vector ? (*second_vector)[lane] : second_scalar;
        dest[lane] = operation(first[lane], second);
    }
}

uint32_t Processor::addressFrom(uint8_t reg) const { return static_cast<uint32_t>(state_.x[reg]); }

VectorRegister& Processor::vectorRegister(uint8_t number) {
    if (number >= NUM_VECTOR_REGS) {
        throw CpuFault("invalid vector register v" + std::to_string(number));
    }
    return state_.v[number];
}

// the address register is left unchanged
void Processor::loadVector(uint8_t dest, uint32_t address) {
    VectorRegister& target = vectorRegister(dest);
    for (int lane = 0; lane < VECTOR_LANES; ++lane) {
        target[lane] = static_cast<int32_t>(mmu_.readWord(pid_, address + lane * WORD_SIZE));
    }
}

void Processor::storeVector(uint32_t address, uint8_t source) {
    const VectorRegister& values = vectorRegister(source);
    for (int lane = 0; lane < VECTOR_LANES; ++lane) {
        mmu_.writeWord(pid_, address + lane * WORD_SIZE, static_cast<uint32_t>(values[lane]));
    }
}

void Processor::print(uint8_t reg) {
    log_ << "Process " << pid_ << ": x" << static_cast<int>(reg) << " : 0x" << std::hex << std::uppercase
         << static_cast<uint32_t>(state_.x[reg]) << std::dec << std::nouppercase << '\n'
         << std::flush;
}
