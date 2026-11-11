#ifndef CPU_HPP
#define CPU_HPP

#include <array>
#include <cstdint>
#include <ostream>

#include "alu.hpp"
#include "isa.hpp"
#include "mmu.hpp"

using VectorRegister = std::array<int32_t, VECTOR_LANES>;

// Everything that makes up the state of a processor.
struct CpuState {
    std::array<int32_t, NUM_INT_REGS> x{};
    std::array<VectorRegister, NUM_VECTOR_REGS> v{};
    uint32_t pc = 0;
    Flags flags;
    bool halted = false;
};

class Processor {
public:
    static constexpr int NO_PROCESS = -1;

    // print instructions write to log
    Processor(int id, Mmu& mmu, std::ostream& log);

    // starts running process pid from its first instruction
    void reset(int pid);
    // the processor is free again
    void release();

    // executes up to instruction_count instructions, stops early at a halt
    void run(int instruction_count);

    int id() const { return id_; }
    int pid() const { return pid_; }
    bool isIdle() const { return pid_ == NO_PROCESS; }
    bool halted() const { return state_.halted; }
    const CpuState& state() const { return state_; }

private:
    using BinaryOperation = int32_t (*)(int32_t, int32_t);
    enum class OperandMode { Vector, Scalar, Constant };

    void step();
    Instruction fetch();
    void execute(const Instruction& inst, uint32_t address);
    void executeBranch(const Instruction& inst, uint32_t address);
    void executeVectorMath(const Instruction& inst, BinaryOperation operation, OperandMode mode);

    uint32_t addressFrom(uint8_t reg) const;
    VectorRegister& vectorRegister(uint8_t number);
    void loadVector(uint8_t dest, uint32_t address);
    void storeVector(uint32_t address, uint8_t source);
    void print(uint8_t reg);

    int id_;
    int pid_ = NO_PROCESS;
    Mmu& mmu_;
    std::ostream& log_;
    CpuState state_;
};

#endif
