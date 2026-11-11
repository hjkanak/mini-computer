#include "bytecode_io.hpp"

#include <fstream>
#include <iomanip>
#include <stdexcept>

std::vector<uint8_t> readByteFile(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("cannot open '" + path + "'");
    }

    std::vector<uint8_t> bytes;
    std::string token;
    while (file >> token) {
        size_t used = 0;
        unsigned long value = 0;
        try {
            value = std::stoul(token, &used, 16);
        } catch (const std::exception&) {
            used = 0;
        }
        if (used != token.size() || value > 0xFF) {
            throw std::runtime_error("'" + path + "' has an invalid byte '" + token + "'");
        }
        bytes.push_back(static_cast<uint8_t>(value));
    }

    while (bytes.size() % 4 != 0) {
        bytes.push_back(0);
    }
    return bytes;
}

void writeByteFile(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::ofstream file(path);
    if (!file) {
        throw std::runtime_error("cannot create '" + path + "'");
    }

    file << std::hex << std::uppercase << std::setfill('0');
    for (size_t i = 0; i < bytes.size(); ++i) {
        file << std::setw(2) << static_cast<int>(bytes[i]);
        file << (i % 4 == 3 || i + 1 == bytes.size() ? '\n' : ' ');
    }

    if (!file) {
        throw std::runtime_error("cannot write '" + path + "'");
    }
}

std::vector<uint8_t> toBytes(const std::vector<Instruction>& program) {
    std::vector<uint8_t> bytes;
    bytes.reserve(program.size() * INSTRUCTION_SIZE);
    for (const Instruction& inst : program) {
        bytes.push_back(inst.opcode);
        bytes.push_back(inst.dest);
        bytes.push_back(inst.src1);
        bytes.push_back(inst.src2);
    }
    return bytes;
}
