#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>

class RingMath {
public:

    explicit RingMath(int m) : m_(validBits(m)), mask_((uint64_t{1} << m_) - 1) {}

    int bits() const { return m_; }
    uint64_t ringSize() const { return mask_ + 1; }

    uint64_t add(uint64_t a, uint64_t b) const {
        return (a + b) & mask_;
    }

    uint64_t fingerStart(uint64_t n, int i) const {
        if (i < 0 || i >= m_) {
            throw std::out_of_range("finger index " + std::to_string(i) + " out of range");
        }
        return add(n, uint64_t{1} << i);
    }

    uint64_t distance(uint64_t from, uint64_t to) const {
        return (to - from) & mask_;
    }

    bool inRange(uint64_t x, uint64_t a, uint64_t b) const {
        if (a == b) return true;
        uint64_t dist = distance(a, x);
        return dist != 0 && dist <= distance(a, b);
    }

    bool isStrictlyBetween(uint64_t x, uint64_t a, uint64_t b) const {
        if (a == b) return x != a;
        uint64_t dist = distance(a, x);
        return dist != 0 && dist < distance(a, b);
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
};
