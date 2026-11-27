#include <arpa/inet.h>
#include <charconv>
#include <iostream>
#include "cli/console.h"
#include "peer/chordNode.h"

using namespace std;

static int number(const string& text, int low, int high) {
    int value;
    auto end = text.data() + text.size();
    auto parsed = from_chars(text.data(), end, value);
    if (parsed.ec != errc{} || parsed.ptr != end || value < low || value > high)
        throw invalid_argument("Invalid numeric argument: " + text);
    return value;
}

int main(int argc, char* argv[]) {
    if (argc < 3 || argc > 5) {
        cerr << "Usage: " << argv[0] << " <IPv4> <port> [k] [m]\n";
        return 1;
    }
    try {
        in_addr address{};
        if (inet_pton(AF_INET, argv[1], &address) != 1) throw invalid_argument("Invalid IPv4");
        auto port = number(argv[2], 1, 65535);
        Settings settings;
        if (argc >= 4) settings.k = number(argv[3], 0, 65535);
        if (argc == 5) settings.m = number(argv[4], 8, 63);
        Config config{settings};
        auto node = config.buildNode(argv[1], static_cast<uint16_t>(port));
        node->start();
        Console console(*node, cin, cout);
        console.run();
        node->stop();
        cout << "Node stopped\n";
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
