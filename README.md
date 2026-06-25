# ApexKV 

An ultra-fast, lightweight, in-memory Key-Value (KV) database engine built entirely from scratch in C++. This project implements local index structures, a custom memory eviction policy, and reliable crash recovery mechanisms without relying on third-party frameworks.

---

## Key Features

* **Self-Balancing Indexing:** Utilizes a strict AVL Tree implementation to ensure worst-case $O(\log n)$ read, write, and deletion complexities.
* **Deterministic Memory Capping:** Implements a Least Recently Used (LRU) cache policy to protect system RAM from exhaustion.
* **Durability & Persistence:** Features a custom Write-Ahead Log (WAL) to ensure zero data loss across system crashes or manual restarts.
* **Zero Dependencies:** Pure C++ standard library optimization emphasizing low-level memory control and pointer mechanics.

---

## Architectural Overview

ApexKV decouples its processing engine into three distinct architectural layers working together seamlessly:



1. **The Core Index Engine (AVL Tree):** Maintains all keys in a strictly sorted binary tree structure. It serves as our primary index map.
2. **The Eviction Manager (Doubly Linked List):** Tracks the temporal recency of operations. Every time an entry is mutated or read via `get()`, it is automatically promoted to the head of the list. If database storage breaches its configured capacity limit, the node at the tail is instantly purged in $O(1)$ constant time.
3. **The Persistence Layer (Append-Only Log):** Converts random write workflows into fast sequential disk additions by appending operations to an `engine.wal` ledger file.

---

## Performance & Time Complexities

| Operation | Internal Mechanism | Time Complexity | Space Complexity |
| :--- | :--- | :--- | :--- |
| `SET` (New Key) | AVL Insertion + LRU Append | $O(\log n)$ | $O(1)$ |
| `SET` (Existing) | AVL Search + LRU Pointer Update | $O(\log n)$ | $O(1)$ |
| `GET` | AVL Search + LRU Promotion | $O(\log n)$ | $O(1)$ |
| `DEL` | AVL Deletion + LRU Node Detach | $O(\log n)$ | $O(1)$ |
| **Eviction** | Tail Severance | $O(1)$ | $O(1)$ |

---

## Compilation & Execution

### Prerequisites
* GCC Compiler supporting standard **C++17** or above.

### Windows (Command Prompt)
```cmd
# 1. Compile the project
g++ -std=c++17 main.cpp -o apex_kv

# 2. Run the executable binary
apex_kv
