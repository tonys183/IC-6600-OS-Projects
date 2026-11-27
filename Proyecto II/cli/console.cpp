#include "console.h"
#include "textParser.h"
#include "formatter.h"
#include <cstddef>
#include <sstream>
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
    commands_["join"] = [this](string& args) {
        istringstream input(args);
        string ip, extra;
        int port;
        if (!(input >> ip >> port) || (input >> extra) || port < 1 || port > 65535) {
            out_ << "Correct use: join <ip> <port>\n";
            return;
        }
        switch (node_.join(ip, static_cast<uint16_t>(port))) {
            case JoinResult::JOINED: out_ << "Joined\n"; break;
            case JoinResult::ALREADY_IN_RING: out_ << "Already in ring\n"; break;
            case JoinResult::ID_CONFLICT: out_ << "ID conflict\n"; break;
            default: out_ << "Join failed\n"; break;
        }
    };
    commands_["fingers"] = [this](string&) {
        for (const auto& entry : node_.fingers())
            out_ << entry.index << " " << entry.start << " "
                 << (entry.node ? formatNode(*entry.node) : "none") << "\n";
    };
    commands_["leave"] = [this](string&) {
        if (node_.leave()) running_ = false;
        else out_ << "Transfer failed; node remains active\n";
    };
}

void Console::run() {
    string line;
    while (running_) {
        out_ << "> " << flush;
        if (!getline(in_, line)) break;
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
    out_ << "Replicas: " << r.replicas.size();
    for (const auto& node : r.replicas) out_ << " " << formatNode(node);
    out_ << "\n";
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

void Console::cmdStatus() {
    StatusInfo s = node_.statusInfo();
    out_ << "Node:       " << formatNode(s.self) << "\n"
         << "State:     " << toString(s.state) << "\n"
         << "Successor:    " << formatNode(s.successor) << "\n"
         << "Predecessor: " << (s.predecessor ? formatNode(*s.predecessor) : "ninguno") << "\n"
         << "Keys:     " << s.primaryKeys << " primaries, "
         << s.replicaKeys << " replicas\n"
         << "Valid fingers: " << s.validFingers << "\n"
         << "Messages sent: " << s.messages << "\n"
         << "Replica holders:";
    for (const auto& node : s.holders) out_ << " " << formatNode(node);
    out_ << "\n";
}

void Console::cmdHelp() {
    out_ << "Commands:\n"
         << "  put <key> <value>   store a value\n"
         << "  get <key>           obtain a value\n"
         << "  join <ip> <port>    join an existing ring\n"
         << "  fingers             show routing table\n"
         << "  leave               transfer keys and leave\n"
         << "  status              node status\n"
         << "  help                this help\n"
         << "  exit                close console\n";
}
