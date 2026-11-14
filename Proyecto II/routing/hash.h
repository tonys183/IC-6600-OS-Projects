// hash FNV-1a truncado a los m bits

#pragma once
#include <cstdint>
#include <string>

class Hash {
public:

    Hash(int m): m_(m), mask_((uint64_t{1} << m) - 1) {}

    uint64_t id(const std::string& text) {
        return fold(fnv1a64(text));
    }

    uint64_t nodeId(std::string& ip, uint16_t port) {
        return id(ip + ":" + std::to_string(port));
    }

private:

    int m_;
    uint64_t mask_;

    uint64_t fold(uint64_t h) const {
        uint64_t r = 0;
        for (; h; h >>= m_) r ^= (h & mask_);
        return r;
    }

    uint64_t fnv1a64(const std::string& text) {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : text) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }
};