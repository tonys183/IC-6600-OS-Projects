#pragma once
#include <thread>
#include <deque>
#include <condition_variable>
#include <memory>
#include "../communication/RpcClient.h"
#include "../communication/messageDispatcher.h"
#include "../communication/socket.h"
#include "../ring_maintenance/bouncer.h"
#include "../ring_maintenance/fingerFixer.h"
#include "../ring_maintenance/stabilizer.h"
#include "../ring_maintenance/supervisor.h"
#include "../storage/replicationManager.h"
#include "../structs/nodeStatus.h"
#include "config.h"

using PutResult = PutOutcome;
using GetResult = GetOutcome;

struct StatusInfo {
    Node self;
    NodeStatus state;
    Node successor;
    std::optional<Node> predecessor;
    std::size_t primaryKeys;
    std::size_t replicaKeys;
    std::size_t validFingers;
    std::vector<Node> holders;
    uint64_t messages;
};

class ChordNode {
public:
    ChordNode(Node, Hash, std::unique_ptr<KeyValueStore>, Settings = {});
    ~ChordNode();
    void start();
    void stop();
    bool leave();
    JoinResult join(const std::string&, uint16_t);
    PutResult put(const std::string&, const std::string&);
    GetResult get(const std::string&);
    StatusInfo statusInfo();
    std::vector<FingerTable::Entry> fingers() const { return table_.snapshot(); }
    const Node& self() const { return self_; }
    NodeStatus state() const { return status_.load(); }
private:
    void registerHandlers();
    void serve();
    void work();
    void respond(Socket&, const Message&);
    struct Request { Socket connection; Message message; };
    std::mutex queueMutex_;
    std::condition_variable ready_;
    std::deque<Request> requests_;
    std::deque<std::pair<std::pair<std::string,uint64_t>,Message>> recentPuts_;
    void maintain();
    void supervise();
    std::mutex timerMutex_;
    std::condition_variable timer_;
    void synchronize();
    void reconcile();
    std::mutex receiptMutex_;
    std::map<std::string, std::chrono::steady_clock::time_point> receipts_;
    std::shared_mutex writes_;
    void checkNeighbors();
    PredecessorReply predecessor(const Node&);
    bool notify(const Node&);
    std::vector<Node> knownNodes() const;
    Node self_;
    Hash hash_;
    std::unique_ptr<KeyValueStore> store_;
    Settings settings_;
    std::atomic<NodeStatus> status_{NodeStatus::OFFLINE};
    FingerTable table_;
    RingState ring_;
    dht::RpcClient rpc_;
    ChordRouter router_;
    ReplicationManager replication_;
    Bouncer bouncer_;
    Stabilizer stabilizer_;
    FingerFixer fixer_;
    Supervisor supervisor_;
    MessageDispatcher dispatcher_;
    std::optional<Socket> listener_;
    std::vector<std::thread> threads_;
    std::mutex maintenanceMutex_;
    std::vector<Node> recoveryContacts_;
};
