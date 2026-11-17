#include "console.h"
#include "textParser.h"
#include "formatter.h"
#include <cstddef>
#include <istream>
#include <ostream>

using namespace std;

Console::Console(ChordNode& node, istream& in, ostream& out):
node_(node), in_(in), out_(out) {
    registerCommands();
}

void Console::registerCommands() {
    commands_["put"] = [this](string& a) { cmdPut(a); };
    commands_["get"] = [this](string& a) { cmdGet(a); };
    commands_["status"] = [this](string&) { cmdStatus(); };
    commands_["help"] = [this](string&) { cmdHelp(); };
    commands_["exit"] = [this](string&) { running_ = false; };
    // agregar otros métodos después
}

void Console::run() {
    string line;
    while (running_) {
        out_ << "> " << flush;
        if (!getline(in_, line)) break; // Ctrl+D
        execute(line);
    }
}

void Console::execute(string& line) {
    string name, args;
    splitFirstWord(line, name, args);
    if (name.empty()) return;

    auto it = commands_.find(name);
    if (it == commands_.end()) {
        out_ << "Unknown command: " << name << " (write help to see full list)\n";
        return;
    }
    it->second(args);
}

void Console::cmdPut(string& args) {
    string key, value;
    splitFirstWord(args, key, value);
    if (key.empty() || value.empty()) {
        out_ << "Correct use: put <key> <value>\n";
        return;
    }
    PutResult r = node_.put(key, value);
    if (!r.ok) {
        out_ << "Error: " << r.error << "\n";
        return;
    }
    out_ << "OK: '" << key << "' saved at node " << formatNode(*r.owner)
         << ", " << r.hops << " hops\n";
}

void Console::cmdGet(string& args) {
    string key, _;
    splitFirstWord(args, key, _);
    if (key.empty()) {
        out_ << "Correct use: get <key>\n";
        return;
    }
    GetResult r = node_.get(key);
    if (!r.found) {
        out_ << "Error: " << r.error << "\n";
        return;
    }
    out_ << r.value << "\n"
         << "  given by node " << formatNode(*r.givenBy)
         << ", " << r.hops << " hops\n";
}

// añadir resto de comandos

void Console::cmdStatus() {
    StatusInfo s = node_.statusInfo();
    out_ << "Node:       " << formatNode(s.self) << "\n"
         << "State:     " << toString(s.state) << "\n"
         << "Successor:    " << formatNode(s.successor) << "\n"
         << "Predecessor: " << (s.predecessor ? formatNode(*s.predecessor) : "ninguno") << "\n"
         << "Keys:     " << s.primaryKeys << " primaries, "
         << s.replicaKeys << " replicas\n";
}

void Console::cmdHelp() {
    out_ << "Commands:\n"
         << "  put <key> <value>   store a value\n"
         << "  get <key>           obtain a value\n"
         << "  status              node status\n"
         << "  help                this help\n"
         << "  exit                close console\n";
}