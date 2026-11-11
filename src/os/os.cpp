#include "os.hpp"

#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>

#include "config.hpp"
#include "shell.hpp"

Os::Os()
    : memory_(PHYSICAL_MEMORY_SIZE),
      mmu_(memory_),
      loader_(mmu_),
      log_(LOG_FILE, std::ios::app),
      scheduler_(mmu_, loader_, console_, log_) {
    if (!log_) {
        throw std::runtime_error(std::string("cannot open the log file '") + LOG_FILE + "'");
    }
}

void Os::submit(const ProgramRequest& request) {
    try {
        scheduler_.submit(loader_.prepare(request));
    } catch (const std::exception& error) {
        console_.error("[os] cannot start " + request.program_path + ": " + error.what());
        ++rejected_;
    }
}

int Os::run(bool with_shell) {
    std::unique_ptr<Shell> shell;
    if (with_shell) {
        shell = std::make_unique<Shell>(console_);
        console_.showPrompt();
    }

    bool shell_closed_reported = false;
    while (true) {
        if (scheduler_.hasWork()) {
            scheduler_.runRound();
        } else {
            std::this_thread::sleep_for(std::chrono::microseconds(IDLE_SLEEP_US));
        }

        if (shell) {
            for (const ProgramRequest& request : shell->readCommands()) {
                submit(request);
            }
            if (shell->isClosed() && !shell_closed_reported) {
                shell_closed_reported = true;
                console_.message("[os] shell closed, waiting for the running programs");
            } else if (!shell->isClosed() && !console_.promptShown()) {
                console_.showPrompt();
            }
        }

        const bool shell_open = shell && !shell->isClosed();
        if (!shell_open && !scheduler_.hasWork()) {
            break;
        }
    }

    return rejected_ + scheduler_.failedCount() == 0 ? 0 : 1;
}
