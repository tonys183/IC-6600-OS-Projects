#pragma once
#include <cstdint>

class RingMath {
public:

    RingMath(int m) : m_(m), mask_((uint64_t{1} << m) - 1) {}

    int bits() { return m_; }
    uint64_t ringSize() { return mask_ + 1; } // 2^m

    uint64_t add(uint64_t a, uint64_t b) { // (a + b) % 2^m
        return (a + b) & mask_;
    }

    // inicio del dedo i de un nodo n
    // (n + 2^i) % 2^m, i ∈ [0, m-1] 
    uint64_t fingerStart(uint64_t n, int i) {
        return add(n, uint64_t{1} << i);
    }

    uint64_t distance(uint64_t from, uint64_t to) {
        return (to - from) & mask_;
    }

    // faltan cálculos de predecesores y sucesores

private:
    int m_;
    uint64_t mask_;

};