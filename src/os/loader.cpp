#include "loader.hpp"

#include <algorithm>
#include <stdexcept>

#include "bytecode_io.hpp"
#include "compiler.hpp"
#include "config.hpp"

namespace {

// prog.txt -> prog.out.byte
std::string outputPathFor(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    const size_t dot = path.find_last_of('.');
    const bool has_extension = dot != std::string::npos && (slash == std::string::npos || dot > slash);
    return (has_extension ? path.substr(0, dot) : path) + ".out.byte";
}

// the data memory without its trailing zero words, but never shorter than the input
size_t outputLength(const std::vector<uint8_t>& dump, size_t input_length) {
    size_t length = dump.size();
    while (length > 0 && dump[length - 1] == 0) {
        --length;
    }
    length = std::max(length, input_length);
    length = std::max<size_t>(length, WORD_SIZE);
    return (length + WORD_SIZE - 1) / WORD_SIZE * WORD_SIZE;
}

}  // namespace

Loader::Loader(Mmu& mmu) : mmu_(mmu) {}

ProgramImage Loader::prepare(const ProgramRequest& request) {
    ProgramImage image;
    image.name = request.program_path;

    writeByteFile(PROGRAM_BYTE_FILE, toBytes(compileFile(request.program_path)));
    image.program = readByteFile(PROGRAM_BYTE_FILE);

    if (!request.data_path.empty()) {
        image.data = readByteFile(request.data_path);
        if (image.data.size() > DATA_SPACE_SIZE) {
            throw std::runtime_error("'" + request.data_path + "' is larger than the data memory (" +
                                     std::to_string(DATA_SPACE_SIZE) + " bytes)");
        }
    }

    image.output_path = outputPathFor(request.data_path.empty() ? request.program_path : request.data_path);
    return image;
}

bool Loader::install(int pid, const ProgramImage& image) {
    const uint32_t frames_needed = Mmu::pagesFor(image.program.size()) + Mmu::pagesFor(image.data.size());
    if (frames_needed > Mmu::usableFrames()) {
        throw std::runtime_error("needs " + std::to_string(frames_needed) + " frames but the machine only has " +
                                 std::to_string(Mmu::usableFrames()));
    }
    if (frames_needed > mmu_.freeFrames()) {
        return false;
    }

    mmu_.createAddressSpace(pid);
    mmu_.loadImage(pid, AddressSpace::Instruction, image.program);
    mmu_.loadImage(pid, AddressSpace::Data, image.data);
    return true;
}

bool Loader::finish(int pid, const ProgramImage& image) {
    bool written = false;
    try {
        std::vector<uint8_t> dump = mmu_.dumpData(pid);
        const bool untouched = image.data.empty() && std::all_of(dump.begin(), dump.end(),
                                                                  [](uint8_t byte) { return byte == 0; });
        if (!untouched) {
            dump.resize(outputLength(dump, image.data.size()));
            writeByteFile(image.output_path, dump);
            written = true;
        }
    } catch (...) {
        mmu_.destroyAddressSpace(pid);
        throw;
    }
    mmu_.destroyAddressSpace(pid);
    return written;
}

void Loader::discard(int pid) { mmu_.destroyAddressSpace(pid); }
