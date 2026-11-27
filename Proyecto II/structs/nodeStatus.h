#pragma once

enum class NodeStatus {
    OFFLINE,
    STARTING,
    ACTIVE,
    LEAVING
};

inline const char* toString(NodeStatus status) {
    switch (status) {
        case NodeStatus::OFFLINE:  return "OFFLINE";
        case NodeStatus::STARTING: return "STARTING";
        case NodeStatus::ACTIVE:   return "ACTIVE";
        case NodeStatus::LEAVING:  return "LEAVING";
    }
    return "UNKNOWN";
}
