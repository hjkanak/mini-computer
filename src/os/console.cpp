#include "console.hpp"

#include <iostream>

void Console::message(const std::string& text) {
    leavePromptLine();
    std::cout << text << std::endl;
}

void Console::error(const std::string& text) {
    leavePromptLine();
    std::cerr << text << std::endl;
}

void Console::showPrompt() {
    std::cout << "$ " << std::flush;
    prompt_shown_ = true;
}

void Console::promptAnswered() { prompt_shown_ = false; }

void Console::leavePromptLine() {
    if (prompt_shown_) {
        std::cout << std::endl;
        prompt_shown_ = false;
    }
}
