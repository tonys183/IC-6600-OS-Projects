#include "RpcClient.h"
#include "socket.h"

using namespace std;

namespace dht {
void Payload::write(const Node& node) {
    write(node.id);
    write(node.ip);
    write(node.port);
}

void Payload::write(const KeyValueStore::Item& item) {
    write(item.key);
    write(item.id);
    write(item.value);
    write(item.version);
}

string Payload::string() {
    std::string value;
    if (!(stream_ >> quoted(value))) throw runtime_error("Invalid string");
    return value;
}

Node Payload::node() {
    auto id = read<uint64_t>();
    auto ip = string();
    return Node(id, ip, read<uint16_t>());
}

KeyValueStore::Item Payload::item() {
    return {string(), read<uint64_t>(), string(), read<uint64_t>()};
}

RpcClient::RpcClient(Node self, chrono::milliseconds timeout, int retries)
    : self_(move(self)), timeout_(timeout), retries_(retries),
      nextId_(static_cast<uint64_t>(chrono::steady_clock::now().time_since_epoch().count())) {}

optional<Message> RpcClient::call(const Node& dest, MessageType type, const std::string& data, MessageType expected) {
    Message request(nextId_++, self_, type, data);
    for (int attempt = 0; attempt <= retries_; ++attempt) {
        try {
            auto connection = Socket::connectTo(dest.ip, dest.port, timeout_);
            connection.sendMessage(request, timeout_);
            ++metrics.sent;
            auto reply = connection.receiveMessage(timeout_);
            if (reply.messageId == request.messageId && reply.sender == dest && reply.messageType == expected)
                return reply;
            return nullopt;
        } catch (const SocketError&) {}
    }
    return nullopt;
}

bool RpcClient::ping(const Node& node) {
    return call(node, MessageType::PING, "", MessageType::PONG).has_value();
}

optional<FindStep> RpcClient::findSuccessorStep(const Node& dest, uint64_t id, const vector<uint64_t>& excluded) {
    Payload data;
    data.write(id);
    for (auto skip : excluded) data.write(skip);
    auto reply = call(dest, MessageType::FIND_SUCCESSOR, data.data(), MessageType::SUCCESSOR_REPLY);
    if (!reply) return nullopt;
    Payload result(reply->payload);
    return FindStep{result.read<bool>(), result.node()};
}

optional<PutReply> RpcClient::put(const Node& dest, const std::string& key, const std::string& value) {
    Payload data;
    data.write(key);
    data.write(value);
    auto reply = call(dest, MessageType::PUT, data.data(), MessageType::ACK);
    if (!reply) return nullopt;
    Payload result(reply->payload);
    PutReply out;
    out.ok = true;
    out.version = result.read<uint64_t>();
    while (result.more()) out.replicas.push_back(result.node());
    return out;
}

optional<GetReply> RpcClient::get(const Node& dest, const std::string& key) {
    Payload data;
    data.write(key);
    auto reply = call(dest, MessageType::GET, data.data(), MessageType::VALUE);
    if (!reply) return nullopt;
    Payload result(reply->payload);
    return GetReply{result.read<bool>(), result.string(), result.read<uint64_t>()};
}

bool RpcClient::sendItems(const Node& dest, MessageType type, const vector<KeyValueStore::Item>& items) {
    std::string batch;
    for (const auto& item : items) {
        Payload data;
        data.write(item);
        auto record = data.data();
        if (!batch.empty() && batch.size() + record.size() > 900000) {
            if (!call(dest, type, batch, MessageType::ACK)) return false;
            batch.clear();
        }
        batch += record;
    }
    return batch.empty() || call(dest, type, batch, MessageType::ACK).has_value();
}

bool RpcClient::replicate(const Node& dest, const vector<KeyValueStore::Item>& items) {
    return sendItems(dest, MessageType::REPLICATE, items);
}
bool RpcClient::transfer(const Node& dest, const vector<KeyValueStore::Item>& items) {
    return sendItems(dest, MessageType::TRANSFER, items);
}
}
