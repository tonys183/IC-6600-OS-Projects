#include "chordNode.h"
#include <algorithm>

using namespace std;
using dht::Payload;
using Type = MessageType;

ChordNode::ChordNode(Node self, Hash hash, unique_ptr<KeyValueStore> store, Settings settings)
    : self_(move(self)), hash_(hash), store_(move(store)), settings_(settings),
      table_(RingMath(hash.bits()), self_, max(4, settings.k + 1)), ring_(self_),
      rpc_(self_, settings.rpcTimeout, settings.rpcRetries),
      router_(RingMath(hash.bits()), table_, rpc_),
      replication_(hash, *store_, table_, router_, rpc_, settings.k),
      bouncer_(ring_, {
          [this](const string& ip, uint16_t port, uint64_t id) -> optional<Node> {
              Node contact(hash_.nodeId(ip, port), ip, port);
              auto reply = rpc_.call(contact, Type::JOIN, to_string(hash_.bits()) + " " + to_string(settings_.k), Type::ACK);
              if (!reply) return nullopt;
              return router_.findSuccessorFrom(contact, id, {{}, true}).node;
          },
          [this](const Node& target, const Node&) { return notify(target); }}),
      stabilizer_(ring_, {
          [this](const Node& target) { return predecessor(target); },
          [this](const Node& target, const Node&) { return notify(target); }}),
      fixer_(ring_, hash.bits(), {
          [this](uint64_t id) { return router_.findSuccessor(id, {{}, true}).node; },
          [this](int i, const Node& node) { table_.setFinger(i, node); }}),
      supervisor_(ring_, settings.failureThreshold, rpc_, {[this] { return knownNodes(); }}) {
    registerHandlers();
}

ChordNode::~ChordNode() { stop(); }

void ChordNode::registerHandlers() {
    auto bindHandler = [this](Type request, Type response, auto handler) {
        dispatcher_.registerHandler(request, [this, response, handler](const Message& message) {
            Payload input(message.payload), output;
            handler(message, input, output);
            return Message(message.messageId, self_, response, output.data());
        });
    };
    bindHandler(Type::PING, Type::PONG, [](const Message&, Payload&, Payload&) {});
    bindHandler(Type::JOIN, Type::ACK, [this](const Message&, Payload& in, Payload&) {
        if (in.read<int>() != hash_.bits() || in.read<int>() != settings_.k)
            throw runtime_error("Incompatible ring settings");
    });
    bindHandler(Type::FIND_SUCCESSOR, Type::SUCCESSOR_REPLY, [this](const Message&, Payload& in, Payload& out) {
        auto id = in.read<uint64_t>();
        vector<uint64_t> excluded;
        while (in.more()) excluded.push_back(in.read<uint64_t>());
        auto step = router_.localStep(id, excluded);
        out.write(step.done);
        out.write(step.node);
    });
    bindHandler(Type::GET_PREDECESSOR, Type::PREDECESSOR_REPLY, [this](const Message&, Payload&, Payload& out) {
        auto pred = ring_.snapshot().predecessor;
        out.write(pred.has_value());
        if (pred) out.write(*pred);
        for (const auto& node : table_.successors()) out.write(node);
    });
    bindHandler(Type::NOTIFY, Type::ACK, [this](const Message& msg, Payload&, Payload&) {
        auto pred = ring_.snapshot().predecessor;
        if ((msg.sender.id == self_.id && msg.sender != self_) ||
            (pred && pred->id == msg.sender.id && *pred != msg.sender))
            throw runtime_error("ID conflict");
        stabilizer_.notify(msg.sender);
    });
    bindHandler(Type::PUT, Type::ACK, [this](const Message&, Payload& in, Payload& out) {
        shared_lock<shared_mutex> writing(writes_);
        if (state() != NodeStatus::ACTIVE) throw runtime_error("Node is leaving");
        auto key = in.string();
        auto result = replication_.handlePut(key, in.string());
        out.write(result.version);
        for (const auto& node : result.replicas) out.write(node);
    });
    bindHandler(Type::GET, Type::VALUE, [this](const Message&, Payload& in, Payload& out) {
        auto result = replication_.handleGet(in.string());
        out.write(result.found);
        out.write(result.value);
        out.write(result.version);
    });
    bindHandler(Type::REPLICATE, Type::ACK, [this](const Message&, Payload& in, Payload&) {
        vector<KeyValueStore::Item> items;
        while (in.more()) items.push_back(in.item());
        replication_.handleReplicate(items);
        lock_guard<mutex> lock(receiptMutex_);
        for (const auto& item : items) receipts_[item.key] = chrono::steady_clock::now();
    });
    bindHandler(Type::TRANSFER, Type::ACK, [this](const Message&, Payload& in, Payload&) {
        vector<KeyValueStore::Item> items;
        while (in.more()) items.push_back(in.item());
        shared_lock<shared_mutex> writing(writes_);
        if (state() != NodeStatus::ACTIVE) throw runtime_error("Node is leaving");
        replication_.handleTransfer(items);
    });
    bindHandler(Type::RECONCILE, Type::ACK, [this](const Message& msg, Payload& in, Payload& out) {
        shared_lock<shared_mutex> writing(writes_);
        auto item = in.item();
        auto pred = ring_.snapshot().predecessor;
        if (state() != NodeStatus::ACTIVE || !pred || !store_->owns(item.id)) {
            out.write(false);
            return;
        }
        store_->putVersioned(item);
        auto latest = store_->getItem(item.key);
        auto targets = table_.successors();
        size_t required = static_cast<size_t>(settings_.k);
        bool secured = latest && targets.size() >= required;
        for (size_t i = 0; secured && i < required; ++i)
            secured = targets[i] != msg.sender && rpc_.replicate(targets[i], {*latest});
        out.write(secured);
    });
    bindHandler(Type::LEAVE, Type::ACK, [this](const Message& msg, Payload& in, Payload&) {
        Node next = in.node();
        optional<Node> previous;
        if (in.more()) previous = in.node();
        auto view = ring_.snapshot();
        if (view.successor == msg.sender)
            ring_.updateNeighborWithVersion(view.version, next, Neighbor::SUCCESSOR);
        if (ring_.clearPredecessor(msg.sender) && previous && *previous != self_)
            stabilizer_.notify(*previous);
        table_.removeNode(msg.sender);
        table_.setSuccessor(ring_.snapshot().successor);
    });
}

PredecessorReply ChordNode::predecessor(const Node& node) {
    auto reply = rpc_.call(node, Type::GET_PREDECESSOR, "", Type::PREDECESSOR_REPLY);
    if (!reply) return {};
    Payload data(reply->payload);
    optional<Node> pred;
    if (data.read<bool>()) pred = data.node();
    vector<Node> nodes{node};
    while (data.more()) nodes.push_back(data.node());
    if (ring_.snapshot().successor == node) table_.setSuccessors(nodes);
    return {true, pred};
}

bool ChordNode::notify(const Node& node) {
    return node == self_ || rpc_.call(node, Type::NOTIFY, "", Type::ACK).has_value();
}

vector<Node> ChordNode::knownNodes() const {
    auto nodes = table_.successors();
    for (const auto& entry : table_.snapshot())
        if (entry.node) nodes.push_back(*entry.node);
    return nodes;
}

void ChordNode::start() {
    if (state() != NodeStatus::OFFLINE) return;
    listener_.emplace(Socket::listenOn(self_.port));
    status_ = NodeStatus::ACTIVE;
    for (int i = 0; i < hash_.bits(); ++i) table_.setFinger(i, self_);
    try {
        threads_.emplace_back(&ChordNode::serve, this);
        threads_.emplace_back(&ChordNode::work, this);
        threads_.emplace_back(&ChordNode::maintain, this);
        threads_.emplace_back(&ChordNode::supervise, this);
    } catch (...) {
        stop();
        throw;
    }
}

void ChordNode::serve() {
    while (state() != NodeStatus::OFFLINE) {
        try {
            auto conn = listener_->acceptConnection(chrono::milliseconds(100));
            if (!conn) continue;
            auto request = conn->receiveMessage(settings_.rpcTimeout);
            if (request.messageType == Type::PUT || request.messageType == Type::TRANSFER ||
                request.messageType == Type::RECONCILE) {
                lock_guard<mutex> lock(queueMutex_);
                if (requests_.size() < 128) {
                    requests_.push_back({move(*conn), move(request)});
                    ready_.notify_one();
                }
            } else {
                respond(*conn, request);
            }
        } catch (const SocketError&) {}
    }
}

void ChordNode::work() {
    for (;;) {
        unique_lock<mutex> lock(queueMutex_);
        ready_.wait(lock, [this] { return state() == NodeStatus::OFFLINE || !requests_.empty(); });
        if (requests_.empty()) return;
        auto request = move(requests_.front());
        requests_.pop_front();
        lock.unlock();
        try {
            respond(request.connection, request.message);
        } catch (const SocketError&) {}
    }
}

void ChordNode::respond(Socket& connection, const Message& request) {
    Message reply(request.messageId, self_, Type::ERROR);
    auto key = make_pair(request.sender.address(), request.messageId);
    if (request.messageType == Type::PUT) {
        for (const auto& entry : recentPuts_) if (entry.first == key) {
            connection.sendMessage(entry.second, settings_.rpcTimeout);
            ++rpc_.metrics.sent;
            return;
        }
    }
    try {
        reply = dispatcher_.dispatch(request);
    } catch (const exception& e) {
        reply.payload = e.what();
    }
    if (request.messageType == Type::PUT) {
        recentPuts_.emplace_back(move(key), reply);
        if (recentPuts_.size() > 256) recentPuts_.pop_front();
    }
    connection.sendMessage(reply, settings_.rpcTimeout);
    ++rpc_.metrics.sent;
}

void ChordNode::synchronize() {
    auto view = ring_.snapshot();
    if (view.successor != table_.successor()) table_.setSuccessors({view.successor});
    table_.setPredecessor(view.predecessor);
    replication_.onPredecessorChanged(view.predecessor);
}

void ChordNode::reconcile() {
    const auto now = chrono::steady_clock::now();
    const auto refresh = settings_.stabilizeInterval * 15;
    size_t checked = 0;
    for (const auto& item : store_->items(KeyValueStore::Role::REPLICA)) {
        {
            lock_guard<mutex> lock(receiptMutex_);
            auto& seen = receipts_[item.key];
            if (now - seen < refresh) continue;
            seen = now;
        }
        auto owner = router_.findSuccessor(item.id, {{}, true}).node;
        if (owner && *owner != self_) {
            Payload data;
            data.write(item);
            auto reply = rpc_.call(*owner, Type::RECONCILE, data.data(), Type::ACK);
            if (reply && Payload(reply->payload).read<bool>() && store_->eraseReplica(item)) {
                lock_guard<mutex> lock(receiptMutex_);
                receipts_.erase(item.key);
            }
        }
        if (++checked == 16) break;
    }
}

void ChordNode::checkNeighbors() {
    auto before = ring_.snapshot();
    auto result = supervisor_.checkNeighbor(Neighbor::SUCCESSOR);
    if (result == SupervisorResult::SUCCESSOR_REPLACED || result == SupervisorResult::NO_LIVE_SUCCESSOR) {
        if (find(recoveryContacts_.begin(), recoveryContacts_.end(), before.successor) == recoveryContacts_.end()) {
            if (recoveryContacts_.size() >= table_.successorListCapacity()) recoveryContacts_.erase(recoveryContacts_.begin());
            recoveryContacts_.push_back(before.successor);
        }
        table_.removeNode(before.successor);
        if (result == SupervisorResult::NO_LIVE_SUCCESSOR)
            ring_.updateNeighborWithVersion(before.version, self_, Neighbor::SUCCESSOR);
    }
    supervisor_.checkNeighbor(Neighbor::PREDECESSOR);
    for (auto it = recoveryContacts_.begin(); it != recoveryContacts_.end();) {
        if (!rpc_.ping(*it)) { ++it; continue; }
        auto recovered = router_.findSuccessorFrom(*it, table_.start(0), {{}, true});
        auto view = ring_.snapshot();
        RingMath math(hash_.bits());
        if (recovered.node && *recovered.node != self_ &&
            (view.successor == self_ || math.isStrictlyBetween(recovered.node->id, self_.id, view.successor.id)))
            ring_.updateNeighborWithVersion(view.version, *recovered.node, Neighbor::SUCCESSOR);
        notify(*it);
        it = recoveryContacts_.erase(it);
    }
}

void ChordNode::supervise() {
    unique_lock<mutex> timerLock(timerMutex_);
    while (state() != NodeStatus::OFFLINE) {
        if (timer_.wait_for(timerLock, settings_.pingInterval,
                            [this] { return state() == NodeStatus::OFFLINE; })) break;
        lock_guard<mutex> lock(maintenanceMutex_);
        if (state() == NodeStatus::ACTIVE) checkNeighbors();
    }
}

void ChordNode::maintain() {
    using Clock = chrono::steady_clock;
    auto stabilizeAt = Clock::now(), fixAt = stabilizeAt;
    while (state() != NodeStatus::OFFLINE) {
        {
            lock_guard<mutex> lock(maintenanceMutex_);
            if (state() == NodeStatus::ACTIVE) {
                auto now = Clock::now();
                if (now >= stabilizeAt) {
                    stabilizer_.stabilize();
                    synchronize();
                    replication_.maintain();
                    reconcile();
                    stabilizeAt = now + settings_.stabilizeInterval;
                }
                if (now >= fixAt) {
                    fixer_.fixFinger();
                    fixAt = now + settings_.fixFingersInterval;
                }
            }
        }
        this_thread::sleep_for(chrono::milliseconds(20));
    }
}

JoinResult ChordNode::join(const string& ip, uint16_t port) {
    lock_guard<mutex> lock(maintenanceMutex_);
    Node bootstrap(hash_.nodeId(ip, port), ip, port);
    if (bootstrap == self_ || bootstrap.id == self_.id) return JoinResult::ID_CONFLICT;
    auto result = bouncer_.join(ip, port);
    if (result == JoinResult::JOINED) {
        table_.setSuccessor(ring_.snapshot().successor);
        for (int i = 1; i < hash_.bits(); ++i) {
            auto found = router_.findSuccessorFrom(bootstrap, table_.start(i), {{}, true});
            if (found.node) table_.setFinger(i, *found.node);
        }
        stabilizer_.stabilize();
        synchronize();
    }
    return result;
}

bool ChordNode::leave() {
    lock_guard<mutex> lock(maintenanceMutex_);
    {
        unique_lock<shared_mutex> writing(writes_);
        status_ = NodeStatus::LEAVING;
    }
    auto view = ring_.snapshot();
    if (view.successor == self_) return true;
    if (!replication_.leave()) {
        status_ = NodeStatus::ACTIVE;
        return false;
    }
    Payload data;
    data.write(view.successor);
    if (view.predecessor) data.write(*view.predecessor);
    rpc_.call(view.successor, Type::LEAVE, data.data(), Type::ACK);
    if (view.predecessor && *view.predecessor != view.successor)
        rpc_.call(*view.predecessor, Type::LEAVE, data.data(), Type::ACK);
    return true;
}

void ChordNode::stop() {
    {
        lock_guard<mutex> lock(queueMutex_);
        status_ = NodeStatus::OFFLINE;
    }
    ready_.notify_all();
    timer_.notify_all();
    for (auto& thread : threads_) if (thread.joinable()) thread.join();
    threads_.clear();
    listener_.reset();
}

PutResult ChordNode::put(const string& key, const string& value) {
    return replication_.put(key, value);
}

GetResult ChordNode::get(const string& key) {
    return replication_.get(key);
}

StatusInfo ChordNode::statusInfo() {
    auto view = ring_.snapshot();
    auto replicas = replication_.replicaInfo();
    if (replicas.primaryKeys == 0) replicas.holders.clear();
    return {self_, state(), view.successor, view.predecessor, replicas.primaryKeys,
            replicas.replicaKeys, table_.validFingerCount(), replicas.holders, rpc_.metrics.sent.load()};
}
