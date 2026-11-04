import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
PUNTOS = 100000000
MEMORIA_MB = 20
ENTRADA = None


def main():
    with tempfile.TemporaryDirectory(prefix="aleatorio_", dir=RAIZ / "gen") as carpeta:
        trabajo = Path(carpeta).resolve()
        fuentes = [str(RAIZ / "rectangulos.c")]
        fuentes += [str(p) for carpeta in ("src", "tools") for p in sorted((RAIZ / carpeta).rglob("*.c"))]
        ejecutable = trabajo / ("rectangulos.exe" if os.name == "nt" else "rectangulos")
        print("Compilando con medicion de etapas...", flush=True)
        subprocess.run([
            "gcc", "-O3", "-DMEDIR_ETAPAS", "-I", str(RAIZ),
            *fuentes, "-o", str(ejecutable), "-lm",
        ], check=True)

        if ENTRADA is None:
            entrada = trabajo / "puntos.txt"
            print(f"Generando aleatorio: {PUNTOS:,} puntos, seed 12345, sin repetidos agregados...", flush=True)
            subprocess.run([
                sys.executable, str(RAIZ / "gen/generador_puntos.py"),
                "--mode", "aleatorio", "--n", str(PUNTOS),
                "--output", str(entrada), "--duplicates", "0",
                "--shuffle", "--seed", "12345",
            ], check=True, stdout=subprocess.DEVNULL)
        else:
            entrada = Path(ENTRADA).expanduser()
            if not entrada.is_absolute():
                entrada = RAIZ / entrada
            entrada = entrada.resolve()

        (trabajo / "temp").mkdir()
        print(f"Entrada: {entrada}\nMemoria: {MEMORIA_MB} MB", flush=True)
        inicio = time.perf_counter()
        resultado = subprocess.run([str(ejecutable), str(entrada), str(MEMORIA_MB)], cwd=trabajo)
        print(f"Tiempo total del programa: {time.perf_counter()-inicio:.6f} segundos", flush=True)
        resultado.check_returncode()


if __name__ == "__main__":
    main()
