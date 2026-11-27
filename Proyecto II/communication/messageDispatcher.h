#pragma once

#include <functional>
#include <map>
#include "../structs/message.h"

class MessageDispatcher {
public:
    using Handler = std::function<Message(const Message&)>;

    void registerHandler(MessageType type, Handler handler);
    Message dispatch(const Message& request) const;

private:
    std::map<MessageType, Handler> handlers_;
};
