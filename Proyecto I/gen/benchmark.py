#!/usr/bin/env python3
"""Genera casos fijos, ejecuta ambos programas e imprime sus tiempos.
Uso: python3 gen/benchmark.py
"""

import os
import math
import subprocess
import sys
import tempfile
import time
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
TAMANOS = [10000000]
MEMORIA_MB = 10
CASOS = [
    ("sin_rectangulos", 0),
    ("pocos_rectangulos", 0),
    ("muchos_rectangulos", 0),
    ("negativos", 0),
    ("grandes", 0),
    ("aleatorio", 0),
    ("pocos_rectangulos", 25),
]


def rectangulos_esperados(modo, puntos_base, pocos):
    if modo == "sin_rectangulos":
        return 0
    if modo == "pocos_rectangulos":
        return pocos
    if modo == "muchos_rectangulos":
        filas = max(2, int(puntos_base ** 0.5))
        columnas = max(2, puntos_base // filas)
        return math.comb(filas, 2) * math.comb(columnas, 2)
    if modo == "grandes":
        completas, resto = divmod(min(puntos_base, 81), 9)
        return math.comb(completas, 2) * math.comb(9, 2) + completas * math.comb(resto, 2)
    return None


def main():
    with tempfile.TemporaryDirectory(prefix="benchmark_", dir=RAIZ / "gen",
                                     ignore_cleanup_errors=True) as carpeta:
        trabajo = Path(carpeta).resolve()
        fuentes_comunes = [str(p) for carpeta in ("src", "tools")
                           for p in sorted((RAIZ / carpeta).rglob("*.c"))]
        programas = []
        for nombre in ("medir", "rectangulos"):
            fuentes = [str(RAIZ / f"{nombre}.c"), *fuentes_comunes]
            ejecutable = trabajo / (nombre + (".exe" if os.name == "nt" else ""))
            subprocess.run(["gcc", "-O3", "-I", str(RAIZ), *fuentes,
                            "-o", str(ejecutable)], check=True)
            programas.append((nombre, ejecutable))

        for n in TAMANOS:
            for modo, porcentaje in CASOS:
                duplicados = n * porcentaje // 100
                pocos = min(100, (n - duplicados) // 4)
                esperados = rectangulos_esperados(modo, n - duplicados, pocos)
                entrada = trabajo / "puntos.txt"
                subprocess.run([
                    sys.executable, str(RAIZ / "gen/generador_puntos.py"),
                    "--mode", modo, "--n", str(n), "--output", str(entrada),
                    "--rectangles", str(pocos),
                    "--duplicates", str(duplicados), "--shuffle", "--seed", "12345",
                ], check=True, stdout=subprocess.DEVNULL)
                print(f"\n{modo} | {n:,} puntos | {porcentaje}% repetidos | {MEMORIA_MB} MB", flush=True)

                for nombre, ejecutable in programas:
                    with tempfile.TemporaryDirectory(prefix=nombre + "_", dir=trabajo,
                                                     ignore_cleanup_errors=True) as ejecucion:
                        (Path(ejecucion) / "temp").mkdir()
                        print(f"  {nombre}: ", end="", flush=True)
                        inicio = time.perf_counter()
                        resultado = subprocess.run(
                            [str(ejecutable), str(entrada), str(MEMORIA_MB)],
                            cwd=ejecucion, stdout=subprocess.PIPE, text=True,
                        )
                        segundos = time.perf_counter() - inicio
                        if resultado.returncode:
                            print(f"ERROR (salida {resultado.returncode}); se continua con los demas casos.", flush=True)
                            continue
                        print(f"{segundos:.6f} segundos", flush=True)
                        if nombre == "rectangulos":
                            for linea in resultado.stdout.splitlines():
                                if linea.startswith("Rectangulos:"):
                                    contados = int(linea.split(":", 1)[1])
                                    print(f"    Contados:  {contados}", flush=True)
                                    if esperados is None:
                                        print("    Esperados: desconocidos (caso aleatorio)", flush=True)
                                    else:
                                        print(f"    Esperados: {esperados}", flush=True)
                                        print(f"    Resultado: {'OK' if contados == esperados else 'DIFERENTE'}", flush=True)

    if trabajo.exists():
        print(f"Windows dejo temporales bloqueados en: {trabajo}", flush=True)

if __name__ == "__main__":
    main()
