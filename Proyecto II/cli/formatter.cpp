#include "formatter.h"

using namespace std;

string formatNode(const Node& node) {
    return to_string(node.id) + " (" + node.ip + ":" + to_string(node.port) + ")";
}
