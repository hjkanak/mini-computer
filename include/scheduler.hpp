#ifndef SCHEDULER_HPP
#define SCHEDULER_HPP

#include <deque>
#include <map>
#include <ostream>
#include <vector>

#include "console.hpp"
#include "cpu.hpp"
#include "loader.hpp"
#include "mmu.hpp"

// Owns the processors and the process queues. Every running process gets
// a fixed number of instructions per turn, round robin.
class Scheduler {
public:
    Scheduler(Mmu& mmu, Loader& loader, Console& console, std::ostream& log);

    // Starts the program on a free processor. If all processors are busy or
    // there is not enough memory it waits until a running program ends.
    int submit(ProgramImage image);

    // gives every running process one time slice
    void runRound();

    // true while any process is running or waiting
    bool hasWork() const { return !processes_.empty(); }
    int failedCount() const { return failed_; }

private:
    struct Process {
        int pid;
        ProgramImage image;
        int processor_id;  // -1 while waiting
    };

    void startWaiting();
    int freeProcessor() const;
    void reject(int pid, const std::string& reason);
    void retire(int pid, bool completed);
    std::string describe(const Process& process) const;

    Mmu& mmu_;
    Loader& loader_;
    Console& console_;
    std::vector<Processor> processors_;
    std::map<int, Process> processes_;
    std::deque<int> ready_;    // pids running on a processor, in turn order
    std::deque<int> waiting_;  // pids that could not start yet, oldest first
    int next_pid_ = 1;
    int failed_ = 0;
};

#endif
