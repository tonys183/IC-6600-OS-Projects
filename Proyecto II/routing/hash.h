#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>

class Hash {
public:

    explicit Hash(int m): m_(validBits(m)), mask_((uint64_t{1} << m_) - 1) {}

    int bits() const { return m_; }

    uint64_t id(const std::string& text) const {
        return fold(mix64(fnv1a64(text)));
    }

    uint64_t nodeId(const std::string& ip, uint16_t port) const {
        return id(ip + ":" + std::to_string(port));
    }

private:

    int m_;
    uint64_t mask_;

    static int validBits(int m) {
        if (m < 1 || m > 63) {
            throw std::invalid_argument("m must be in [1, 63], got " + std::to_string(m));
        }
        return m;
    }

    uint64_t fold(uint64_t h) const {
        uint64_t r = 0;
        for (; h; h >>= m_) r ^= (h & mask_);
        return r;
    }

    static uint64_t mix64(uint64_t h) {
        h ^= h >> 33;
        h *= 0xff51afd7ed558ccdULL;
        h ^= h >> 33;
        h *= 0xc4ceb9fe1a85ec53ULL;
        h ^= h >> 33;
        return h;
    }

    static uint64_t fnv1a64(const std::string& text) {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : text) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }
};
