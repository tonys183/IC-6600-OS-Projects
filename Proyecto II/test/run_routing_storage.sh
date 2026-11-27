#!/usr/bin/env bash
# Compila y corre las pruebas de routing/ y storage/.
#
# Uso (desde la raiz del proyecto):
#   test/run_routing_storage.sh           compilacion normal (-O2)
#   test/run_routing_storage.sh debug     con AddressSanitizer + UBSan
#   test/run_routing_storage.sh tsan      con ThreadSanitizer (carreras)
#
# No depende del Makefile principal: solo compila los .cpp de estos modulos.
set -euo pipefail
cd "$(dirname "$0")/.."

FLAGS=(-std=c++17 -Wall -Wextra -Werror -pthread)
case "${1:-}" in
    debug) FLAGS+=(-g -O0 -fsanitize=address,undefined -fno-sanitize-recover=all) ;;
    tsan)  FLAGS+=(-g -O1 -fsanitize=thread) ;;
    *)     FLAGS+=(-O2) ;;
esac

OUT=build/tests
mkdir -p "$OUT"

g++ "${FLAGS[@]}" test/routing/test_routing.cpp routing/*.cpp -o "$OUT/test_routing"
g++ "${FLAGS[@]}" test/routing/test_router.cpp routing/*.cpp -o "$OUT/test_router"
g++ "${FLAGS[@]}" test/storage/test_storage.cpp storage/*.cpp -o "$OUT/test_storage"

status=0
for t in test_routing test_router test_storage; do
    echo "== $t"
    "$OUT/$t" || status=1
done
exit $status
