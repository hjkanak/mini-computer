#ifndef PROGRAM_REQUEST_HPP
#define PROGRAM_REQUEST_HPP

#include <string>

// A program the user wants to run: its source file and, optionally, a
// .byte file with the initial data.
struct ProgramRequest {
    std::string program_path;
    std::string data_path;  // empty when the program starts with empty memory
};

#endif
