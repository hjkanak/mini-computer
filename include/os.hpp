#ifndef OS_HPP
#define OS_HPP

#include <fstream>

#include "console.hpp"
#include "loader.hpp"
#include "memory.hpp"
#include "mmu.hpp"
#include "program_request.hpp"
#include "scheduler.hpp"

// The whole machine: memory, loader, scheduler and the shell.
class Os {
public:
    Os();

    // compiles and starts a program, reports the problem if it cannot
    void submit(const ProgramRequest& request);

    // With a shell it keeps accepting programs until "exit", without one it
    // returns when everything has finished.
    // Returns 0 if every program ran to completion, 1 otherwise.
    int run(bool with_shell);

private:
    PhysicalMemory memory_;
    Mmu mmu_;
    Loader loader_;
    std::ofstream log_;
    Console console_;
    Scheduler scheduler_;
    int rejected_ = 0;
};

#endif
