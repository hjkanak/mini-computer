#include "shell.hpp"

#include <poll.h>
#include <unistd.h>

#include <cerrno>
#include <sstream>

Shell::Shell(Console& console) : console_(console) {}

std::vector<ProgramRequest> Shell::readCommands() {
    std::vector<ProgramRequest> requests;

    while (!closed_ && inputReady()) {
        char chunk[256];
        const ssize_t count = read(STDIN_FILENO, chunk, sizeof(chunk));
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            closed_ = true;
            break;
        }
        for (ssize_t i = 0; i < count && !closed_; ++i) {
            consume(chunk[i], requests);
        }
    }
    return requests;
}

// a zero timeout makes poll return at once, so the read below never blocks
bool Shell::inputReady() {
    pollfd descriptor{STDIN_FILENO, POLLIN, 0};
    return poll(&descriptor, 1, 0) > 0 && (descriptor.revents & (POLLIN | POLLHUP | POLLERR)) != 0;
}

void Shell::consume(char c, std::vector<ProgramRequest>& requests) {
    if (c == '\n') {
        handleLine(line_, requests);
        line_.clear();
    } else if (c != '\r') {
        line_.push_back(c);
    }
}

void Shell::handleLine(const std::string& line, std::vector<ProgramRequest>& requests) {
    console_.promptAnswered();

    std::istringstream words(line);
    std::vector<std::string> tokens;
    std::string token;
    while (words >> token) {
        tokens.push_back(token);
    }

    if (tokens.empty()) {
        return;
    }
    if (tokens.size() == 1 && tokens[0] == "exit") {
        closed_ = true;
        return;
    }
    if (tokens.size() > 2) {
        console_.error("usage: <program.txt> [data.byte] | exit");
        return;
    }
    requests.push_back({tokens[0], tokens.size() == 2 ? tokens[1] : ""});
}
