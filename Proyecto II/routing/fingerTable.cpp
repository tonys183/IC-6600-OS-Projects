#include "fingerTable.h"
#include <algorithm>
#include <mutex>
#include <stdexcept>
#include <string>

using namespace std;

FingerTable::FingerTable(RingMath ring, Node self, size_t successorListSize)
    : ring_(ring), self_(move(self)), successorListSize_(successorListSize),
      fingers_(static_cast<size_t>(ring.bits())) {
    if (successorListSize_ == 0) {
        throw invalid_argument("successor list size must be >= 1");
    }
}

void FingerTable::checkIndex(int i) const {
    if (i < 0 || i >= ring_.bits()) {
        throw out_of_range("finger index " + to_string(i) + " out of range");
    }
}

// ----------------------------------------------------------------- dedos

uint64_t FingerTable::start(int i) const {
    return ring_.fingerStart(self_.id, i); // valida el indice
}

optional<Node> FingerTable::finger(int i) const {
    checkIndex(i);
    shared_lock<shared_mutex> lock(mutex_);
    return fingers_[i];
}

void FingerTable::setFinger(int i, const Node& node) {
    checkIndex(i);
    unique_lock<shared_mutex> lock(mutex_);
    fingers_[i] = node;
}

void FingerTable::clearFinger(int i) {
    checkIndex(i);
    unique_lock<shared_mutex> lock(mutex_);
    fingers_[i].reset();
}

size_t FingerTable::validFingerCount() const {
    shared_lock<shared_mutex> lock(mutex_);
    return static_cast<size_t>(count_if(fingers_.begin(), fingers_.end(),
                                        [](const optional<Node>& f) { return f.has_value(); }));
}

vector<FingerTable::Entry> FingerTable::snapshot() const {
    shared_lock<shared_mutex> lock(mutex_);
    vector<Entry> out;
    out.reserve(fingers_.size());
    for (int i = 0; i < ring_.bits(); i++) {
        out.push_back(Entry{i, ring_.fingerStart(self_.id, i), fingers_[i]});
    }
    return out;
}

// ------------------------------------------------------------- sucesores

void FingerTable::normalizeSuccessorsLocked(const vector<Node>& nodes) {
    vector<Node> clean;
    clean.reserve(min(nodes.size(), successorListSize_));
    for (const Node& n : nodes) {
        if (clean.size() == successorListSize_) break;
        if (n.id == self_.id) continue; // la lista de otro nodo puede incluirnos
        bool repeated = any_of(clean.begin(), clean.end(),
                               [&](const Node& c) { return c.id == n.id; });
        if (!repeated) clean.push_back(n);
    }
    successors_ = move(clean);
}

// El dedo 0 es por definicion succ(n + 1), es decir, el sucesor. Se mantiene
// alineado para que la tabla nunca contradiga a la lista.
void FingerTable::syncFirstFingerLocked() {
    if (successors_.empty()) {
        fingers_[0].reset();
    } else {
        fingers_[0] = successors_.front();
    }
}

Node FingerTable::successor() const {
    shared_lock<shared_mutex> lock(mutex_);
    return successors_.empty() ? self_ : successors_.front();
}

vector<Node> FingerTable::successors() const {
    shared_lock<shared_mutex> lock(mutex_);
    return successors_;
}

void FingerTable::setSuccessor(const Node& node) {
    unique_lock<shared_mutex> lock(mutex_);
    vector<Node> nodes;
    nodes.reserve(successors_.size() + 1);
    nodes.push_back(node);
    nodes.insert(nodes.end(), successors_.begin(), successors_.end());
    normalizeSuccessorsLocked(nodes);
    syncFirstFingerLocked();
}

void FingerTable::setSuccessors(const vector<Node>& nodes) {
    unique_lock<shared_mutex> lock(mutex_);
    normalizeSuccessorsLocked(nodes);
    syncFirstFingerLocked();
}

// ------------------------------------------------------------ predecesor

optional<Node> FingerTable::predecessor() const {
    shared_lock<shared_mutex> lock(mutex_);
    return predecessor_;
}

void FingerTable::setPredecessor(const optional<Node>& node) {
    unique_lock<shared_mutex> lock(mutex_);
    if (node && node->id == self_.id) {
        predecessor_.reset(); // ser el propio predecesor equivale a no tener
    } else {
        predecessor_ = node;
    }
}

// --------------------------------------------------------------- fallos

bool FingerTable::removeNode(const Node& node) {
    unique_lock<shared_mutex> lock(mutex_);
    bool found = false;
    for (auto& f : fingers_) {
        if (f && f->id == node.id) {
            f.reset();
            found = true;
        }
    }
    auto it = remove_if(successors_.begin(), successors_.end(),
                        [&](const Node& s) { return s.id == node.id; });
    if (it != successors_.end()) {
        successors_.erase(it, successors_.end());
        found = true;
    }
    if (predecessor_ && predecessor_->id == node.id) {
        predecessor_.reset();
        found = true;
    }
    // Si cayo el sucesor, el siguiente de la lista pasa a ser el dedo 0.
    syncFirstFingerLocked();
    return found;
}

// ------------------------------------------------------------- busqueda

static bool isExcluded(uint64_t id, const vector<uint64_t>& excluded) {
    return find(excluded.begin(), excluded.end(), id) != excluded.end();
}

Node FingerTable::nearestSuccessor(const vector<uint64_t>& excluded) const {
    shared_lock<shared_mutex> lock(mutex_);
    const Node* best = nullptr;
    uint64_t bestDistance = 0;
    auto consider = [&](const Node& candidate) {
        if (candidate.id == self_.id || isExcluded(candidate.id, excluded)) return;
        uint64_t d = ring_.distance(self_.id, candidate.id);
        if (!best || d < bestDistance) {
            best = &candidate;
            bestDistance = d;
        }
    };
    for (const auto& s : successors_) consider(s);
    for (const auto& f : fingers_) {
        if (f) consider(*f);
    }
    return best ? *best : self_;
}

Node FingerTable::closestPrecedingNode(uint64_t id, const vector<uint64_t>& excluded) const {
    shared_lock<shared_mutex> lock(mutex_);
    const Node* best = nullptr;
    uint64_t bestDistance = 0;
    auto consider = [&](const Node& candidate) {
        if (isExcluded(candidate.id, excluded)) return;
        if (!ring_.isStrictlyBetween(candidate.id, self_.id, id)) return;
        uint64_t d = ring_.distance(self_.id, candidate.id);
        if (!best || d > bestDistance) {
            best = &candidate;
            bestDistance = d;
        }
    };
    for (const auto& f : fingers_) {
        if (f) consider(*f);
    }
    for (const auto& s : successors_) consider(s);
    return best ? *best : self_;
}
