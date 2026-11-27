// Aritmetica modular sobre el anillo de identificadores de m bits.
// Enunciado, secciones 3.1 a 3.3.
#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>

class RingMath {
public:

    // m en [1, 63]: con m = 64 el corrimiento 1 << m es comportamiento
    // indefinido. El enunciado exige m >= 8; eso lo valida la configuracion,
    // aqui se permite menos para poder probar con anillos pequenos.
    explicit RingMath(int m) : m_(validBits(m)), mask_((uint64_t{1} << m_) - 1) {}

    int bits() const { return m_; }
    uint64_t ringSize() const { return mask_ + 1; } // 2^m

    uint64_t add(uint64_t a, uint64_t b) const { // (a + b) mod 2^m
        return (a + b) & mask_;
    }

    // Inicio del dedo i de un nodo n: (n + 2^i) mod 2^m, i en [0, m-1].
    // Es el dedo[i+1] del enunciado, que numera de 1 a m.
    uint64_t fingerStart(uint64_t n, int i) const {
        if (i < 0 || i >= m_) {
            throw std::out_of_range("finger index " + std::to_string(i) + " out of range");
        }
        return add(n, uint64_t{1} << i);
    }

    // Pasos en sentido horario para ir de `from` a `to`.
    uint64_t distance(uint64_t from, uint64_t to) const {
        return (to - from) & mask_;
    }

    // x en ]a, b]. Con a == b el intervalo es el anillo completo:
    // un nodo solo es responsable de todas las claves.
    bool inRange(uint64_t x, uint64_t a, uint64_t b) const {
        if (a == b) return true;
        uint64_t dist = distance(a, x);
        return dist != 0 && dist <= distance(a, b);
    }

    // x en ]a, b[. Con a == b es todo el anillo menos a.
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
