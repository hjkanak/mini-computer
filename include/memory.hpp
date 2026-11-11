#ifndef MEMORY_HPP
#define MEMORY_HPP

#include <cstdint>
#include <vector>

// The physical memory: a plain array of bytes.
class PhysicalMemory {
public:
    explicit PhysicalMemory(uint32_t size);

    uint32_t size() const;
    uint8_t readByte(uint32_t address) const;
    void writeByte(uint32_t address, uint8_t value);
    void clear(uint32_t start, uint32_t length);

private:
    void checkRange(uint32_t address, uint32_t length) const;

    std::vector<uint8_t> bytes_;
};

#endif
