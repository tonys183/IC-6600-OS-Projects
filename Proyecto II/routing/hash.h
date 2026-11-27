// Hash FNV-1a de 64 bits, mezclado con fmix64 y plegado (XOR por bloques)
// a m bits.
// id(nodo) = hash("ip:puerto"), id(clave) = hash(clave). Enunciado, seccion 3.1.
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

    // Mezcla los 64 bits en m bits para que todos influyan en el id,
    // en lugar de quedarse solo con los m bits bajos.
    uint64_t fold(uint64_t h) const {
        uint64_t r = 0;
        for (; h; h >>= m_) r ^= (h & mask_);
        return r;
    }

    // Finalizador fmix64 de MurmurHash3. FNV-1a solo, con textos que
    // difieren en el ultimo caracter ("127.0.0.1:5000", "...:5001"), deja
    // los bits altos casi iguales: los nodos de una misma maquina caian
    // todos en un tramo diminuto del anillo y un solo nodo terminaba
    // custodiando casi todas las claves. Este paso hace que cada bit de
    // entrada afecte a todos los de salida (efecto avalancha), y el reparto
    // queda uniforme, que es lo que supone el hashing consistente.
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
