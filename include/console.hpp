#ifndef CONSOLE_HPP
#define CONSOLE_HPP

#include <string>

// Everything the system prints goes through here so that messages do not
// end up on the same line as the shell prompt.
class Console {
public:
    void message(const std::string& text);  // stdout
    void error(const std::string& text);    // stderr

    void showPrompt();
    // the user pressed enter, the cursor is on a new line
    void promptAnswered();
    bool promptShown() const { return prompt_shown_; }

private:
    void leavePromptLine();

    bool prompt_shown_ = false;
};

#endif
