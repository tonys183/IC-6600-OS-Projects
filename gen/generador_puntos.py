#!/usr/bin/env python3
"""Generador de archivos de puntos para el proyecto de Sistemas Operativos.

Todos los modos escriben los puntos en orden aleatorio.

Modos:
  sin_rectangulos       Garantiza 0 rectángulos.
  pocos_rectangulos     Genera exactamente --rectangles rectángulos.
  muchos_rectangulos    Genera una rejilla grande + puntos aislados; muchos rectángulos.
  negativos             Coordenadas negativas y positivas, distribución aleatoria.
  grandes               Coordenadas enteras muy grandes (cerca de int64).
  aleatorio             Puntos aleatorios.
  grandes_pocos         Muchísimos puntos y exactamente --rectangles rectángulos.
  grandes_muchos        Muchísimos puntos en una rejilla para producir muchos rectángulos.

Uso:
    python generador_puntos.py --mode sin_rectangulos --n 100000 --output sin.txt

    python generador_puntos.py \
        --mode pocos_rectangulos \
        --n 100000 \
        --rectangles 10 \
        --output pocos.txt

    python generador_puntos.py \
        --mode muchos_rectangulos \
        --n 100000 \
        --output muchos.txt

    python generador_puntos.py \
        --mode aleatorio \
        --n 100000 \
        --output aleatorio.txt
"""

import argparse
import random
import sys
from pathlib import Path


INT64_MIN = -(2**63)
INT64_MAX = 2**63 - 1


# ============================================================
# ESCRITOR DESORDENADO
# ============================================================

class UnorderedWriter:
    """
    Escribe puntos en un orden aleatorio sin tener que almacenar todos
    los puntos en memoria.

    Mantiene un buffer. Cuando se llena, cada punto nuevo reemplaza
    aleatoriamente uno de los puntos del buffer y el reemplazado se
    escribe al archivo.

    Esto mezcla puntos pertenecientes a zonas muy distintas de la
    generación, evitando que el archivo quede ordenado por X, Y,
    rectángulos, filas de rejilla, etc.
    """

    def __init__(self, file, rng, buffer_size=100_000):
        self.file = file
        self.rng = rng
        self.buffer_size = max(1, buffer_size)
        self.buffer = []

    def write_point(self, x, y):
        point = (x, y)

        # Mientras el buffer no esté lleno, simplemente guardamos.
        if len(self.buffer) < self.buffer_size:
            self.buffer.append(point)
            return

        # Escogemos una posición aleatoria del buffer.
        index = self.rng.randrange(len(self.buffer))

        # Escribimos el punto que estaba allí.
        old_x, old_y = self.buffer[index]
        self.file.write(f"{old_x} {old_y}\n")

        # Lo sustituimos por el nuevo punto.
        self.buffer[index] = point

    def close(self):
        """
        Al terminar la generación, mezcla los puntos que todavía
        permanecen en memoria y los escribe.
        """
        self.rng.shuffle(self.buffer)

        for x, y in self.buffer:
            self.file.write(f"{x} {y}\n")

        self.buffer.clear()


def write_point(f, x, y):
    f.write_point(x, y)


# ============================================================
# SIN RECTÁNGULOS
# ============================================================

def generate_no_rectangles(f, n):
    """
    Cada punto tiene un X diferente.

    Como para formar un rectángulo se necesitan al menos dos puntos
    con el mismo X, se garantizan 0 rectángulos.
    """

    for i in range(n):
        write_point(f, i, 2 * i + 1)


# ============================================================
# POCOS RECTÁNGULOS
# ============================================================

def generate_few_rectangles(f, n, rectangles):
    if rectangles < 0:
        raise ValueError("--rectangles no puede ser negativo")

    if 4 * rectangles > n:
        raise ValueError(
            "Para pocos_rectangulos se necesitan al menos "
            "4 * rectangles puntos"
        )

    # Cada rectángulo utiliza sus propios valores de X y Y.
    #
    # De esta manera no pueden aparecer rectángulos adicionales
    # combinando puntos pertenecientes a rectángulos diferentes.

    used_x = 0
    used_y = 0

    for _ in range(rectangles):
        x1 = used_x
        x2 = used_x + 1

        y1 = used_y
        y2 = used_y + 1

        used_x += 2
        used_y += 2

        write_point(f, x1, y1)
        write_point(f, x1, y2)
        write_point(f, x2, y1)
        write_point(f, x2, y2)

    # Los puntos restantes tienen X únicos y valores Y alejados
    # de los utilizados en los rectángulos.

    remaining = n - 4 * rectangles

    for i in range(remaining):
        x = used_x + i
        y = 1_000_000_000 + i

        write_point(f, x, y)


# ============================================================
# REJILLA / MUCHOS RECTÁNGULOS
# ============================================================

def generate_grid(f, n, rows=None, cols=None):
    """
    Genera una rejilla completa.

    Una rejilla de:

        rows filas
        cols columnas

    contiene:

        C(rows, 2) * C(cols, 2)

    rectángulos.
    """

    if n < 4:
        raise ValueError(
            "Para generar una rejilla se necesitan al menos 4 puntos"
        )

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

    rows = int(rows)
    cols = int(cols)

    if rows < 2 or cols < 2:
        raise ValueError(
            "La rejilla necesita al menos 2 filas y 2 columnas"
        )

    grid_points = rows * cols

    if grid_points > n:
        raise ValueError("rows * cols no puede superar n")

    # Generamos todos los puntos de la rejilla.
    #
    # Aunque aquí se generen siguiendo X/Y, UnorderedWriter se
    # encargará de que NO aparezcan así en el archivo final.

    for x in range(cols):
        for y in range(rows):
            write_point(f, x, y)

    # Puntos sobrantes.
    #
    # Cada uno posee un X diferente y se ubica fuera de la rejilla,
    # por lo que no añade rectángulos nuevos.

    extra = n - grid_points

    base_x = cols + 10
    base_y = rows + 10

    for i in range(extra):
        write_point(
            f,
            base_x + i,
            base_y + i
        )

    return rows, cols, grid_points


# ============================================================
# COORDENADAS NEGATIVAS
# ============================================================

def generate_negative(f, n, rng):
    """
    Genera coordenadas negativas, cero y positivas.
    """

    limit = max(100, n * 20)

    points = set()

    while len(points) < n:
        x = rng.randint(-limit, limit)
        y = rng.randint(-limit, limit)

        points.add((x, y))

    # Barajamos también explícitamente antes de enviarlos al writer.
    points = list(points)
    rng.shuffle(points)

    for x, y in points:
        write_point(f, x, y)


# ============================================================
# NÚMEROS MUY GRANDES
# ============================================================

def generate_large(f, n, rng):
    """
    Genera coordenadas cercanas a los límites de int64.
    """

    anchors = [
        INT64_MIN + 1,
        INT64_MIN + 2,
        -10**18,
        -10**12,
        0,
        10**12,
        10**18,
        INT64_MAX - 1,
        INT64_MAX,
    ]

    # Mezclamos los anchors para que tampoco tengan orden natural.
    anchors_x = anchors.copy()
    anchors_y = anchors.copy()

    rng.shuffle(anchors_x)
    rng.shuffle(anchors_y)

    count = 0

    for x in anchors_x:
        if count >= n:
            break

        for y in anchors_y:
            if count >= n:
                break

            write_point(f, x, y)
            count += 1

    # Restantes:
    # pares únicos cercanos a los límites de int64.

    i = 0

    while count < n:
        x = INT64_MIN + 100 + 2 * i
        y = INT64_MAX - 100 - 2 * i

        write_point(f, x, y)

        count += 1
        i += 1


# ============================================================
# ALEATORIO
# ============================================================

def generate_random(f, n, rng, low, high):
    if low > high:
        raise ValueError(
            "--low debe ser menor o igual que --high"
        )

    total_space = (high - low + 1) ** 2

    if n > total_space:
        raise ValueError(
            "El rango no contiene suficientes puntos distintos"
        )

    points = set()

    while len(points) < n:
        x = rng.randint(low, high)
        y = rng.randint(low, high)

        points.add((x, y))

    points = list(points)

    rng.shuffle(points)

    for x, y in points:
        write_point(f, x, y)


# ============================================================
# GRANDES + POCOS RECTÁNGULOS
# ============================================================

def generate_large_few(f, n, rectangles):
    generate_few_rectangles(
        f,
        n,
        rectangles
    )


# ============================================================
# GRANDES + MUCHOS RECTÁNGULOS
# ============================================================

def generate_large_many(f, n, rows=None, cols=None):
    return generate_grid(
        f,
        n,
        rows,
        cols
    )


# ============================================================
# MAIN
# ============================================================

def main():
    parser = argparse.ArgumentParser(
        description=(
            "Generador de puntos para IC-6600 Sistemas Operativos. "
            "Los puntos se escriben siempre desordenados."
        )
    )

    parser.add_argument(
        "--mode",
        required=True,
        choices=[
            "sin_rectangulos",
            "pocos_rectangulos",
            "muchos_rectangulos",
            "negativos",
            "grandes",
            "aleatorio",
            "grandes_pocos",
            "grandes_muchos",
        ],
        help="Modo de generación"
    )

    parser.add_argument(
        "--n",
        type=int,
        required=True,
        help="Cantidad de puntos"
    )

    parser.add_argument(
        "--output",
        required=True,
        help="Archivo de salida"
    )

    parser.add_argument(
        "--rectangles",
        type=int,
        default=5,
        help=(
            "Cantidad exacta de rectángulos en "
            "pocos_rectangulos/grandes_pocos"
        )
    )

    parser.add_argument(
        "--rows",
        type=int,
        default=None,
        help="Cantidad de filas para modos de rejilla"
    )

    parser.add_argument(
        "--cols",
        type=int,
        default=None,
        help="Cantidad de columnas para modos de rejilla"
    )

    parser.add_argument(
        "--low",
        type=int,
        default=-1_000_000,
        help="Límite inferior para modo aleatorio"
    )

    parser.add_argument(
        "--high",
        type=int,
        default=1_000_000,
        help="Límite superior para modo aleatorio"
    )

    parser.add_argument(
        "--seed",
        type=int,
        default=12345,
        help="Semilla del generador aleatorio"
    )

    parser.add_argument(
        "--shuffle-buffer",
        type=int,
        default=100_000,
        help=(
            "Cantidad de puntos utilizados para mezclar la salida. "
            "Valor por defecto: 100000"
        )
    )

    args = parser.parse_args()

    # --------------------------------------------------------
    # VALIDACIONES GENERALES
    # --------------------------------------------------------

    if args.n < 0:
        parser.error("--n debe ser >= 0")

    if args.shuffle_buffer <= 0:
        parser.error("--shuffle-buffer debe ser > 0")

    # Generador aleatorio reproducible.
    rng = random.Random(args.seed)

    # Archivo de salida.
    output = Path(args.output)

    output.parent.mkdir(
        parents=True,
        exist_ok=True
    )

    # --------------------------------------------------------
    # GENERACIÓN
    # --------------------------------------------------------

    with output.open(
        "w",
        encoding="utf-8",
        buffering=1024 * 1024
    ) as raw_file:

        f = UnorderedWriter(
            raw_file,
            rng,
            buffer_size=args.shuffle_buffer
        )

        if args.mode == "sin_rectangulos":

            generate_no_rectangles(
                f,
                args.n
            )

            info = "0 rectángulos garantizados"

        elif args.mode == "pocos_rectangulos":

            generate_few_rectangles(
                f,
                args.n,
                args.rectangles
            )

            info = (
                f"{args.rectangles} rectángulos exactos"
            )

        elif args.mode == "muchos_rectangulos":

            rows, cols, grid_points = generate_grid(
                f,
                args.n,
                args.rows,
                args.cols
            )

            rects = (
                rows * (rows - 1) // 2
            ) * (
                cols * (cols - 1) // 2
            )

            info = (
                f"rejilla {rows}x{cols}; "
                f"{rects} rectángulos en la rejilla"
            )

            if grid_points < args.n:
                info += (
                    f" + {args.n - grid_points} "
                    "puntos aislados"
                )

        elif args.mode == "negativos":

            generate_negative(
                f,
                args.n,
                rng
            )

            info = (
                "coordenadas negativas, cero "
                "y positivas"
            )

        elif args.mode == "grandes":

            generate_large(
                f,
                args.n,
                rng
            )

            info = (
                "coordenadas dentro del rango int64, "
                "incluyendo extremos"
            )

        elif args.mode == "aleatorio":

            generate_random(
                f,
                args.n,
                rng,
                args.low,
                args.high
            )

            info = (
                f"aleatorio uniforme en "
                f"[{args.low}, {args.high}]"
            )

        elif args.mode == "grandes_pocos":

            generate_large_few(
                f,
                args.n,
                args.rectangles
            )

            info = (
                f"{args.rectangles} rectángulos exactos "
                "+ muchos puntos sin rectángulos"
            )

        elif args.mode == "grandes_muchos":

            rows, cols, grid_points = generate_large_many(
                f,
                args.n,
                args.rows,
                args.cols
            )

            rects = (
                rows * (rows - 1) // 2
            ) * (
                cols * (cols - 1) // 2
            )

            info = (
                f"rejilla {rows}x{cols}; "
                f"{rects} rectángulos en la rejilla"
            )

            if grid_points < args.n:
                info += (
                    f" + {args.n - grid_points} "
                    "puntos aislados"
                )

        # MUY IMPORTANTE:
        # escribe todos los puntos que todavía quedan en el buffer,
        # pero primero los baraja.
        f.close()

    # --------------------------------------------------------
    # INFORMACIÓN FINAL
    # --------------------------------------------------------

    print(f"Generado: {output}")
    print(f"Puntos:   {args.n}")
    print(f"Modo:     {args.mode}")
    print(f"Detalle:  {info}")
    print(f"Seed:     {args.seed}")
    print(f"Buffer:   {args.shuffle_buffer}")
    print("Orden:    aleatorio")


# ============================================================
# EJECUCIÓN
# ============================================================

if __name__ == "__main__":
    try:
        main()

    except (OSError, ValueError) as e:
        print(
            f"Error: {e}",
            file=sys.stderr
        )

        sys.exit(1)