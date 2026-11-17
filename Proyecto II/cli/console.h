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
    using Handler = std::function<void(std::string& args)>;

    void registerCommands();
    void execute(std::string& line);

    void cmdPut(std::string& args);
    void cmdGet(std::string& args);
    void cmdStatus();
    void cmdHelp();

    ChordNode& node_;
    // el in y out son para evitar tener que teclear todo
    std::istream& in_;
    std::ostream& out_;
    // mapa de nombre de comando a función
    std::unordered_map<std::string, Handler> commands_;
    bool running_ = true;
};