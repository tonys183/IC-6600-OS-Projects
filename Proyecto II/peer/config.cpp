#include <stdexcept>
#include <utility>
#include "config.h"
#include "../routing/hash.h"
#include "../routing/ringMath.h"
#include "../storage/keyValueStore.h"
#include "../structs/node.h"
#include "chordNode.h"

using namespace std;

unique_ptr<ChordNode> Config::buildNode(std::string ip, uint16_t port) {
    Hash hash(settings().m);
    RingMath ring(settings().m);
    Node self(hash.nodeId(ip, port), ip, port);

    auto store = make_unique<KeyValueStore>(ring);
    return make_unique<ChordNode>(self, hash, move(store), settings());
}
