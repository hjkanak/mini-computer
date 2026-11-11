#ifndef SHELL_HPP
#define SHELL_HPP

#include <string>
#include <vector>

#include "console.hpp"
#include "program_request.hpp"

// Reads commands from stdin without ever blocking, so the scheduler can
// keep running programs while the user types.
//
//   <program.txt> [data.byte]   start a program
//   exit                        stop reading commands, running programs finish
class Shell {
public:
    explicit Shell(Console& console);

    // takes whatever is waiting on stdin and returns the programs
    // that were started by complete lines
    std::vector<ProgramRequest> readCommands();

    // true after "exit" or when stdin reaches its end
    bool isClosed() const { return closed_; }

private:
    static bool inputReady();
    void consume(char c, std::vector<ProgramRequest>& requests);
    void handleLine(const std::string& line, std::vector<ProgramRequest>& requests);

    Console& console_;
    std::string line_;
    bool closed_ = false;
};

#endif
