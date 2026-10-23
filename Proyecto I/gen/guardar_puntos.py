#!/usr/bin/env python3

import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
TAMANOS = [1000000, 10000000]
CASOS = [
    ("sin_rectangulos", 0),
    ("pocos_rectangulos", 0),
    ("muchos_rectangulos", 0),
    ("negativos", 0),
    ("grandes", 0),
    ("aleatorio", 0),
    ("pocos_rectangulos", 25),
]


def main():
    for n in TAMANOS:
        for modo, porcentaje in CASOS:
            duplicados = n * porcentaje // 100
            pocos = min(100, (n - duplicados) // 4)
            sufijo = f"_{porcentaje}_repetidos" if porcentaje else ""
            entrada = RAIZ / "gen" / f"puntos_{modo}_{n}{sufijo}.txt"
            print(f"Generando {entrada.name}", flush=True)
            subprocess.run([
                sys.executable, str(RAIZ / "gen/generador_puntos.py"),
                "--mode", modo, "--n", str(n), "--output", str(entrada),
                "--rectangles", str(pocos),
                "--duplicates", str(duplicados), "--shuffle", "--seed", "12345",
            ], check=True, stdout=subprocess.DEVNULL)


if __name__ == "__main__":
    main()
