import csv
import os
import random
import re
import select
import socket
import struct
import subprocess
import time
from contextlib import contextmanager
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "experiments/resultados"
SEED, BITS, COUNT = 6600, 16, 500


@contextmanager
def table(name, columns):
    with (OUT / (name + ".csv")).open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(columns.split())
        yield writer.writerow


def command(p, text=None):
    if text is not None:
        p.stdin.write((text + "\n").encode())
        p.stdin.flush()
    data = bytearray()
    deadline = time.monotonic() + 40
    while not data.endswith(b"> "):
        if not select.select([p.stdout], [], [], max(0, deadline - time.monotonic()))[0]:
            raise TimeoutError(f"Console timeout: {text}")
        chunk = os.read(p.stdout.fileno(), 8192)
        if not chunk:
            raise RuntimeError(f"Node stopped during {text}")
        data.extend(chunk)
    return data[:-2].decode()


@contextmanager
def ring():
    peers = {}
    try:
        yield peers
    finally:
        for p in peers.values():
            p.kill()
        for p in peers.values():
            p.wait()
            p.stdout.close()
            p.stdin.close()


def owner(peers, start):
    return min((i for i in peers if i >= start), default=min(peers))


def invalid(peers):
    errors = 0
    for p in peers.values():
        rows = command(p, "fingers").splitlines()
        if len(rows) != BITS:
            raise ValueError("Incomplete finger table")
        for row in rows:
            _, start, target, *_ = row.split()
            errors += target != str(owner(peers, int(start)))
    return errors


def grow(peers, n, k):
    port = max((int(p.args[2]) for p in peers.values()), default=16499)
    while len(peers) < n:
        port += 1
        p = subprocess.Popen([str(ROOT / "node"), "127.0.0.1", str(port), str(k), str(BITS)],
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        try:
            command(p)
            node = int(re.search(r"Node:\s+(\d+)", command(p, "status"))[1])
            if node in peers:
                continue
            if peers:
                contact = next(iter(peers.values())).args[2]
                if command(p, f"join 127.0.0.1 {contact}").strip() != "Joined":
                    raise RuntimeError(f"Join failed at port {port}")
            peers[node] = p
        finally:
            if p not in peers.values():
                p.kill()
                p.wait()
                p.stdin.close()
                p.stdout.close()
    end = time.monotonic() + 180
    while invalid(peers):
        if time.monotonic() >= end:
            raise TimeoutError(f"Ring did not stabilize: N={n}")
        time.sleep(0.4)


def populate(peers, k):
    rng = random.Random(SEED)
    ids = sorted(peers)
    samples = []
    for i in range(COUNT):
        key = f"key-{i}-{rng.getrandbits(32)}"
        source = rng.choice(ids)
        result = command(peers[source], f"put {key} v-{key}")
        if f"Replicas: {k} " not in result:
            raise RuntimeError(result)
        primary = int(re.search(r"saved at node (\d+)", result)[1])
        samples.append((key, source, primary))
    return samples


def read(p, key):
    reply = command(p, f"get {key}")
    if reply.startswith("Error:"):
        return -1
    if reply.splitlines()[0] != "v-" + key:
        raise ValueError(f"Unexpected value for {key}")
    return int(re.search(r", (\d+) hops", reply)[1])


def plot(name, xlabel, ylabel, series):
    fig, ax = plt.subplots()
    for label, x, y in series:
        ax.plot(x, y, marker="o", label=label)
    ax.set(xlabel=xlabel, ylabel=ylabel)
    ax.legend()
    ax.grid(alpha=0.25)
    fig.tight_layout()
    fig.savefig(OUT / (name + ".svg"))
    plt.close(fig)


def hops():
    sizes, means = [8, 16, 32, 64, 128], []
    with ring() as peers, table("saltos", "N source key hops success") as record:
        for n in sizes:
            print(f"Saltos: N={n}", flush=True)
            grow(peers, n, 3)
            values = []
            for key, source, _ in populate(peers, 3):
                value = read(peers[source], key)
                record((n, source, key, value, int(value >= 0)))
                if value < 0:
                    raise RuntimeError(f"Missing {key} in stable ring")
                values.append(value)
            means.append(sum(values) / COUNT)
    plot("saltos", "Nodos", "Saltos por búsqueda",
         [("Chord", sizes, means), ("log₂(N)", sizes, [n.bit_length()-1 for n in sizes])])


def totals(peers):
    messages = copies = 0
    for p in peers.values():
        status = command(p, "status")
        messages += int(re.search(r"Messages sent: (\d+)", status)[1])
        counts = re.search(r"Keys:\s+(\d+) primaries, (\d+) replicas", status)
        copies += int(counts[1]) + int(counts[2])
    return messages, copies


def local_copy(port, node, key):
    request = f'1\n0\n127.0.0.1\n0\n10\n0\n"{key}" '.encode()
    with socket.create_connection(("127.0.0.1", port), timeout=3) as sock:
        sock.sendall(struct.pack("!I", len(request)) + request)
        with sock.makefile("rb") as stream:
            size, = struct.unpack("!I", stream.read(4))
            data = stream.read(size)
    header = data.decode().split("\n", 6)
    if len(data) != size or header[:5] != ["1", str(node), "127.0.0.1", str(port), "14"]:
        raise ValueError("Invalid local GET response")
    return header[6].startswith(f'1 "v-{key}" ')


def failures():
    times, percentages, starts, errors, availability = [], [], [], [], []
    with (table("consultas_caida", "k round elapsed_s source key success hops") as query,
          table("convergencia", "k round start_s end_s recovered total invalid_fingers stored_pairs") as sample,
          table("nodos_caidos", "k id port") as victim,
          table("replicas_finales", "k key successor_offset node correct_value") as replica,
          table("disponibilidad", "k N failed keys recovered initial_pairs final_pairs load_messages recovery_messages first_full_s") as summary):
        for k in (1, 3):
            print(f"Caída: k={k}", flush=True)
            with ring() as peers:
                grow(peers, 20, k)
                base, _ = totals(peers)
                keys = populate(peers, k)
                loaded, initial = totals(peers)
                dead = random.Random(SEED).sample(sorted(peers), 6)
                alive = sorted(set(peers) - set(dead))
                baseline, _ = totals({i: peers[i] for i in alive})
                start = time.monotonic()
                for i in dead:
                    peers[i].kill()
                for i in dead:
                    p = peers.pop(i)
                    p.wait()
                    victim((k, i, p.args[2]))
                    p.stdin.close()
                    p.stdout.close()
                first_full = None
                round_id = 0
                while True:
                    begin = time.monotonic() - start
                    stale = invalid(peers)
                    recovered = 0
                    for index, (key, _, _) in enumerate(keys):
                        source = alive[index % len(alive)]
                        distance = read(peers[source], key)
                        recovered += distance >= 0
                        query((k, round_id, time.monotonic()-start, source, key, int(distance >= 0), distance))
                    messages, copies = totals(peers)
                    end = time.monotonic() - start
                    if recovered == COUNT and first_full is None:
                        first_full = end
                    sample((k, round_id, begin, end, recovered, COUNT, stale, copies))
                    if k == 3:
                        times.append(end)
                        percentages.append(100 * recovered / COUNT)
                        starts.append(begin)
                        errors.append(stale)
                    if (round_id >= 3 and stale == 0 and copies == recovered*(k+1)) or end >= 90:
                        break
                    time.sleep(0.5)
                    round_id += 1
                complete = 0
                for key, _, original in keys:
                    index = alive.index(owner(peers, original))
                    verified = 0
                    for offset in range(k+1):
                        node = alive[(index+offset) % len(alive)]
                        found = local_copy(int(peers[node].args[2]), node, key)
                        replica((k, key, offset, node, int(found)))
                        verified += found
                    if verified not in (0, k+1):
                        raise RuntimeError(f"Incomplete replica set: {key}")
                    complete += verified == k+1
                if complete != recovered:
                    raise RuntimeError("Replica verification differs from successful reads")
                summary((k, 20, 6, COUNT, recovered, initial, copies, loaded-base, messages-baseline, first_full))
                availability.append(100 * recovered / COUNT)
    plot("convergencia", "Segundos desde la caída", "Consultas exitosas (%)", [("k = 3", times, percentages)])
    plot("dedos_invalidos", "Segundos desde la caída", "Dedos inválidos", [("k = 3", starts, errors)])
    plot("disponibilidad", "Sucesores de réplica (k)", "Claves recuperables (%)", [("Disponibilidad", [1, 3], availability)])


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    hops()
    failures()
