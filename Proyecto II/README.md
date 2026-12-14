# Distributed Hash Table (DHT): Chord and its extension to Kademlia

**Third Programming Project · TEC · School of Computing**

Eddy Ramírez  
Principles of Operating Systems  
Second Semester 2026

[Original specification in PDF](Especificaci%C3%B3n.pdf)

## 1 Motivation

This project introduces students to the problems that arise when a system's state no longer fits in one process or on one computer. Unlike in the traditional client–server model, no single node knows the answer. Each node knows only a fraction of the system, yet the system as a whole must answer correctly and repair itself. In particular, the project addresses the following problems:

- Distributed routing and lookup in `O(log N)` hops.
- Consistent *hashing* and distribution of keys among nodes.
- No coordinator: equal nodes and partial state.
- Self-repair when nodes join, leave, or fail.
- Data replication and availability.
- Communication protocols over TCP *sockets*.
- Measurement of distributed systems: metrics, bounds, and experiments.

## 2 Learning Objectives

### 2.1 Course objective(s) supported by the project

1. Provide a solid understanding of the basic theory and practice of operating systems (main objective).
2. Evaluate modern operating system implementations.
3. Provide criteria for evaluating different solutions to operating systems problems.
4. Use the criteria learned to find the best solutions to similar programming problems.

### 2.2 Project learning outcomes

By the end of the project, students must be able to:

- Explain why a DHT provides `O(log N)` lookup without a central index.
- Implement a consistent *hashing* ring with a successor, a predecessor, and a finger table.
- Design the message protocol needed to join the network, stabilize it, and handle queries.
- Maintain key availability through replication on the `k` successors.
- Use their own data to justify the system's behavior during a large-scale node failure.

## 3 Project specification

The project consists of building a **P2P network of equal nodes** that maintains a distributed key space and allows values to be stored and retrieved by key without any central server. Each student will implement the *Chord* protocol and may extend it to *Kademlia* to compare the two approaches.

> **Golden rule of the design**
>
> No node can have a complete view of the network or act as an authority. Every node must be able to answer a query, accept a new member, and disappear without warning, and the network must continue to work.

> **Central idea**
>
> A key's identifier determines, through modular arithmetic, which node is responsible for it. Routing therefore means using the entries in the finger table to get closer to the responsible node without asking anyone for a list of nodes.

### 3.1 System model

- Run `N` independent processes (`./nodo`), preferably one per container. They are all identical and have no separate server or client roles.
- The identifier space is an `m`-bit ring, with `m >= 8` and `N` up to `2^m`. A node identifier is computed as `id = hash(IP:port)`, and a key identifier as `hash(key)`.
- Communication uses TCP *sockets* with a custom, documented message protocol (Section 3.6).
- All user interaction takes place through the console. The network requires no configuration files, and a node that starts alone becomes the first member of a new ring.

> **Constraints**
>
> - A coordinator node, a *tracker*, and a global node table shared among processes are all prohibited.
> - Existing DHT libraries are prohibited. The ring, finger table, and protocol must be built from scratch.
> - The system must run on standard Linux without unusual dependencies and support at least `N = 16` simultaneous nodes on one machine.
> - Every design decision must be recorded in the documentation with its rationale.

### 3.2 The identifier ring

Identifiers are ordered in a circle modulo `2^m`. For a node `n`, the following are defined:

- **successor** = `succ(n)`: the first node encountered when moving clockwise from `n`.
- **predecessor** = `pred(n)`: the last node before `n`.
- **node responsible for a key** `k`: `succ(k)`, the active node whose identifier is the first greater than or equal to `k` (using modular arithmetic).

This assignment is the property of consistent *hashing*. When a node joins or leaves, only keys in the adjacent segment move, and the rest of the space stays in place.

![Identifier ring with nodes 0, 1, 3, 5, 8, 10, 12, and 14, the four fingers of node 0, and key k=11.](docs/anillo-chord.png)

**Figure 1:** Node 0 with its four fingers, and key 11 stored on its successor, node 12.

Figure 1 shows the full idea. Node 0 does not know every node, but its four fingers cover the ring at distances of 1, 2, 4, and 8, so any destination is one hop away from a finger.

### 3.3 Finger table

Each node maintains a table of `m` entries. Each successive entry `k` points to a more distant node:

```text
finger[k] = succ((n + 2^(k-1)) mod 2^m), for k = 1, ..., m
```

A lookup for key `x` proceeds as follows. If `x` falls between `n` and `succ(n)`, `succ(n)` is responsible for it. Otherwise, the query is forwarded to the most distant finger that does not go past `x`, and the process repeats. Each hop cuts the remaining distance at least in half, giving the `O(log N)` bound on hops.

> **Verifiable requirement**
>
> The implementation must keep the finger table complete and up to date through periodic correction (`fix_fingers`). Computing the table once at startup leaves it frozen, degrades lookup to `O(N)`, and will be graded accordingly.

### 3.4 Joining, leaving, and stabilization

A new node `n` joins through a known existing node `n'`:

1. `n` asks `n'` to resolve `succ(n)` and sets that node as its successor.
2. `n` initializes its finger table using `n'` and notifies its successor of its arrival.
3. A periodic stabilization thread runs `stabilize`. It asks its successor for that node's predecessor, adopts a better candidate if there is one, and then announces its presence.
4. A backup thread uses `ping` to check that the successor is still alive. If it does not respond, the thread adopts the next live node in the table as its successor and stabilizes again.
5. A graceful departure (`leave`) first transfers the keys the node is responsible for to its successor.

Correctness cannot depend on messages arriving simultaneously or in a particular order. The system must also converge when two nodes join at the same time, when a node fails during stabilization, and when the ring becomes temporarily partitioned.

### 3.5 Storage and replication

The `put(key, value)` operation locates the responsible node and stores the pair on it. `get(key)` returns the value or an explicit error if the key does not exist.

Each pair is replicated on the responsible node's `k` successors (`k = 3` by default, configurable). Replication must be *active*. When a node detects that its predecessor changed, it sends its new successor the replicas that belong there. When a node dies, its successor takes over its keys. The system must report in the console how many replicas it maintains and which nodes host them.

> **What is evaluated**
>
> Storing three copies is only part of the requirement. The evaluation checks whether a query still returns a result after the originally responsible node disappears, and whether the system restores `k` replicas per key without manual intervention.

### 3.6 Message protocol

The protocol must be documented with its exact format (for example, one JSON object per line or a binary header with a length field). At a minimum, it must cover the following messages, though the team may add others:

| Message | Purpose |
| --- | --- |
| `JOIN` | request to join through another node |
| `FIND_SUCC` | resolve the successor of an identifier |
| `NOTIFY` | announce the sender's presence |
| `PING/PONG` | verify that a node is still alive |
| `PUT`, `REPLICATE` | store or replicate a key–value pair |
| `GET`, `VALUE` | retrieve the value of a key |
| `TRANSFER` | hand off keys when joining or leaving |

Each message must include the source identifier, type, and operation-specific body. Timeouts and retries must be handled without blocking the node.

### 3.7 Console interface

The node provides a minimal menu sufficient for operation and demonstration:

- `join <ip> <port>`: join an existing ring through that node.
- `put <key> <value>`: store a value.
- `get <key>`: retrieve a value, showing the node that returned it and the hops used.
- `status`: display the identifier, successor, predecessor, number of valid fingers, and number of keys the node is responsible for.
- `fingers`: print the complete finger table.
- `leave`: leave the ring and hand off the keys.

### 3.8 Metrics and experiments

The project is also evaluated on what the team can demonstrate with data. At least three experiments are required, along with their graphs:

- **Hops per lookup versus the bound.** For `N = 8, 16, 32, 64` or `128`, measure the average hop count for at least 500 random-key lookups and compare it with `log2(N)`. The expected curve has a slope close to the theoretical one.
- **Convergence after large-scale failure.** Take down 30 % of the nodes simultaneously and record the fraction of successful lookups and the number of invalid finger table entries over time. Report the time needed to return to a 100 % success rate.
- **Availability with replication.** Repeat the same scenario with `k = 1` and `k = 3` and compare the fraction of recoverable keys. Discuss the cost in storage and messages.

The raw data must be submitted alongside the graphs so that any result can be reproduced.

### 3.9 Extension: Kademlia with an XOR metric

As additional work, the team may implement a second DHT based on Kademlia and compare it with Chord:

- Distance defined as `d(x, y) = x XOR y`, ordered by common prefix: the table is organized into `m` *k-buckets* of up to `k` contacts.
- Iterative lookup with `alpha` parallel queries in place of recursive routing.
- Required comparison: hops per lookup, total messages, fault tolerance, and ease of implementation.

> **About the extension**
>
> All preceding requirements still apply to the extension. The comparison can only be presented if the Chord ring works. It is graded as extra credit according to Section 5.

## 4 Submission milestones

Progress is reviewed in scheduled meetings. Each milestone must be demonstrable on screen, with a description alone insufficient.

| Milestone | Content | Weeks |
| --- | --- | --- |
| H1 | Single-node ring: local `put/get` | 1–2 |
| H2 | `join` with `N >= 8` nodes and correct `status` | 2–3 |
| H3 | `lookup` with a finger table and periodic correction | 3–4 |
| H4 | Replication on `k` successors and graceful `leave` | 4–5 |
| H5 | 30 % failure, self-repair, and graphs | 5–6 |

## 5 Grading rubric

The project has two rubrics: the program grade (`np`) and the documentation grade (`nd`). The final grade is the geometric mean of the two:

```text
N = sqrt(np * nd)
```

| Expected deliverable | Percentage |
| --- | ---: |
| Protocol and console | 10 % |
| Ring and consistent *hashing* | 10 % |
| Finger table and `lookup` | 25 % |
| `join` and stabilization | 20 % |
| `put/get` with replication on `k` successors | 15 % |
| Fault tolerance and self-repair | 15 % |
| Metrics and experiments | 5 % |
| **TOTAL** | **100 %** |

The Kademlia extension awards up to 10 additional percentage points toward `np`, capped at 100 %.

The documentation rubric requires the documentation to be written in LaTeX. Failure to meet this requirement will result in a grade of zero.

| Expected deliverable | Percentage |
| --- | ---: |
| Cover page | 5 % |
| Introduction | 5 % |
| Theoretical framework | 15 % |
| Description of the solution | 40 % |
| Conclusions | 15 % |
| Description of the experience | 15 % |
| Lessons learned (personal) | 5 % |
| **TOTAL** | **100 %** |

## 6 Time estimate

- The project may be completed in groups of at most 3 people.
- Due date: **November 24, 2026**, with scheduled review meetings.
- The estimated workload is six weeks. Milestone H3 must be working by the end of the fourth week.
- All team members must be able to explain every module of the project.

## 7 General information

- Submission format: email the PDF and code to `edramirez@itcr.ac.cr`.
- Review appointments will be assigned, but the program must run on the instructor's computer (standard Linux). Part of the review may take place with students sharing their screens.
- Subject line format: `IC-6600 Proyecto 3 [Nombres de los integrantes]`.
- The code must compile and run using a documented procedure. A project that fails to start on the instructor's computer will be graded according to the progress demonstrated under the rubric.
- Penalties: missing the agreed submission date and time results in failing the course.

## References

- I. Stoica, R. Morris, D. Karger, M. F. Kaashoek, and H. Balakrishnan. *Chord: A Scalable Peer-to-peer Lookup Service for Internet Applications*. SIGCOMM, 2001.
- P. Maymounkov and D. Mazières. *Kademlia: A Peer-to-peer Information System Based on the XOR Metric*. IPTPS, 2002.
- D. Karger, E. Lehman, T. Leighton, M. Levine, D. Lewin, and R. Panigrahy. *Consistent Hashing and Random Trees*. STOC, 1997.
