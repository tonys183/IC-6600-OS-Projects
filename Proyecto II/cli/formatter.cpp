#include "formatter.h"

using namespace std;

string formatNode(Node& node) {
    return to_string(node.id) + " (" + node.ip + ":" + to_string(node.port) + ")";
}