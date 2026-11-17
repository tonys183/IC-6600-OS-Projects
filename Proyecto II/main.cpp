#include <exception>
#include <iostream>
#include <string>
#include "cli/console.h"
#include "peer/chordNode.h"
#include "peer/config.h"

using namespace std;

int main(int argc, char* argv[]) {
    if (argc != 3) {
        cerr << "Uso: " << argv[0] << " <ip> <puerto>\n";
        return 1;
    }

    string ip = argv[1];
    int port = 0;
    try {
        port = stoi(argv[2]);
    } catch (const exception&) {
        port = 0;
    }
    if (port < 1 || port > 65535) {
        cerr << "Invalid port: " << argv[2] << " (must be between 1 and 65535)\n";
        return 1;
    }

    try {
        Settings s;
        Config config{s};
        auto node = config.buildNode(ip, (uint16_t)(port));
        node->start();

        Console console(*node, cin, cout);
        console.run();

        // node->leave() cuando esté
        node->stop();
        cout << "Node stopped\n";
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}