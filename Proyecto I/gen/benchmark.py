#!/usr/bin/env python3
import os
import math
import subprocess
import sys
import tempfile
import time
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
TAMANOS = [100000000]
MEMORIA_MB = 10
PROMEDIAR = True
REPETICIONES = 10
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
    repeticiones = REPETICIONES if PROMEDIAR else 1
    with tempfile.TemporaryDirectory(prefix="benchmark_", dir=RAIZ / "gen", ignore_cleanup_errors=True) as carpeta:
        trabajo = Path(carpeta).resolve()
        fuentes_comunes = [str(p) for carpeta in ("src", "tools") for p in sorted((RAIZ / carpeta).rglob("*.c"))]
        programas = []

        for nombre in ("medir", "rectangulos"):
            fuente = RAIZ / f"{nombre}.c"
            if nombre == "medir" and not fuente.exists():
                fuente = RAIZ / "medir.c.bak"
            fuentes = ["-x", "c", str(fuente), *fuentes_comunes]
            ejecutable = trabajo / (nombre + (".exe" if os.name == "nt" else ""))
            subprocess.run(["gcc", "-O3", "-I", str(RAIZ), *fuentes, "-o", str(ejecutable), "-lm"], check=True)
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
                    tiempos = []
                    conteos = []
                    for _ in range(repeticiones):
                        with tempfile.TemporaryDirectory(prefix=nombre + "_", dir=trabajo, ignore_cleanup_errors=True) as ejecucion:
                            (Path(ejecucion) / "temp").mkdir()
                            inicio = time.perf_counter()
                            resultado = subprocess.run(
                                [str(ejecutable), str(entrada), str(MEMORIA_MB)],
                                cwd=ejecucion, stdout=subprocess.PIPE, text=True,
                            )
                            segundos = time.perf_counter() - inicio
                            if resultado.returncode:
                                continue

                            tiempos.append(segundos)
                            if nombre == "rectangulos":
                                for linea in resultado.stdout.splitlines():
                                    if linea.startswith("Rectangulos:"):
                                        conteos.append(int(linea.split(":", 1)[1]))

                    if tiempos:
                        promedio = sum(tiempos) / len(tiempos)
                        etiqueta = " promedio" if PROMEDIAR else ""
                        print(f"  {nombre}{etiqueta}: {promedio:.6f} segundos ({len(tiempos)}/{repeticiones} ejecuciones)", flush=True)
                    else:
                        print(f"  {nombre}: ERROR en todas las ejecuciones", flush=True)

                    if conteos:
                        iguales = all(conteo == conteos[0] for conteo in conteos)
                        texto = str(conteos[0]) if iguales else ", ".join(map(str, conteos))
                        print(f"    Contados:  {texto}", flush=True)
                        if esperados is None:
                            print("    Esperados: desconocidos", flush=True)
                            if not iguales:
                                print("    Resultado: DIFERENTE entre repeticiones", flush=True)
                        else:
                            correcto = all(conteo == esperados for conteo in conteos)
                            print(f"    Esperados: {esperados}", flush=True)
                            print(f"    Resultado: {'OK' if correcto else 'DIFERENTE'}", flush=True)

    if trabajo.exists():
        print(f"Temporales bloqueados en: {trabajo}", flush=True)

if __name__ == "__main__":
    main()
