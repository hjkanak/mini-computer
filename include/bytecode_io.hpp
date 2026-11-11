// Reading and writing the .byte files.
// A .byte file is text: four bytes per line, written in hex and separated
// by spaces, e.g. "FF FF FF FF".

#ifndef BYTECODE_IO_HPP
#define BYTECODE_IO_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "isa.hpp"

// the result is padded with zeros to a multiple of 4 bytes
std::vector<uint8_t> readByteFile(const std::string& path);

void writeByteFile(const std::string& path, const std::vector<uint8_t>& bytes);

std::vector<uint8_t> toBytes(const std::vector<Instruction>& program);

#endif
