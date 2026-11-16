#pragma once
#include <functional>
#include <iosfwd>
#include <string>
#include <unordered_map>
#include "../peer/chordNode.h"

// cli: command-line interface
// enunciado, sección 3.7
// pasa de texto a llamadas de chordNode

class Console {
public:

    Console(ChordNode& node, std::istream& in, std::ostream& out);
    void run();

private:
    using Handler = std::function<void(const std::string& args)>;

    void registerCommands();
    void execute(const std::string& line);

    void cmdPut(const std::string& args);
    void cmdGet(const std::string& args);
    void cmdStatus();
    void cmdHelp();

    ChordNode& node_;
    std::istream& in_;
    std::ostream& out_;
    // mapa de nombre de comando a función
    std::unordered_map<std::string, Handler> commands_;
    bool running_ = true;
};