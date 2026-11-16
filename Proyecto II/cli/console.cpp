#include "console.h"
#include <cstddef>
#include <istream>
#include <ostream>

using namespace std;

Console::Console(ChordNode& node, istream& in, ostream& out):
node_(node), in_(in), out_(out) {
    registerCommands();
}

void Console::registerCommands() {
    commands_["put"] = [this](const string& a) { cmdPut(a); };
    commands_["get"] = [this](const string& a) { cmdGet(a); };
    commands_["status"] = [this](const string&) { cmdStatus(); };
    commands_["help"] = [this](const string&) { cmdHelp(); };
    commands_["exit"] = [this](const string&) { running_ = false; };
    // agregar otros métodos después
}

void Console::run() {
    std::string line;
    while (running_) {
        out_ << "> " << std::flush;
        if (!std::getline(in_, line)) break; // Ctrl+D
        execute(line);
    }
}

