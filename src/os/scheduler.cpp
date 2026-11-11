#include "scheduler.hpp"

#include <algorithm>
#include <chrono>
#include <thread>

#include "config.hpp"

Scheduler::Scheduler(Mmu& mmu, Loader& loader, Console& console, std::ostream& log)
    : mmu_(mmu), loader_(loader), console_(console) {
    processors_.reserve(NUM_PROCESSORS);
    for (int id = 0; id < NUM_PROCESSORS; ++id) {
        processors_.emplace_back(id, mmu_, log);
    }
}

int Scheduler::submit(ProgramImage image) {
    const int pid = next_pid_++;
    processes_.emplace(pid, Process{pid, std::move(image), -1});
    waiting_.push_back(pid);

    startWaiting();

    const auto process = processes_.find(pid);
    if (process != processes_.end() && process->second.processor_id < 0) {
        console_.message("[os] " + describe(process->second) + " is waiting for a free processor or memory");
    }
    return pid;
}

void Scheduler::runRound() {
    const std::vector<int> turn(ready_.begin(), ready_.end());

    for (int pid : turn) {
        Process& process = processes_.at(pid);
        Processor& cpu = processors_[process.processor_id];

        try {
            cpu.run(TIME_SLICE);
        } catch (const std::exception& error) {
            console_.error("[os] " + describe(process) + " stopped: " + error.what());
            ++failed_;
            retire(pid, false);
            continue;
        }

        std::this_thread::sleep_for(std::chrono::microseconds(SLICE_SLEEP_US));

        if (cpu.halted()) {
            retire(pid, true);
        }
    }
}

// first come first served, a program that does not fit yet blocks the ones behind it
void Scheduler::startWaiting() {
    while (!waiting_.empty()) {
        const int processor_id = freeProcessor();
        if (processor_id < 0) {
            return;
        }

        const int pid = waiting_.front();
        Process& process = processes_.at(pid);

        bool installed = false;
        try {
            installed = loader_.install(pid, process.image);
        } catch (const std::exception& error) {
            reject(pid, error.what());
            continue;
        }
        if (!installed) {
            return;
        }

        waiting_.pop_front();
        process.processor_id = processor_id;
        processors_[processor_id].reset(pid);
        ready_.push_back(pid);
        console_.message("[os] " + describe(process) + " started on processor " + std::to_string(processor_id));
    }
}

int Scheduler::freeProcessor() const {
    for (const Processor& cpu : processors_) {
        if (cpu.isIdle()) {
            return cpu.id();
        }
    }
    return -1;
}

void Scheduler::reject(int pid, const std::string& reason) {
    console_.error("[os] " + describe(processes_.at(pid)) + " cannot start: " + reason);
    waiting_.erase(std::remove(waiting_.begin(), waiting_.end(), pid), waiting_.end());
    processes_.erase(pid);
    ++failed_;
}

void Scheduler::retire(int pid, bool completed) {
    const Process& process = processes_.at(pid);
    const std::string description = describe(process);

    if (completed) {
        try {
            const bool written = loader_.finish(pid, process.image);
            console_.message("[os] " + description + " finished" +
                             (written ? ", memory written to " + process.image.output_path : ""));
        } catch (const std::exception& error) {
            console_.error("[os] " + description + " finished but its output was lost: " + error.what());
            ++failed_;
        }
    } else {
        loader_.discard(pid);
    }

    processors_[process.processor_id].release();
    ready_.erase(std::remove(ready_.begin(), ready_.end(), pid), ready_.end());
    processes_.erase(pid);

    startWaiting();
}

std::string Scheduler::describe(const Process& process) const {
    return "process " + std::to_string(process.pid) + " (" + process.image.name + ")";
}
