#include "textParser.h"
#include <cstddef>

using namespace std;

// Quita espacios, tabuladores y saltos de linea de ambos extremos.
string trim(string& text) {
    const char* blanks = " \t\r\n";
    size_t begin = text.find_first_not_of(blanks);
    if (begin == string::npos) return "";
    size_t end = text.find_last_not_of(blanks);
    return text.substr(begin, end - begin + 1);
}

// "put a b c" -> first = "put", resto = "a b c".
void splitFirstWord(string& text, string& first, string& rest) {
    string t = trim(text);
    size_t space = t.find_first_of(" \t");
    if (space == string::npos) {
        first = t;
        rest.clear();
        return;
    }
    first = t.substr(0, space);
    string remainder = t.substr(space);
    rest = trim(remainder);
}