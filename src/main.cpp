#include <iostream>
#include <string>
#include <vector>

#include "os.hpp"

namespace {

void printUsage() {
    std::cout << "usage: mini_computer                        start the interactive shell\n"
                 "       mini_computer <program[:data]>...    run the programs and exit\n"
                 "\n"
                 "program is a source file, data is an optional .byte file with its initial data.\n";
}

// "prog.txt" or "prog.txt:data.byte"
ProgramRequest parseArgument(const std::string& argument) {
    const size_t colon = argument.find(':');
    if (colon == std::string::npos) {
        return ProgramRequest{argument, ""};
    }
    return ProgramRequest{argument.substr(0, colon), argument.substr(colon + 1)};
}

}  // namespace

int main(int argc, char** argv) {
    const std::vector<std::string> arguments(argv + 1, argv + argc);
    if (!arguments.empty() && (arguments[0] == "-h" || arguments[0] == "--help")) {
        printUsage();
        return 0;
    }

    try {
        Os os;
        for (const std::string& argument : arguments) {
            os.submit(parseArgument(argument));
        }
        return os.run(arguments.empty());
    } catch (const std::exception& error) {
        std::cerr << "fatal: " << error.what() << '\n';
        return 2;
    }
}
