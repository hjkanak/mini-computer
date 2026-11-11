#ifndef LOADER_HPP
#define LOADER_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "mmu.hpp"
#include "program_request.hpp"

// A compiled program together with its initial data, ready to be loaded.
struct ProgramImage {
    std::string name;
    std::vector<uint8_t> program;
    std::vector<uint8_t> data;
    std::string output_path;  // where the data memory is written when the program ends
};

class Loader {
public:
    explicit Loader(Mmu& mmu);

    // compiles the source into program.byte and reads it back together with the data file
    ProgramImage prepare(const ProgramRequest& request);

    // Gives the process its address space and copies the image in.
    // Returns false when there are not enough free frames right now,
    // throws when the image can never fit.
    bool install(int pid, const ProgramImage& image);

    // Writes the data memory to image.output_path and frees the frames.
    // Nothing is written for a program that had no data and left its memory empty,
    // the return value tells whether a file was written.
    bool finish(int pid, const ProgramImage& image);
    // frees the frames without writing anything
    void discard(int pid);

private:
    Mmu& mmu_;
};

#endif
