#!/usr/bin/env python3
"""Generador de puntos (x, y) para IC-6600 Sistemas Operativos.

Por defecto conserva el orden de generación y no introduce duplicados.

--shuffle              Mezcla la salida usando un buffer acotado.
--shuffle-buffer N     Tamaño del buffer (solo se usa con --shuffle).
--duplicates N         Agrega N líneas repetidas, DENTRO del total --n.

Ejemplo: --n 1000 --duplicates 100 crea 900 puntos base y 100 copias.
"""

import argparse
import random
import sys
from pathlib import Path

INT64_MIN = -(2**63)
INT64_MAX = 2**63 - 1


class PointWriter:
    """Escribe directamente, o mezcla mediante buffer si shuffle=True.

    Si hay duplicados, guarda una muestra acotada de puntos base para
    repetirlos luego, sin guardar todos los puntos en memoria.
    """

    def __init__(self, file, rng, shuffle=False, buffer_size=100_000,
                 duplicates=0, sample_size=10_000):
        self.file = file
        self.rng = rng
        self.shuffle = shuffle
        self.buffer_size = max(1, buffer_size)
        self.buffer = []
        self.duplicates = duplicates
        self.sample_size = sample_size
        self.sample = []
        self.base_count = 0

    def _emit(self, point):
        if not self.shuffle:
            self.file.write(f"{point[0]} {point[1]}\n")
            return
        if len(self.buffer) < self.buffer_size:
            self.buffer.append(point)
            return
        index = self.rng.randrange(len(self.buffer))
        old = self.buffer[index]
        self.file.write(f"{old[0]} {old[1]}\n")
        self.buffer[index] = point

    def write_point(self, x, y):
        point = (x, y)
        self.base_count += 1
        if self.duplicates:
            if len(self.sample) < self.sample_size:
                self.sample.append(point)
            else:
                index = self.rng.randrange(self.base_count)
                if index < self.sample_size:
                    self.sample[index] = point
        self._emit(point)

    def close(self):
        if self.duplicates:
            if not self.sample:
                raise ValueError("Se necesita al menos un punto base para duplicar")
            for _ in range(self.duplicates):
                self._emit(self.rng.choice(self.sample))
        if self.shuffle:
            self.rng.shuffle(self.buffer)
            for x, y in self.buffer:
                self.file.write(f"{x} {y}\n")
            self.buffer.clear()


def write_point(f, x, y):
    f.write_point(x, y)


def generate_no_rectangles(f, n):
    for i in range(n):
        write_point(f, i, 2 * i + 1)


def generate_few_rectangles(f, n, rectangles):
    if rectangles < 0:
        raise ValueError("--rectangles no puede ser negativo")
    if 4 * rectangles > n:
        raise ValueError("Para pocos_rectangulos se necesitan al menos 4 * rectangles puntos base")
    used_x = used_y = 0
    for _ in range(rectangles):
        x1, x2 = used_x, used_x + 1
        y1, y2 = used_y, used_y + 1
        used_x += 2
        used_y += 2
        write_point(f, x1, y1)
        write_point(f, x1, y2)
        write_point(f, x2, y1)
        write_point(f, x2, y2)
    for i in range(n - 4 * rectangles):
        write_point(f, used_x + i, 1_000_000_000 + i)


def generate_grid(f, n, rows=None, cols=None):
    if n < 4:
        raise ValueError("Para generar una rejilla se necesitan al menos 4 puntos base")
    if rows is None and cols is None:
        rows = max(2, int(n**0.5))
        cols = max(2, n // rows)
    elif rows is None:
        cols = int(cols)
        if cols < 2:
            raise ValueError("--cols debe ser >= 2")
        rows = max(2, n // cols)
    elif cols is None:
        rows = int(rows)
        if rows < 2:
            raise ValueError("--rows debe ser >= 2")
        cols = max(2, n // rows)
    rows, cols = int(rows), int(cols)
    if rows < 2 or cols < 2:
        raise ValueError("La rejilla necesita al menos 2 filas y 2 columnas")
    grid_points = rows * cols
    if grid_points > n:
        raise ValueError("rows * cols no puede superar los puntos base (--n menos --duplicates)")
    for x in range(cols):
        for y in range(rows):
            write_point(f, x, y)
    extra = n - grid_points
    for i in range(extra):
        write_point(f, cols + 10 + i, rows + 10 + i)
    return rows, cols, grid_points


def generate_negative(f, n, rng):
    limit = max(100, n * 20)
    for _ in range(n):
        write_point(f, rng.randint(-limit, limit), rng.randint(-limit, limit))


def generate_large(f, n, rng):
    anchors = [INT64_MIN + 1, INT64_MIN + 2, -10**18, -10**12,
               0, 10**12, 10**18, INT64_MAX - 1, INT64_MAX]
    count = 0
    for x in anchors:
        for y in anchors:
            if count >= n:
                return
            write_point(f, x, y)
            count += 1
    i = 0
    while count < n:
        x = INT64_MIN + 100 + 2 * i
        y = INT64_MAX - 100 - 2 * i
        if x > INT64_MAX or y < INT64_MIN:
            raise ValueError("Se agotó el rango int64 en el modo grandes")
        write_point(f, x, y)
        count += 1
        i += 1


def generate_random(f, n, rng, low, high):
    if low > high:
        raise ValueError("--low debe ser menor o igual que --high")
    if low < INT64_MIN or high > INT64_MAX:
        raise ValueError("--low y --high deben estar dentro de int64")
    for _ in range(n):
        write_point(f, rng.randint(low, high), rng.randint(low, high))


def main():
    parser = argparse.ArgumentParser(
        description="Generador de puntos; no mezcla la salida a menos que se use --shuffle."
    )
    parser.add_argument("--mode", required=True, choices=[
        "sin_rectangulos", "pocos_rectangulos", "muchos_rectangulos",
        "negativos", "grandes", "aleatorio", "grandes_pocos", "grandes_muchos"
    ], help="Modo de generación")
    parser.add_argument("--n", type=int, required=True, help="Total de líneas de puntos")
    parser.add_argument("--output", required=True, help="Archivo de salida")
    parser.add_argument("--rectangles", type=int, default=5,
                        help="Rectángulos exactos para pocos_rectangulos/grandes_pocos")
    parser.add_argument("--rows", type=int, default=None, help="Filas de la rejilla")
    parser.add_argument("--cols", type=int, default=None, help="Columnas de la rejilla")
    parser.add_argument("--low", type=int, default=-1_000_000)
    parser.add_argument("--high", type=int, default=1_000_000)
    parser.add_argument("--seed", type=int, default=12345)
    parser.add_argument("--shuffle", action="store_true",
                        help="Mezclar puntos de salida (desactivado por defecto)")
    parser.add_argument("--shuffle-buffer", type=int, default=100_000,
                        help="Tamaño de buffer para --shuffle (por defecto: 100000)")
    parser.add_argument("--duplicates", type=int, default=0,
                        help="Cantidad de líneas repetidas dentro del total --n")
    args = parser.parse_args()

    if args.n < 0:
        parser.error("--n debe ser >= 0")
    if args.duplicates < 0 or args.duplicates > args.n:
        parser.error("--duplicates debe estar entre 0 y --n")
    if args.duplicates and args.duplicates == args.n:
        parser.error("Debe quedar al menos un punto base para repetir")
    if args.shuffle_buffer <= 0:
        parser.error("--shuffle-buffer debe ser > 0")
    if args.n and args.n > INT64_MAX:
        parser.error("--n excede el límite int64")

    base_n = args.n - args.duplicates
    rng = random.Random(args.seed)
    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)

    with output.open("w", encoding="utf-8", buffering=1024 * 1024) as raw_file:
        f = PointWriter(raw_file, rng, shuffle=args.shuffle,
                        buffer_size=args.shuffle_buffer, duplicates=args.duplicates)
        if args.mode == "sin_rectangulos":
            generate_no_rectangles(f, base_n)
            info = "0 rectángulos"
        elif args.mode in ("pocos_rectangulos", "grandes_pocos"):
            generate_few_rectangles(f, base_n, args.rectangles)
            info = f"{args.rectangles} rectángulos exactos"
        elif args.mode in ("muchos_rectangulos", "grandes_muchos"):
            rows, cols, grid_points = generate_grid(f, base_n, args.rows, args.cols)
            rects = (rows * (rows - 1) // 2) * (cols * (cols - 1) // 2)
            info = f"rejilla {rows}x{cols}; {rects} rectángulos"
            if grid_points < base_n:
                info += f" + {base_n - grid_points} puntos aislados"
        elif args.mode == "negativos":
            generate_negative(f, base_n, rng)
            info = "coordenadas negativas, cero y positivas"
        elif args.mode == "grandes":
            generate_large(f, base_n, rng)
            info = "coordenadas en rango int64, incluyendo extremos"
        else:
            generate_random(f, base_n, rng, args.low, args.high)
            info = f"aleatorio uniforme en [{args.low}, {args.high}]"
        f.close()

    print(f"Generado:      {output}")
    print(f"Puntos totales:{args.n:>12}")
    print(f"Puntos base:  {base_n}")
    print(f"Repeticiones: {args.duplicates}")
    print(f"Modo:         {args.mode}")
    print(f"Detalle:      {info}")
    print(f"Seed:         {args.seed}")
    print(f"Shuffle:      {'sí' if args.shuffle else 'no'}")
    if args.shuffle:
        print(f"Buffer:       {args.shuffle_buffer}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as e:
        print(f"Error: {e}", file=sys.stderr)
        sys.exit(1)
