# Branch Predictor Simulator

A trace-driven simulator for three dynamic branch predictors, written in C++: **bimodal**, **gshare** and a **hybrid** (tournament) predictor that picks between them per branch. Each one is evaluated on 2-million-branch traces from `gcc`, `jpeg` and `perl`.

## Results

Misprediction rate (lower is better), with 4,096-entry predictor tables (`m = 12`), 10 history bits for gshare (`h = 10`) and a 4,096-entry chooser (`k = 12`):

| Trace | Bimodal | Gshare | **Hybrid** | Hybrid vs. better of the two |
|---|---|---|---|---|
| gcc | 12.47% | 15.19% | **8.72%** | **30.1%** fewer mispredictions |
| jpeg | 7.60% | 7.35% | **6.74%** | **8.3%** fewer |
| perl | 9.09% | 6.91% | **4.02%** | **41.8%** fewer |

The hybrid has **8–42% fewer mispredictions** than the better of bimodal and gshare on every trace. On `gcc` it wins even though gshare alone is worse than bimodal there (15.2% vs. 12.5%). The chooser learns, branch by branch, which predictor to trust.

Reproduce:

```bash
./sim bimodal 12 traces/gcc_trace.txt
./sim gshare  12 10 traces/gcc_trace.txt
./sim hybrid  12 12 12 10 traces/gcc_trace.txt
```

### Chooser size (hybrid, `m = 12`, `h = 10`)

| Chooser entries | gcc | jpeg | perl |
|---|---|---|---|
| 256 (`k = 8`) | 9.87% | 6.78% | 4.30% |
| 1,024 (`k = 10`) | 9.05% | 6.77% | 4.21% |
| 4,096 (`k = 12`) | 8.72% | 6.74% | 4.02% |
| 16,384 (`k = 14`) | 8.52% | 6.73% | 4.01% |

A bigger chooser helps most on `gcc`, which has many distinct branches competing for chooser entries. Past 4K entries the gains are small.

## Predictors

All three use **2-bit saturating counters** (0–1 predict not-taken, 2–3 predict taken). The PC's low 2 bits are dropped, because instructions are 4-byte aligned.

**Bimodal**: a table of `2^m` counters indexed by `PC[m+1:2]`. Counters start at 2 (weakly taken). It learns each branch's usual direction.

**Gshare**: a table of `2^m` counters indexed by `PC[m+1:2] XOR GHR[h-1:0]`, where the global history register (GHR) holds the outcomes of the last `h` branches. Mixing in global history lets it learn patterns and correlations between branches. After each branch the GHR shifts left and records the outcome. With `h = 0` it behaves exactly like bimodal.

**Hybrid**: runs a bimodal and a gshare predictor side by side, plus a chooser table of `2^k` 2-bit counters indexed by PC.
- Chooser ≥ 2 → use gshare's prediction, otherwise use bimodal's. Counters start at 1 (weakly bimodal).
- On update, the chooser moves toward whichever predictor was right, and only when exactly one of them was right.
- Both component predictors are always trained. Gshare is updated last so the chooser compares predictions made with the same history.

## Code layout

| File | Contents |
|---|---|
| `branch.h` | `Branchpredictor` interface (`predict` / `update`) and the `Bimodal`, `Gshare` and `Hybrid` classes |
| `branch.cpp` | Predictor implementations |
| `main.cpp` | Command-line parsing and validation, trace reader, simulation loop, report |
| `traces/` | `gcc`, `jpeg` and `perl` branch traces, 2,000,000 branches each |

`main.cpp` only talks to the abstract `Branchpredictor` interface, so adding a new predictor means one new class.

## Build

Requires `g++` with C++17 (Linux, WSL or MinGW).

```bash
make          # builds ./sim
make clean
```

## Usage

```bash
./sim bimodal <m> <tracefile>
./sim gshare  <m> <h> <tracefile>
./sim hybrid  <k> <m_bimodal> <m_gshare> <h> <tracefile>
```

| Parameter | Meaning |
|---|---|
| `m` | Index bits of the predictor table, which has `2^m` counters (1–28) |
| `h` | Global history bits for gshare (0 to `m` of gshare) |
| `k` | Index bits of the hybrid's chooser table (1–28) |

Example:

```bash
$ ./sim gshare 12 8 traces/gcc_trace.txt
config:             gshare  m=12 (4096 entries)  h=8
trace:              traces/gcc_trace.txt
branches:           2000000
mispredictions:     287794
misprediction rate: 14.39%
```

Arguments are checked: out-of-range values, unknown predictor types and malformed trace lines produce a clear error or warning.

### Trace format

One branch per line: hex PC and outcome (`t` taken / `n` not taken, either case). Blank lines and lines starting with `#` are skipped, and Windows line endings are handled.

```
302d28 n
305b0c t
```

## More results

### Table size

| Trace | Predictor | m=8 | m=10 | m=12 | m=14 | m=16 |
|---|---|---|---|---|---|---|
| gcc | bimodal | 22.43% | 15.67% | 12.47% | 11.37% | 11.21% |
| gcc | gshare (h=8) | 30.33% | 21.27% | 14.39% | 11.24% | 10.15% |
| jpeg | bimodal | 7.79% | 7.70% | 7.60% | 7.59% | 7.59% |
| jpeg | gshare (h=8) | 10.59% | 7.87% | 7.34% | 7.20% | 7.18% |
| perl | bimodal | 16.45% | 11.95% | 9.09% | 8.82% | 8.83% |
| perl | gshare (h=8) | 25.49% | 13.25% | 7.65% | 6.29% | 5.89% |

Bimodal levels off once every branch has its own counter. Gshare starts worse in small tables, where history XOR causes more aliasing, but keeps improving and wins at large sizes.

### History length (gshare, m = 12)

| Trace | h=0 | h=4 | h=8 | h=12 |
|---|---|---|---|---|
| gcc | 12.47% | 13.74% | 14.39% | 15.59% |
| jpeg | 7.60% | 7.48% | 7.34% | 7.36% |
| perl | 9.09% | 9.61% | 7.65% | 6.95% |

More history helps `perl`, which has correlated branches, but hurts `gcc` in a 4K table: `gcc` has many distinct branches, so spreading them over more history patterns causes more destructive aliasing.
