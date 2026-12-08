# Gauge Cycle Audit

Compare repeated up/down sweeps for **non-safety-critical bench instruments**. A gauge can report similar readings on average but diverge at the same setpoint on the way up versus down. This tool keeps those comparisons paired within each cycle and separates differences between directions from variation between repeats.

## Try the demo

Requires a C++17 compiler, no third-party libraries.

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Wpedantic src/main.cpp -o gauge-cycle-audit
./gauge-cycle-audit examples/sweeps.csv 4 5 2
```

The synthetic demo reports a pass at setpoint 0, a maximum up/down difference of 9 ticks (limit 4) and upward repeatability span of 6 ticks (limit 5) at setpoint 500, and a missing downward sweep at 1000. The demo intentionally exits 1. Run `sh tests/run.sh` to test the CLI.

## Prepare a bench run

Export an unquoted, comma-separated file with header `cycle,direction,setpoint,reading`. A cycle ID (1–48 ASCII letters, digits, underscores or hyphens) identifies one up/down sweep pair, and direction is either `up` or `down`. Rows can be in any order. Keep a single observation per cycle, direction and setpoint; if the hardware logs many samples per step, apply and document your own stable aggregation before export.

Use integer ticks for exact comparisons: for example, to resolve 0.01 mm, encode 1.23 mm as 123 ticks and a 0.05 mm tolerance as 5 ticks. Setpoints and readings each need consistent units across the file; tolerance arguments are in reading ticks. No conversion or rounding happens here. Integer input bounds are ±10¹² ticks, tolerance bounds are 0–2×10¹² ticks, and minimum paired cycles must be at least 2. The parser accepts LF and CRLF; no BOM, quoted columns, blank records, or whitespace padding. Limits: 100,000 observations, 512 bytes per line before stripping CR, and 1,000,000 cycle × setpoint combinations.

## Interpret the report

- **Hysteresis:** maximum absolute up-minus-down difference over cycles with *both* readings at that setpoint, with the worst cycle ID (ties sorted by cycle ID). Not the difference between pooled averages.
- **Repeatability:** per-direction span from minimum to maximum across all available cycles, including valid but unpaired observations. `NA` means fewer than two observations for that metric, not a zero span.
- **Coverage:** at each observed setpoint, every observed cycle should have both directions. Missing cycle IDs appear in semicolon-separated lists, and insufficient paired cycles are flagged separately. An entirely absent cycle or setpoint cannot be detected from the CSV alone, so check your planned grid versus the export first.
- A metric trips its threshold only when strictly larger than the chosen limit; coverage flags still fail the report regardless of metrics. Exit 0 means all rows passed the configured checks, 1 means findings, and 2 means invalid input or I/O failure.

This is a descriptive audit for repeated bench observations. It does not validate sweep order, infer physical cause, certify calibration, or assess fitness for safety-critical use.

Licensed under the MIT License.
