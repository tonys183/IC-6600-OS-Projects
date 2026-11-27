#include "chordRouter.h"
#include <algorithm>
#include <utility>

using namespace std;

ChordRouter::ChordRouter(RingMath ring, FingerTable& table, RoutingRpc& rpc)
    : ring_(ring), table_(table), rpc_(rpc) {}

FindStep ChordRouter::localStep(uint64_t id, const vector<uint64_t>& excluded) const {
    const Node& self = table_.self();
    Node successor = table_.nearestSuccessor(excluded);
    // Con successor == self (anillo de un nodo) inRange da true: soy yo.
    if (ring_.inRange(id, self.id, successor.id)) {
        return FindStep{true, successor};
    }
    Node next = table_.closestPrecedingNode(id, excluded);
    if (next.id == self.id) {
        // Ningun nodo conocido queda antes de id: el responsable es el sucesor.
        return FindStep{true, successor};
    }
    return FindStep{false, next};
}

LookupResult ChordRouter::findSuccessor(uint64_t id, const LookupOptions& options) const {
    return lookup({table_.self()}, id, options);
}

LookupResult ChordRouter::findSuccessorFrom(const Node& start, uint64_t id,
                                            const LookupOptions& options) const {
    return lookup({start}, id, options);
}

// `path` es la pila de nodos que respondieron, empezando por el inicial.
// Siempre se le pregunta al ultimo. Si no responde, se saca de la pila, se
// excluye y se vuelve a preguntar al anterior, que sugerira otro camino.
LookupResult ChordRouter::lookup(vector<Node> path, uint64_t id,
                                 const LookupOptions& options) const {
    const Node& self = table_.self();
    LookupResult result;
    vector<uint64_t> excluded = options.exclude;
    auto exclude = [&](const Node& n) {
        result.unreachable.push_back(n);
        excluded.push_back(n.id);
    };

    for (int step = 0; step < maxSteps(); step++) {
        if (path.empty()) {
            result.error = "no node on the lookup path responded";
            return result;
        }
        const Node asker = path.back();

        optional<FindStep> answer;
        if (asker.id == self.id) {
            answer = localStep(id, excluded);
        } else {
            result.messages++;
            answer = rpc_.findSuccessorStep(asker, id, excluded);
            if (!answer) {
                exclude(asker);
                path.pop_back();
                continue;
            }
            result.hops++;
        }

        if (answer->done) {
            const Node& owner = answer->node;
            bool alreadyExcluded =
                find(excluded.begin(), excluded.end(), owner.id) != excluded.end();
            if (alreadyExcluded && owner.id != self.id) {
                // El nodo respondio con uno que ya sabemos caido: su vista
                // esta desactualizada y repetir la pregunta daria lo mismo.
                result.error = "node " + asker.address() + " answered with an excluded node";
                return result;
            }
            if (options.verify && owner.id != self.id) {
                result.messages++;
                if (!rpc_.ping(owner)) {
                    exclude(owner); // se le pregunta otra vez a `asker`
                    continue;
                }
            }
            result.ok = true;
            result.node = owner;
            return result;
        }

        const Node& next = answer->node;
        bool loops = next.id == asker.id ||
                     find(excluded.begin(), excluded.end(), next.id) != excluded.end();
        if (loops) {
            result.error = "node " + asker.address() + " suggested an invalid next hop";
            return result;
        }
        path.push_back(next);
    }
    result.error = "lookup exceeded " + to_string(maxSteps()) + " steps";
    return result;
}

LookupResult ChordRouter::joinVia(const Node& bootstrap) const {
    const Node& self = table_.self();
    LookupResult succ = findSuccessorFrom(bootstrap, self.id, LookupOptions{{}, true});
    if (!succ.ok) {
        if (succ.error.empty()) succ.error = "bootstrap did not respond";
        return succ;
    }
    if (succ.node->id == self.id && *succ.node != self) {
        succ.ok = false;
        succ.error = "id collision with node " + succ.node->address() +
                     " (increase m or change the port)";
        return succ;
    }
    if (succ.node->id != self.id) table_.setSuccessor(*succ.node);

    // Dedos: si start(i) cae antes del dedo anterior, es el mismo nodo y
    // no hace falta otra busqueda (optimizacion del paper de Chord).
    optional<Node> previous = succ.node->id == self.id ? nullopt : succ.node;
    for (int i = 1; i < ring_.bits(); i++) {
        uint64_t start = table_.start(i);
        if (previous && ring_.inRange(start, self.id, previous->id)) {
            table_.setFinger(i, *previous);
            continue;
        }
        LookupResult f = findSuccessorFrom(bootstrap, start, LookupOptions{{}, true});
        succ.messages += f.messages;
        if (!f.ok) continue; // fix_fingers lo completara despues
        table_.setFinger(i, *f.node);
        previous = f.node;
    }
    return succ;
}

bool ChordRouter::refreshFinger(int i) const {
    uint64_t start = table_.start(i); // valida el indice
    if (i == 0) return table_.finger(0).has_value();
    LookupResult r = findSuccessor(start, LookupOptions{{}, true});
    if (!r.ok) {
        table_.clearFinger(i);
        return false;
    }
    table_.setFinger(i, *r.node);
    return true;
}
