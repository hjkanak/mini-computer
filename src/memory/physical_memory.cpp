#include "memory.hpp"

#include <algorithm>
#include <string>

#include "faults.hpp"

PhysicalMemory::PhysicalMemory(uint32_t size) : bytes_(size, 0) {}

uint32_t PhysicalMemory::size() const { return static_cast<uint32_t>(bytes_.size()); }

uint8_t PhysicalMemory::readByte(uint32_t address) const {
    checkRange(address, 1);
    return bytes_[address];
}

void PhysicalMemory::writeByte(uint32_t address, uint8_t value) {
    checkRange(address, 1);
    bytes_[address] = value;
}

void PhysicalMemory::clear(uint32_t start, uint32_t length) {
    checkRange(start, length);
    std::fill_n(bytes_.begin() + start, length, 0);
}

void PhysicalMemory::checkRange(uint32_t address, uint32_t length) const {
    if (address > size() || length > size() - address) {
        throw MemoryFault("physical address " + std::to_string(address) + " is outside memory");
    }
}
