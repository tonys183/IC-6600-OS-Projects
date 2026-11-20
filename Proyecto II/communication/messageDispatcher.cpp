#include "messageDispatcher.h"
#include <stdexcept>
#include <utility>
void MessageDispatcher::registerHandler(MessageType type, Handler handler) {
    handlers_.insert_or_assign(type, std::move(handler));
}
Message MessageDispatcher::dispatch(const Message& request) const {
    auto it = handlers_.find(request.messageType);
    if (it == handlers_.end()) throw std::runtime_error("No handler registered for this message type");
    return it->second(request);
}
