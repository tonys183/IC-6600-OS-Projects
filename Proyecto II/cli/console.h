#pragma once
#include <functional>
#include <iosfwd>
#include <string>
#include <unordered_map>
#include "../peer/chordNode.h"

class Console {
public:

    Console(ChordNode& node, std::istream& in, std::ostream& out);
    void run();

private:
    using Handler = std::function<void(std::string& args)>;

    void registerCommands();
    void execute(std::string& line);

    void cmdPut(std::string& args);
    void cmdGet(std::string& args);
    void cmdStatus();
    void cmdHelp();

    ChordNode& node_;

    std::istream& in_;
    std::ostream& out_;

    std::unordered_map<std::string, Handler> commands_;
    bool running_ = true;
};
