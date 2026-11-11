// Paging. Every process sees its own logical memory, split into an
// instruction space and a data space. Both are cut into pages and each page
// is mapped to a frame of the shared physical memory.

#ifndef MMU_HPP
#define MMU_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "config.hpp"
#include "isa.hpp"
#include "memory.hpp"

enum class AddressSpace { Instruction, Data };

// Hands out the frames of the physical memory. Frame 0 is reserved.
class FrameAllocator {
public:
    FrameAllocator();

    int allocate();  // -1 when no frame is free
    void release(uint32_t frame);
    uint32_t freeCount() const;

private:
    std::array<bool, NUM_FRAMES> in_use_;
};

// Maps the logical pages of one process to frames. The instruction pages
// come first, followed by the data pages.
class PageTable {
public:
    static constexpr int NOT_MAPPED = -1;

    PageTable();

    static uint32_t indexOf(AddressSpace space, uint32_t logical_address);

    int frameAt(uint32_t index) const;
    void map(uint32_t index, uint32_t frame);
    const std::array<int, NUM_LOGICAL_PAGES>& entries() const;

private:
    std::array<int, NUM_LOGICAL_PAGES> entries_;
};

class Mmu {
public:
    explicit Mmu(PhysicalMemory& memory);

    void createAddressSpace(int pid);
    // gives all frames of the process back
    void destroyAddressSpace(int pid);

    // maps the pages needed for image and copies it to the start of the space
    void loadImage(int pid, AddressSpace space, const std::vector<uint8_t>& image);
    // the whole data space of the process, unmapped pages read as zero
    std::vector<uint8_t> dumpData(int pid) const;

    Instruction fetchInstruction(int pid, uint32_t address);
    uint32_t readWord(int pid, uint32_t address);
    void writeWord(int pid, uint32_t address, uint32_t value);

    uint32_t freeFrames() const;
    static uint32_t usableFrames();
    static uint32_t pagesFor(size_t bytes);

private:
    // logical to physical address. Data pages are mapped on first use.
    uint32_t translate(int pid, AddressSpace space, uint32_t logical_address);
    uint8_t readByte(int pid, AddressSpace space, uint32_t logical_address);
    void writeByte(int pid, AddressSpace space, uint32_t logical_address, uint8_t value);
    int allocateFrame();
    PageTable& tableOf(int pid);
    const PageTable& tableOf(int pid) const;

    PhysicalMemory& memory_;
    FrameAllocator frames_;
    std::map<int, PageTable> tables_;
};

#endif
