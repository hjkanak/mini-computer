// Unit tests for the compiler, the processor, the memory system and the
// byte file format. Run with "make test".

#include <cstdint>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "alu.hpp"
#include "bytecode_io.hpp"
#include "compiler.hpp"
#include "cpu.hpp"
#include "faults.hpp"
#include "memory.hpp"
#include "mmu.hpp"

namespace {

int checks = 0;
int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        ++checks;                                                                 \
        if (!(condition)) {                                                       \
            ++failures;                                                           \
            std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " #condition << "\n"; \
        }                                                                         \
    } while (0)

#define CHECK_THROWS(statement, ExceptionType)                                    \
    do {                                                                          \
        ++checks;                                                                 \
        bool threw = false;                                                       \
        try {                                                                     \
            statement;                                                            \
        } catch (const ExceptionType&) {                                          \
            threw = true;                                                         \
        }                                                                         \
        if (!threw) {                                                             \
            ++failures;                                                           \
            std::cerr << __FILE__ << ":" << __LINE__ << ": no " #ExceptionType " from: " #statement << "\n"; \
        }                                                                         \
    } while (0)

// ---- helpers ----

std::vector<uint8_t> wordsToBytes(const std::vector<uint32_t>& words) {
    std::vector<uint8_t> bytes;
    for (uint32_t word : words) {
        for (int i = 0; i < 4; ++i) {
            bytes.push_back(static_cast<uint8_t>(word >> (8 * i)));
        }
    }
    return bytes;
}

uint32_t wordAt(const std::vector<uint8_t>& memory, uint32_t address) {
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
        value |= static_cast<uint32_t>(memory[address + i]) << (8 * i);
    }
    return value;
}

// a machine with one processor and room for a few processes
struct Machine {
    PhysicalMemory memory{PHYSICAL_MEMORY_SIZE};
    Mmu mmu{memory};
    std::ostringstream log;
    Processor cpu{0, mmu, log};

    // compiles the source, runs it as process pid and returns its data memory
    std::vector<uint8_t> run(const std::string& source, const std::vector<uint32_t>& data = {}, int pid = 1) {
        mmu.createAddressSpace(pid);
        mmu.loadImage(pid, AddressSpace::Instruction, toBytes(compileSource(source)));
        mmu.loadImage(pid, AddressSpace::Data, wordsToBytes(data));
        cpu.reset(pid);
        for (int rounds = 0; !cpu.halted() && rounds < 100000; ++rounds) {
            cpu.run(10);
        }
        CHECK(cpu.halted());
        return mmu.dumpData(pid);
    }
};

// ---- ALU ----

void testAddFlags() {
    Flags flags;
    CHECK(addWithFlags(2, 3, flags) == 5);
    CHECK(!flags.zero && !flags.negative && !flags.carry && !flags.overflow);

    addWithFlags(INT32_MAX, 1, flags);  // signed overflow
    CHECK(flags.overflow && flags.negative && !flags.carry && !flags.zero);

    CHECK(addWithFlags(-1, 1, flags) == 0);  // unsigned carry
    CHECK(flags.zero && flags.carry && !flags.overflow && !flags.negative);

    addWithFlags(INT32_MIN, INT32_MIN, flags);
    CHECK(flags.overflow && flags.carry && flags.zero);
}

void testSubtractFlags() {
    Flags flags;
    CHECK(subtractWithFlags(5, 5, flags) == 0);
    CHECK(flags.zero && flags.carry && !flags.negative && !flags.overflow);

    CHECK(subtractWithFlags(3, 5, flags) == -2);
    CHECK(flags.negative && !flags.carry && !flags.zero && !flags.overflow);

    subtractWithFlags(INT32_MIN, 1, flags);
    CHECK(flags.overflow && !flags.negative && flags.carry);

    subtractWithFlags(INT32_MAX, -1, flags);
    CHECK(flags.overflow && flags.negative);
}

void testArithmeticWithoutFlags() {
    CHECK(wrapAdd(INT32_MAX, 1) == INT32_MIN);
    CHECK(wrapSubtract(INT32_MIN, 1) == INT32_MAX);
    CHECK(wrapMultiply(65536, 65536) == 0);
    CHECK(divide(-7, 2) == -3);
    CHECK(divide(INT32_MIN, -1) == INT32_MIN);
    CHECK_THROWS(divide(1, 0), CpuFault);
}

void testConditions() {
    Flags equal;
    subtractWithFlags(4, 4, equal);
    CHECK(conditionHolds(COND_EQ, equal) && !conditionHolds(COND_NE, equal));
    CHECK(conditionHolds(COND_GE, equal) && conditionHolds(COND_LE, equal));
    CHECK(!conditionHolds(COND_GT, equal) && !conditionHolds(COND_LT, equal));
    CHECK(conditionHolds(COND_CS, equal) && conditionHolds(COND_LS, equal) && !conditionHolds(COND_HI, equal));

    Flags less;
    subtractWithFlags(-3, 2, less);  // signed less, unsigned higher
    CHECK(conditionHolds(COND_LT, less) && !conditionHolds(COND_GE, less));
    CHECK(conditionHolds(COND_HI, less) && !conditionHolds(COND_CC, less));
    CHECK(conditionHolds(COND_MI, less) && !conditionHolds(COND_PL, less));

    Flags greater;
    subtractWithFlags(9, 2, greater);
    CHECK(conditionHolds(COND_GT, greater) && conditionHolds(COND_PL, greater));
    CHECK(conditionHolds(COND_AL, greater));
}

// ---- compiler ----

std::vector<uint8_t> compileToBytes(const std::string& source) { return toBytes(compileSource(source)); }

// the array sum example of the language description, one instruction per line
void testCompileExample() {
    const std::string source =
        "x1 = 0 % index\n"
        "x2 = 0 % sum\n"
        "x3 = 0 % array address\n"
        "x4 = [x3] % read the size of array\n"
        ".loopback\n"
        "x15 = x1 - x4 % compare\n"
        "BEQ .exit\n"
        "x3 = x3 + 4 % increase the address\n"
        "x6 = [x3] % load the array data\n"
        "x2 = x2 + x6 % update sum\n"
        "x1 = x1 + 1 % increment index\n"
        "BAL .loopback\n"
        ".exit\n"
        "[x3] = x2\n";

    const std::vector<uint8_t> expected = {
        0x0F, 0x01, 0x00, 0x00,  //
        0x0F, 0x02, 0x00, 0x00,  //
        0x0F, 0x03, 0x00, 0x00,  //
        0x05, 0x04, 0x00, 0x03,  //
        0x02, 0x0F, 0x01, 0x04,  //
        0x10, 0x00, 0x00, 0x06,  //
        0x09, 0x03, 0x03, 0x04,  //
        0x05, 0x06, 0x00, 0x03,  //
        0x01, 0x02, 0x02, 0x06,  //
        0x09, 0x01, 0x01, 0x01,  //
        0x1E, 0x00, 0x00, 0xFA,  //
        0x06, 0x03, 0x00, 0x02,  //
        0x00, 0x00, 0x00, 0x00,  // halt added by the compiler
    };
    CHECK(compileToBytes(source) == expected);
}

void testCompileForms() {
    const std::vector<uint8_t> expected = {
        0x01, 0x05, 0x01, 0x02,  // x5 = x1 + x2
        0x0A, 0x01, 0x02, 0x14,  // x1 = x2 - 20
        0x03, 0x01, 0x02, 0x03,  // x1 = x2 * x3
        0x0C, 0x01, 0x02, 0x07,  // x1 = x2 / 7
        0x07, 0x04, 0x00, 0x09,  // x4 = x9
        0x0D, 0x01, 0x00, 0x28,  // x1 = [40]
        0x0E, 0x28, 0x00, 0x01,  // [40] = x1
        0x08, 0x00, 0x00, 0x07,  // print x7
        0x0D, 0x02, 0x00, 0x04,  // Read x2, 4
        0x0E, 0x08, 0x00, 0x03,  // Write x3, 8
        0x00, 0x00, 0x00, 0x00,
    };
    CHECK(compileToBytes("x5 = x1 + x2\nx1 = x2 - 20\nx1 = x2 * x3\nx1 = x2 / 7\nx4 = x9\n"
                         "x1 = [40]\n[40] = x1\nprint x7\nRead x2, 4\nWrite x3, 8\n") == expected);
}

void testCompileVectorForms() {
    const std::vector<uint8_t> expected = {
        0x21, 0x03, 0x01, 0x04,  // v3 = v1 + v4
        0x2A, 0x03, 0x01, 0x0F,  // v3 = v1 - 15
        0x33, 0x03, 0x01, 0x04,  // v3 = v1 * x4
        0x25, 0x01, 0x00, 0x02,  // v1 = [x2]
        0x2D, 0x01, 0x00, 0x20,  // v1 = [32]
        0x26, 0x02, 0x00, 0x01,  // [x2] = v1
        0x2E, 0x20, 0x00, 0x01,  // [32] = v1
        0x00, 0x00, 0x00, 0x00,
    };
    CHECK(compileToBytes("v3 = v1 + v4\nv3 = v1 - 15\nv3 = v1 * x4\nv1 = [x2]\nv1 = [32]\n"
                         "[x2] = v1\n[32] = v1\n") == expected);
}

void testCompileBranches() {
    // a backward branch, a forward branch and two labels at the same place
    const std::vector<uint8_t> expected = {
        0x0F, 0x01, 0x00, 0x03,  // x1 = 3
        0x0A, 0x01, 0x01, 0x01,  // x1 = x1 - 1
        0x11, 0x00, 0x00, 0xFF,  // BNE .again, back by one
        0x1A, 0x00, 0x00, 0x01,  // BGE .end, forward by one
        0x00, 0x00, 0x00, 0x00,
    };
    CHECK(compileToBytes("x1 = 3\n.again\nx1 = x1 - 1\nBNE .again\nBGE .end\n.end\n.stop\n") == expected);
}

void testCompileIgnoresCommentsAndBlankLines() {
    CHECK(compileToBytes("% only a comment\n\n   \n x1 = 1 % trailing\r\n") ==
          std::vector<uint8_t>({0x0F, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00}));
}

void testCompileErrors() {
    CHECK_THROWS(compileSource("x256 = 1\n"), CompileError);
    CHECK_THROWS(compileSource("v32 = v1 + v2\n"), CompileError);
    CHECK_THROWS(compileSource("x1 = 256\n"), CompileError);
    CHECK_THROWS(compileSource("x1 = -1\n"), CompileError);
    CHECK_THROWS(compileSource("5 = x1\n"), CompileError);
    CHECK_THROWS(compileSource("x1 = v1\n"), CompileError);
    CHECK_THROWS(compileSource("x1 = x2 + x3 + x4\n"), CompileError);
    CHECK_THROWS(compileSource("x1 = 5 + x2\n"), CompileError);
    CHECK_THROWS(compileSource("v1 = x1 + v2\n"), CompileError);
    CHECK_THROWS(compileSource("v1 = v2 / v3\n"), CompileError);
    CHECK_THROWS(compileSource("v1 = v2\n"), CompileError);
    CHECK_THROWS(compileSource("[x1] = 5\n"), CompileError);
    CHECK_THROWS(compileSource("x1 = [v1]\n"), CompileError);
    CHECK_THROWS(compileSource("x1 = [x2\n"), CompileError);
    CHECK_THROWS(compileSource("print v1\n"), CompileError);
    CHECK_THROWS(compileSource("Read x1\n"), CompileError);
    CHECK_THROWS(compileSource("Read x1, x2\n"), CompileError);
    CHECK_THROWS(compileSource("hello\n"), CompileError);
    CHECK_THROWS(compileSource("BEQ .missing\n"), CompileError);
    CHECK_THROWS(compileSource("BEQ loop\n"), CompileError);
    CHECK_THROWS(compileSource(".a\n.a\n"), CompileError);
    CHECK_THROWS(compileSource(" .a\n"), CompileError);
    CHECK_THROWS(compileSource(".a b\n"), CompileError);
    CHECK_THROWS(compileSource(".a_b\n"), CompileError);

    // the error names the line
    try {
        compileSource("x1 = 1\n\nx2 = = 3\n");
        CHECK(false);
    } catch (const CompileError& error) {
        CHECK(error.line() == 3);
    }

    // a branch has to stay within 127 instructions
    std::string far_forward = "BAL .end\n";
    for (int i = 0; i < 130; ++i) {
        far_forward += "x1 = 1\n";
    }
    far_forward += ".end\n";
    CHECK_THROWS(compileSource(far_forward), CompileError);

    // and the program has to fit the instruction memory
    std::string too_long;
    for (int i = 0; i < 256; ++i) {
        too_long += "x1 = 1\n";
    }
    CHECK_THROWS(compileSource(too_long), CompileError);
}

// ---- byte files ----

void testByteFileRoundTrip() {
    const std::string path = "unit_test_round_trip.byte";
    const std::vector<uint8_t> bytes = {0x00, 0xFF, 0x10, 0xAB, 0x01, 0x02, 0x03, 0x04};
    writeByteFile(path, bytes);
    CHECK(readByteFile(path) == bytes);

    // short numbers, lower case and a partial last line are accepted
    {
        std::FILE* file = std::fopen(path.c_str(), "w");
        std::fputs("F 1 0 0\nff 00 a\n", file);
        std::fclose(file);
    }
    CHECK(readByteFile(path) == std::vector<uint8_t>({0x0F, 0x01, 0x00, 0x00, 0xFF, 0x00, 0x0A, 0x00}));

    {
        std::FILE* file = std::fopen(path.c_str(), "w");
        std::fputs("01 02 zz 04\n", file);
        std::fclose(file);
    }
    CHECK_THROWS(readByteFile(path), std::runtime_error);
    {
        std::FILE* file = std::fopen(path.c_str(), "w");
        std::fputs("100 00 00 00\n", file);
        std::fclose(file);
    }
    CHECK_THROWS(readByteFile(path), std::runtime_error);

    std::remove(path.c_str());
    CHECK_THROWS(readByteFile("does_not_exist.byte"), std::runtime_error);
}

// ---- memory ----

void testFrameAllocator() {
    FrameAllocator frames;
    CHECK(frames.freeCount() == NUM_FRAMES - 1);

    std::vector<int> taken;
    for (uint32_t i = 0; i < NUM_FRAMES - 1; ++i) {
        const int frame = frames.allocate();
        CHECK(frame > 0);  // frame 0 is never handed out
        taken.push_back(frame);
    }
    CHECK(frames.allocate() == -1);

    frames.release(static_cast<uint32_t>(taken[3]));
    CHECK(frames.freeCount() == 1);
    CHECK(frames.allocate() == taken[3]);

    frames.release(RESERVED_FRAME);
    CHECK(frames.freeCount() == 0);
}

void testPhysicalMemory() {
    PhysicalMemory memory(16);
    memory.writeByte(15, 0xAB);
    CHECK(memory.readByte(15) == 0xAB);
    CHECK_THROWS(memory.readByte(16), MemoryFault);
    CHECK_THROWS(memory.writeByte(100, 1), MemoryFault);
    memory.clear(0, 16);
    CHECK(memory.readByte(15) == 0);
    CHECK_THROWS(memory.clear(8, 9), MemoryFault);
}

void testMmuTranslation() {
    PhysicalMemory memory(PHYSICAL_MEMORY_SIZE);
    Mmu mmu(memory);
    mmu.createAddressSpace(1);
    mmu.createAddressSpace(2);

    // words round trip and are stored least significant byte first
    mmu.writeWord(1, 8, 0x11223344);
    CHECK(mmu.readWord(1, 8) == 0x11223344);
    CHECK(mmu.dumpData(1)[8] == 0x44 && mmu.dumpData(1)[11] == 0x11);

    // processes do not see each other's data
    mmu.writeWord(2, 8, 7);
    CHECK(mmu.readWord(1, 8) == 0x11223344);
    CHECK(mmu.readWord(2, 8) == 7);

    // a word may cross a page boundary
    mmu.writeWord(1, PAGE_SIZE - 2, 0xAABBCCDD);
    CHECK(mmu.readWord(1, PAGE_SIZE - 2) == 0xAABBCCDD);

    // untouched data memory reads as zero, even on a reused frame
    CHECK(mmu.readWord(1, 3000) == 0);
    mmu.destroyAddressSpace(1);
    mmu.createAddressSpace(3);
    CHECK(mmu.readWord(3, 8) == 0);

    CHECK_THROWS(mmu.readWord(3, DATA_SPACE_SIZE), MemoryFault);
    CHECK_THROWS(mmu.readWord(3, DATA_SPACE_SIZE - 2), MemoryFault);
    CHECK_THROWS(mmu.readWord(99, 0), MemoryFault);
}

void testMmuFramesAreReturned() {
    PhysicalMemory memory(PHYSICAL_MEMORY_SIZE);
    Mmu mmu(memory);
    const uint32_t free_at_start = mmu.freeFrames();

    mmu.createAddressSpace(1);
    mmu.loadImage(1, AddressSpace::Instruction, std::vector<uint8_t>(PAGE_SIZE + 4, 1));  // two pages
    mmu.loadImage(1, AddressSpace::Data, std::vector<uint8_t>(10, 2));                    // one page
    CHECK(mmu.freeFrames() == free_at_start - 3);

    mmu.writeWord(1, 5 * PAGE_SIZE, 1);  // a new data page is mapped on first use
    CHECK(mmu.freeFrames() == free_at_start - 4);

    mmu.destroyAddressSpace(1);
    CHECK(mmu.freeFrames() == free_at_start);
    mmu.destroyAddressSpace(1);  // destroying twice does no harm
    CHECK(mmu.freeFrames() == free_at_start);
}

void testMmuRunsOutOfFrames() {
    PhysicalMemory memory(PHYSICAL_MEMORY_SIZE);
    Mmu mmu(memory);
    mmu.createAddressSpace(1);
    for (uint32_t page = 0; page < NUM_DATA_PAGES; ++page) {
        mmu.writeWord(1, page * PAGE_SIZE, 1);
    }
    mmu.createAddressSpace(2);
    for (uint32_t page = 0; page < NUM_DATA_PAGES - 1; ++page) {
        mmu.writeWord(2, page * PAGE_SIZE, 1);
    }
    CHECK(mmu.freeFrames() == 0);
    CHECK_THROWS(mmu.writeWord(2, 7 * PAGE_SIZE, 1), MemoryFault);

    mmu.destroyAddressSpace(1);
    mmu.writeWord(2, 7 * PAGE_SIZE, 1);  // works again once frames are free
    CHECK(mmu.readWord(2, 7 * PAGE_SIZE) == 1);
}

void testInstructionFetchNeedsMappedPage() {
    PhysicalMemory memory(PHYSICAL_MEMORY_SIZE);
    Mmu mmu(memory);
    mmu.createAddressSpace(1);
    mmu.loadImage(1, AddressSpace::Instruction, {0x0F, 0x01, 0x00, 0x05});

    const Instruction inst = mmu.fetchInstruction(1, 0);
    CHECK(inst.opcode == OP_MOVE_CONST && inst.dest == 1 && inst.src1 == 0 && inst.src2 == 5);
    CHECK_THROWS(mmu.fetchInstruction(1, PAGE_SIZE), MemoryFault);
    CHECK_THROWS(mmu.fetchInstruction(1, INSTRUCTION_SPACE_SIZE), MemoryFault);
}

// ---- processor ----

void testScalarProgram() {
    Machine machine;
    const auto data = machine.run(
        "x1 = 6\n"
        "x2 = 7\n"
        "x3 = x1 * x2\n"
        "x4 = x3 - 2\n"
        "x5 = x4 / 4\n"
        "x6 = x5\n"
        "[0] = x3\n"
        "[4] = x4\n"
        "[8] = x6\n");
    CHECK(wordAt(data, 0) == 42);
    CHECK(wordAt(data, 4) == 40);
    CHECK(wordAt(data, 8) == 10);
}

void testNegativeNumbers() {
    Machine machine;
    const auto data = machine.run("x1 = 3\nx2 = x1 - 10\nx3 = x2 * x1\n[0] = x2\n[4] = x3\n");
    CHECK(wordAt(data, 0) == 0xFFFFFFF9u);  // -7
    CHECK(wordAt(data, 4) == static_cast<uint32_t>(-21));
}

void testMemoryAddressing() {
    Machine machine;
    const auto data = machine.run(
        "x1 = [0]\n"
        "x2 = 20\n"
        "x3 = [x2]\n"
        "x4 = x1 + x3\n"
        "[x2] = x4\n"
        "Write x4, 100\n"
        "Read x5, 100\n"
        "[104] = x5\n",
        {5, 0, 0, 0, 0, 11});
    CHECK(wordAt(data, 20) == 16);
    CHECK(wordAt(data, 100) == 16);
    CHECK(wordAt(data, 104) == 16);
}

void testLoopsAndFlags() {
    Machine machine;
    // 1 + 2 + ... + 10 with a loop
    auto data = machine.run(
        "x1 = 10\n"
        "x2 = 0\n"
        ".loop\n"
        "x2 = x2 + x1\n"
        "x1 = x1 - 1\n"
        "BNE .loop\n"
        "[0] = x2\n");
    CHECK(wordAt(data, 0) == 55);
    CHECK(machine.cpu.state().flags.zero);

    // signed and unsigned comparisons choose different branches
    Machine other;
    data = other.run(
        "x1 = 0\n"
        "x2 = 1\n"
        "x3 = x1 - x2\n"   // -1
        "x4 = 0\n"
        "x5 = x3 - x2\n"   // compare -1 with 1
        "BLT .signedless\n"
        "x4 = 99\n"
        ".signedless\n"
        "BHI .unsignedhigher\n"
        "x4 = x4 + 50\n"
        ".unsignedhigher\n"
        "[0] = x4\n");
    CHECK(wordAt(data, 0) == 0);  // both branches taken
}

void testSumOfArray() {
    Machine machine;
    const auto data = machine.run(
        "x1 = 0\nx2 = 0\nx3 = 0\nx4 = [x3]\n"
        ".loopback\n"
        "x15 = x1 - x4\n"
        "BEQ .exit\n"
        "x3 = x3 + 4\n"
        "x6 = [x3]\n"
        "x2 = x2 + x6\n"
        "x1 = x1 + 1\n"
        "BAL .loopback\n"
        ".exit\n"
        "x3 = x3 + 4\n"
        "[x3] = x2\n",
        {4, 100, 200, 300, 400});
    CHECK(wordAt(data, 20) == 1000);
}

void testVectorOperations() {
    Machine machine;
    const auto data = machine.run(
        "v1 = [0]\n"        // 1 .. 8
        "v2 = [32]\n"       // 10, 20 .. 80
        "v3 = v1 + v2\n"
        "[64] = v3\n"
        "v4 = v2 - v1\n"
        "x1 = 3\n"
        "x2 = 96\n"
        "[x2] = v4\n"
        "v5 = v1 * x1\n"
        "[128] = v5\n"
        "v6 = v1 + 100\n"
        "[160] = v6\n"
        "v7 = v1 * v2\n"
        "[192] = v7\n"
        "v8 = v2 - 5\n"
        "[224] = v8\n"
        "v1 = v1 * 0\n"     // the destination may also be an operand
        "x3 = 128\n"
        "x3 = x3 * 2\n"
        "[x3] = v1\n",
        {1, 2, 3, 4, 5, 6, 7, 8, 10, 20, 30, 40, 50, 60, 70, 80});

    for (uint32_t lane = 0; lane < 8; ++lane) {
        const uint32_t a = lane + 1;
        const uint32_t b = 10 * (lane + 1);
        CHECK(wordAt(data, 64 + 4 * lane) == a + b);
        CHECK(wordAt(data, 96 + 4 * lane) == b - a);
        CHECK(wordAt(data, 128 + 4 * lane) == 3 * a);
        CHECK(wordAt(data, 160 + 4 * lane) == a + 100);
        CHECK(wordAt(data, 192 + 4 * lane) == a * b);
        CHECK(wordAt(data, 224 + 4 * lane) == b - 5);
        CHECK(wordAt(data, 256 + 4 * lane) == 0);
    }
}

void testVectorAccessLeavesAddressRegister() {
    Machine machine;
    machine.run("x1 = 4\nv1 = [x1]\n[x1] = v1\n");
    CHECK(machine.cpu.state().x[1] == 4);
}

void testPrintWritesToLog() {
    Machine machine;
    machine.run("x1 = 255\nprint x1\nx2 = x1 + 1\nprint x2\nx3 = 0\nx3 = x3 - 1\nprint x3\n", {}, 7);
    CHECK(machine.log.str() == "Process 7: x1 : 0xFF\nProcess 7: x2 : 0x100\nProcess 7: x3 : 0xFFFFFFFF\n");
}

void testFaults() {
    {
        Machine machine;
        machine.mmu.createAddressSpace(1);
        machine.mmu.loadImage(1, AddressSpace::Instruction, toBytes(compileSource("x1 = 1\nx2 = 0\nx3 = x1 / x2\n")));
        machine.cpu.reset(1);
        CHECK_THROWS(machine.cpu.run(100), CpuFault);
    }
    {
        Machine machine;  // illegal opcode
        machine.mmu.createAddressSpace(1);
        machine.mmu.loadImage(1, AddressSpace::Instruction, {0x77, 0, 0, 0});
        machine.cpu.reset(1);
        CHECK_THROWS(machine.cpu.run(1), CpuFault);
    }
    {
        Machine machine;  // vector register out of range in hand written bytecode
        machine.mmu.createAddressSpace(1);
        machine.mmu.loadImage(1, AddressSpace::Instruction, {OP_VADD_VEC, 40, 1, 2});
        machine.cpu.reset(1);
        CHECK_THROWS(machine.cpu.run(1), CpuFault);
    }
    {
        Machine machine;  // branch to before the start of the program
        machine.mmu.createAddressSpace(1);
        machine.mmu.loadImage(1, AddressSpace::Instruction, {OP_BRANCH_BASE + COND_AL, 0, 0, 0xF0});
        machine.cpu.reset(1);
        CHECK_THROWS(machine.cpu.run(1), CpuFault);
    }
    {
        Machine machine;  // running off the end of the loaded code
        machine.mmu.createAddressSpace(1);
        machine.mmu.loadImage(1, AddressSpace::Instruction, {OP_MOVE_CONST, 1, 0, 1});
        machine.cpu.reset(1);
        machine.cpu.run(1);
        CHECK(!machine.cpu.halted());
        machine.cpu.run(1);  // the next word is zero, which is a halt
        CHECK(machine.cpu.halted());
    }
}

void testProcessorReuse() {
    Machine machine;
    machine.run("x1 = 9\n[0] = x1\n", {}, 1);
    CHECK(machine.cpu.state().x[1] == 9);

    machine.cpu.release();
    CHECK(machine.cpu.isIdle());
    CHECK(machine.cpu.state().x[1] == 0 && machine.cpu.state().pc == 0);

    const auto data = machine.run("x2 = x1 + 1\n[0] = x2\n", {}, 2);  // x1 starts at zero again
    CHECK(wordAt(data, 0) == 1);
}

void testTwoProcessesShareTheMemory() {
    PhysicalMemory memory(PHYSICAL_MEMORY_SIZE);
    Mmu mmu(memory);
    std::ostringstream log;
    Processor first(0, mmu, log);
    Processor second(1, mmu, log);

    for (int pid = 1; pid <= 2; ++pid) {
        mmu.createAddressSpace(pid);
        mmu.loadImage(pid, AddressSpace::Instruction,
                      toBytes(compileSource(pid == 1 ? "x1 = 11\n[0] = x1\n" : "x1 = 22\n[0] = x1\n")));
    }
    first.reset(1);
    second.reset(2);
    while (!first.halted() || !second.halted()) {  // interleaved, one instruction at a time
        first.run(1);
        second.run(1);
    }
    CHECK(wordAt(mmu.dumpData(1), 0) == 11);
    CHECK(wordAt(mmu.dumpData(2), 0) == 22);
}

}  // namespace

int main() {
    testAddFlags();
    testSubtractFlags();
    testArithmeticWithoutFlags();
    testConditions();

    testCompileExample();
    testCompileForms();
    testCompileVectorForms();
    testCompileBranches();
    testCompileIgnoresCommentsAndBlankLines();
    testCompileErrors();

    testByteFileRoundTrip();

    testFrameAllocator();
    testPhysicalMemory();
    testMmuTranslation();
    testMmuFramesAreReturned();
    testMmuRunsOutOfFrames();
    testInstructionFetchNeedsMappedPage();

    testScalarProgram();
    testNegativeNumbers();
    testMemoryAddressing();
    testLoopsAndFlags();
    testSumOfArray();
    testVectorOperations();
    testVectorAccessLeavesAddressRegister();
    testPrintWritesToLog();
    testFaults();
    testProcessorReuse();
    testTwoProcessesShareTheMemory();

    std::cout << checks - failures << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
