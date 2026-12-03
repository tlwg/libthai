#!/bin/sh
#
# libthai - Thai Language Support Library
# Copyright (C) 2026  Chaiwat Suttipongsakul <cwt@bashell.com>
#
# This library is free software; you can redistribute it and/or
# modify it under the terms of the GNU Lesser General Public
# License as published by the Free Software Foundation; either
# version 2.1 of the License, or (at your option) any later version.
#
# bench-thbrk.sh - Portable deterministic benchmark & profiling runner
#
# Works on Linux (Fedora/Debian/Ubuntu) and macOS (Intel & Apple Silicon):
#   - Always runs native benchmark (checksums, monotonic timing, and
#     unprivileged HW retired instructions via perf_event_open on Linux
#     or proc_pid_rusage on macOS when exposed by the kernel/hardware).
#   - On Linux with Valgrind installed, also collects deterministic
#     Callgrind counts (compare relative deltas on the same toolchain/OS)
#     and cross-platform exact heap allocation counts/bytes per call
#     (Memcheck delta vs noop).
#

set -eu

top_builddir=${top_builddir:-.}
BENCH_BIN="${top_builddir}/tests/bench_thbrk"
LIBTOOL_BIN="${top_builddir}/libtool"
LIBTHAI_DICTDIR="${LIBTHAI_DICTDIR:-${top_builddir}/data}"
export LIBTHAI_DICTDIR

if [ ! -x "${BENCH_BIN}" ]; then
    echo "Error: ${BENCH_BIN} not found. Build it first with:" >&2
    echo "  make -C ${top_builddir}/tests bench_thbrk" >&2
    exit 1
fi

run_bench() {
    "${BENCH_BIN}" "$@"
}

run_valgrind() {
    if [ -x "${LIBTOOL_BIN}" ]; then
        "${LIBTOOL_BIN}" --mode=execute valgrind "$@"
    else
        valgrind "$@"
    fi
}

echo "=== Native Benchmark (Checksums + Optional HW Instructions + Timing) ==="
run_bench --workload=all

if ! command -v valgrind >/dev/null 2>&1; then
    echo ""
    echo "Note: valgrind not found (normal on macOS); skipping Callgrind/heap-delta profiling."
    exit 0
fi

TMPDIR_BENCH=$(mktemp -d "${TMPDIR:-/tmp}/libthai-bench.XXXXXX")
trap 'rm -rf "${TMPDIR_BENCH}"' EXIT INT TERM

WORKLOADS="wc_non_thai:500 wc_mixed:500 wc_short_thai:500 wc_long_thai:50 tis_short_thai:500 tis_long_thai:50"

echo ""
echo "=== Valgrind Callgrind (Deterministic per Toolchain; Compare Relative Deltas) ==="
printf "%-16s  %10s  %10s  %10s  %10s\n" \
    "workload" "Ir/call" "Dr/call" "Dw/call" "Bc/call"

for item in ${WORKLOADS}; do
    w=${item%%:*}
    iters=${item##*:}
    cg_out="${TMPDIR_BENCH}/cg.${w}.out"

    run_valgrind --tool=callgrind \
        --cache-sim=yes \
        --branch-sim=yes \
        --collect-atstart=no \
        --toggle-collect="bench_${w}" \
        --callgrind-out-file="${cg_out}" \
        "${BENCH_BIN}" --workload="${w}" --iters="${iters}" >/dev/null 2>&1

    awk -v name="${w}" -v iters="${iters}" '
        /^events:/ {
            for (i = 2; i <= NF; i++) idx[$i] = i - 1
        }
        /^summary:/ {
            ir = (idx["Ir"] ? $(idx["Ir"] + 1) : 0) / iters
            dr = (idx["Dr"] ? $(idx["Dr"] + 1) : 0) / iters
            dw = (idx["Dw"] ? $(idx["Dw"] + 1) : 0) / iters
            bc = (idx["Bc"] ? $(idx["Bc"] + 1) : 0) / iters
            printf "%-16s  %10.0f  %10.0f  %10.0f  %10.0f\n", \
                name, ir, dr, dw, bc
        }
    ' "${cg_out}"
done

echo ""
echo "=== Exact Heap Allocations per Call (Valgrind Memcheck Delta vs noop) ==="
printf "%-16s  %12s  %12s\n" "workload" "allocs/call" "bytes/call"

noop_log="${TMPDIR_BENCH}/mc.noop.log"
run_valgrind --tool=memcheck --leak-check=no --log-file="${noop_log}" \
    "${BENCH_BIN}" --workload=noop >/dev/null 2>&1

NOOP_STATS=$(awk '
    /total heap usage:/ {
        gsub(/,/, "")
        print $5, $9
    }
' "${noop_log}")
NOOP_ALLOCS=${NOOP_STATS%% *}
NOOP_BYTES=${NOOP_STATS##* }

for item in ${WORKLOADS}; do
    w=${item%%:*}
    iters=${item##*:}
    mc_log="${TMPDIR_BENCH}/mc.${w}.log"

    run_valgrind --tool=memcheck --leak-check=no --log-file="${mc_log}" \
        "${BENCH_BIN}" --workload="${w}" --iters="${iters}" >/dev/null 2>&1

    awk -v name="${w}" -v iters="${iters}" \
        -v base_a="${NOOP_ALLOCS}" -v base_b="${NOOP_BYTES}" '
        /total heap usage:/ {
            gsub(/,/, "")
            allocs = ($5 - base_a) / iters
            bytes  = ($9 - base_b) / iters
            printf "%-16s  %12.2f  %12.1f\n", name, allocs, bytes
        }
    ' "${mc_log}"
done
