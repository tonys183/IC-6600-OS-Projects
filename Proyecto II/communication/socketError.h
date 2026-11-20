#pragma once

// communication/socketErrors.h
// Errores de red del Socket.

#include <stdexcept>
#include <string>
#include <map>
#include <system_error>
#include "../structs/kind.h"

class SocketError : public std::runtime_error {
public:

    SocketError(Kind kind, const std::string& detail = "")
        : std::runtime_error(describe(kind, detail)), kind_(kind) {}
    
    Kind kind() { return kind_; }
    
private:
    static std::string describe(Kind kind, const std::string& detail) {
        std::string text;
        switch (kind) {
            case Kind::TIMEOUT: text = "tiempo de espera agotado"; break;
            case Kind::CLOSED:  text = "conexion cerrada";         break;
            case Kind::OTHER:   text = "error de red";             break;
        }
        return detail.empty() ? text : text + ": " + detail;
    }

    Kind kind_;
};