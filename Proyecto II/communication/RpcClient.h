#pragma once
#include <chrono>
#include <iomanip>
#include <sstream>
#include "../routing/routingRpc.h"
#include "../storage/storageRpc.h"
#include "../metrics/metrics.h"
#include "../structs/message.h"

namespace dht {

class Payload {
public:
    explicit Payload(const std::string& data = "") : stream_(data) {}
    template<class T> void write(T value) { stream_ << value << ' '; }
    void write(const std::string& value) { stream_ << std::quoted(value) << ' '; }
    void write(const Node& node);
    void write(const KeyValueStore::Item& item);
    template<class T> T read() {
        T value{};
        if (!(stream_ >> value)) throw std::runtime_error("Invalid payload");
        return value;
    }
    std::string string();
    Node node();
    KeyValueStore::Item item();
    bool more() { return (stream_ >> std::ws).peek() != EOF; }
    std::string data() const { return stream_.str(); }
private:
    std::stringstream stream_;
};

class RpcClient : public RoutingRpc, public StorageRpc {
public:
    RpcClient(Node self, std::chrono::milliseconds timeout, int retries);
    std::optional<Message> call(const Node&, MessageType, const std::string&, MessageType);
    bool ping(const Node&) override;
    std::optional<FindStep> findSuccessorStep(const Node&, uint64_t, const std::vector<uint64_t>&) override;
    std::optional<PutReply> put(const Node&, const std::string&, const std::string&) override;
    std::optional<GetReply> get(const Node&, const std::string&) override;
    bool replicate(const Node&, const std::vector<KeyValueStore::Item>&) override;
    bool transfer(const Node&, const std::vector<KeyValueStore::Item>&) override;
    Metrics metrics;
private:
    bool sendItems(const Node&, MessageType, const std::vector<KeyValueStore::Item>&);
    Node self_;
    std::chrono::milliseconds timeout_;
    int retries_;
    std::atomic<uint64_t> nextId_{1};
};
}
