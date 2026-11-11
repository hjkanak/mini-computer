#include "mmu.hpp"

#include <string>

#include "faults.hpp"

namespace {

uint32_t spaceSize(AddressSpace space) {
    return space == AddressSpace::Instruction ? INSTRUCTION_SPACE_SIZE : DATA_SPACE_SIZE;
}

}  // namespace

FrameAllocator::FrameAllocator() {
    in_use_.fill(false);
    in_use_[RESERVED_FRAME] = true;
}

int FrameAllocator::allocate() {
    for (uint32_t frame = 0; frame < NUM_FRAMES; ++frame) {
        if (!in_use_[frame]) {
            in_use_[frame] = true;
            return static_cast<int>(frame);
        }
    }
    return -1;
}

void FrameAllocator::release(uint32_t frame) {
    if (frame != RESERVED_FRAME && frame < NUM_FRAMES) {
        in_use_[frame] = false;
    }
}

uint32_t FrameAllocator::freeCount() const {
    uint32_t count = 0;
    for (bool used : in_use_) {
        if (!used) {
            ++count;
        }
    }
    return count;
}

PageTable::PageTable() { entries_.fill(NOT_MAPPED); }

uint32_t PageTable::indexOf(AddressSpace space, uint32_t logical_address) {
    const uint32_t page = logical_address / PAGE_SIZE;
    return space == AddressSpace::Instruction ? page : NUM_INSTRUCTION_PAGES + page;
}

int PageTable::frameAt(uint32_t index) const { return entries_[index]; }

void PageTable::map(uint32_t index, uint32_t frame) { entries_[index] = static_cast<int>(frame); }

const std::array<int, NUM_LOGICAL_PAGES>& PageTable::entries() const { return entries_; }

Mmu::Mmu(PhysicalMemory& memory) : memory_(memory) {}

void Mmu::createAddressSpace(int pid) { tables_[pid] = PageTable(); }

void Mmu::destroyAddressSpace(int pid) {
    const auto found = tables_.find(pid);
    if (found == tables_.end()) {
        return;
    }
    for (int frame : found->second.entries()) {
        if (frame != PageTable::NOT_MAPPED) {
            frames_.release(static_cast<uint32_t>(frame));
        }
    }
    tables_.erase(found);
}

void Mmu::loadImage(int pid, AddressSpace space, const std::vector<uint8_t>& image) {
    if (image.size() > spaceSize(space)) {
        throw MemoryFault("image does not fit in its address space");
    }
    if (pagesFor(image.size()) > frames_.freeCount()) {
        throw MemoryFault("not enough free frames to load the image");
    }

    PageTable& table = tableOf(pid);
    for (size_t offset = 0; offset < image.size(); offset += PAGE_SIZE) {
        const uint32_t index = PageTable::indexOf(space, static_cast<uint32_t>(offset));
        if (table.frameAt(index) == PageTable::NOT_MAPPED) {
            table.map(index, static_cast<uint32_t>(allocateFrame()));
        }
    }
    for (size_t i = 0; i < image.size(); ++i) {
        writeByte(pid, space, static_cast<uint32_t>(i), image[i]);
    }
}

std::vector<uint8_t> Mmu::dumpData(int pid) const {
    const PageTable& table = tableOf(pid);
    std::vector<uint8_t> dump(DATA_SPACE_SIZE, 0);
    for (uint32_t page = 0; page < NUM_DATA_PAGES; ++page) {
        const int frame = table.frameAt(NUM_INSTRUCTION_PAGES + page);
        if (frame == PageTable::NOT_MAPPED) {
            continue;
        }
        for (uint32_t i = 0; i < PAGE_SIZE; ++i) {
            dump[page * PAGE_SIZE + i] = memory_.readByte(static_cast<uint32_t>(frame) * PAGE_SIZE + i);
        }
    }
    return dump;
}

Instruction Mmu::fetchInstruction(int pid, uint32_t address) {
    Instruction inst;
    inst.opcode = readByte(pid, AddressSpace::Instruction, address);
    inst.dest = readByte(pid, AddressSpace::Instruction, address + 1);
    inst.src1 = readByte(pid, AddressSpace::Instruction, address + 2);
    inst.src2 = readByte(pid, AddressSpace::Instruction, address + 3);
    return inst;
}

// words are stored least significant byte first
uint32_t Mmu::readWord(int pid, uint32_t address) {
    uint32_t value = 0;
    for (int i = 0; i < WORD_SIZE; ++i) {
        value |= static_cast<uint32_t>(readByte(pid, AddressSpace::Data, address + i)) << (8 * i);
    }
    return value;
}

void Mmu::writeWord(int pid, uint32_t address, uint32_t value) {
    for (int i = 0; i < WORD_SIZE; ++i) {
        writeByte(pid, AddressSpace::Data, address + i, static_cast<uint8_t>(value >> (8 * i)));
    }
}

uint32_t Mmu::freeFrames() const { return frames_.freeCount(); }

uint32_t Mmu::usableFrames() { return NUM_FRAMES - 1; }

uint32_t Mmu::pagesFor(size_t bytes) { return static_cast<uint32_t>((bytes + PAGE_SIZE - 1) / PAGE_SIZE); }

uint32_t Mmu::translate(int pid, AddressSpace space, uint32_t logical_address) {
    if (logical_address >= spaceSize(space)) {
        throw MemoryFault("address " + std::to_string(logical_address) + " is outside the " +
                          (space == AddressSpace::Instruction ? "instruction" : "data") + " space");
    }

    PageTable& table = tableOf(pid);
    const uint32_t index = PageTable::indexOf(space, logical_address);
    int frame = table.frameAt(index);
    if (frame == PageTable::NOT_MAPPED) {
        if (space == AddressSpace::Instruction) {
            throw MemoryFault("instruction fetch from unmapped address " + std::to_string(logical_address));
        }
        frame = allocateFrame();
        table.map(index, static_cast<uint32_t>(frame));
    }
    return static_cast<uint32_t>(frame) * PAGE_SIZE + logical_address % PAGE_SIZE;
}

uint8_t Mmu::readByte(int pid, AddressSpace space, uint32_t logical_address) {
    return memory_.readByte(translate(pid, space, logical_address));
}

void Mmu::writeByte(int pid, AddressSpace space, uint32_t logical_address, uint8_t value) {
    memory_.writeByte(translate(pid, space, logical_address), value);
}

int Mmu::allocateFrame() {
    const int frame = frames_.allocate();
    if (frame < 0) {
        throw MemoryFault("out of physical memory");
    }
    memory_.clear(static_cast<uint32_t>(frame) * PAGE_SIZE, PAGE_SIZE);
    return frame;
}

PageTable& Mmu::tableOf(int pid) {
    const auto found = tables_.find(pid);
    if (found == tables_.end()) {
        throw MemoryFault("process " + std::to_string(pid) + " has no address space");
    }
    return found->second;
}

const PageTable& Mmu::tableOf(int pid) const {
    const auto found = tables_.find(pid);
    if (found == tables_.end()) {
        throw MemoryFault("process " + std::to_string(pid) + " has no address space");
    }
    return found->second;
}
