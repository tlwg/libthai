/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/*
 * libthai - Thai Language Support Library
 * Copyright (C) 2026  Chaiwat Suttipongsakul <cwt@bashell.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

/*
 * bench_thbrk.c - Deterministic benchmark & profiling harness for thbrk/thwbrk
 */

#if !defined(__STRICT_ANSI__)
# if defined(__linux__) && !defined(_GNU_SOURCE)
#  define _GNU_SOURCE
# endif
# if !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200809L
# endif
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <thai/thbrk.h>
#include <thai/thwbrk.h>
#include <thai/thwchar.h>

#if !defined(__STRICT_ANSI__)
# include <stdint.h>
# if defined(__linux__)
#  include <unistd.h>
#  include <sys/ioctl.h>
#  include <sys/syscall.h>
#  include <linux/perf_event.h>
# elif defined(__APPLE__)
#  include <unistd.h>
#  include <libproc.h>
#  include <sys/resource.h>
#  include <malloc/malloc.h>
# endif
#endif

#if defined(__GNUC__) || defined(__clang__)
# define BENCH_NOINLINE __attribute__((noinline))
#else
# define BENCH_NOINLINE
#endif

#define MAX_BREAKS 4096

/*----------------------------------*
 *   REPRODUCIBLE TEST WORKLOADS    *
 *----------------------------------*/

/* W1: Pure non-Thai ASCII + Unicode punctuation/symbols (~140 code points) */
static const thwchar_t sample_non_thai[] = {
    'T','h','i','s',' ','i','s',' ','a',' ',
    0x201c,'m','o','d','e','r','n',' ','U','T','F','-','8',0x201d,' ',
    'l','o','g',' ','l','i','n','e',' ',0x2014,' ','v','1','.','2','.','3',' ',
    '(','c','a','f',0x00e9,',',' ','1','0','0',0x00a0,'k','m','/','h',')',':',' ',
    'w','i','t','h',' ','Z','W','S','P',0x200b,'b','r','e','a','k',' ',
    'a','n','d',' ','n','u','m','b','e','r','s',' ','1','2',',','3','4','5','.','6','7','%',' ',
    'p','l','u','s',' ','e','x','t','r','a',' ','A','S','C','I','I',' ',
    't','e','x','t',' ','t','o',' ','s','i','m','u','l','a','t','e',' ','U','I','.',
    0
};

/* W2: Mixed ASCII/Unicode punctuation + Thai (~120 code points) */
static const thwchar_t sample_mixed[] = {
    'I','n','f','o',':',' ',0x201c,
    /* สวัสดีครับ */
    0x0e2a,0x0e27,0x0e31,0x0e2a,0x0e14,0x0e35,0x0e04,0x0e23,0x0e31,0x0e1a,
    0x201d,' ','(',
    /* ภาษาไทย */
    0x0e20,0x0e32,0x0e29,0x0e32,0x0e44,0x0e17,0x0e22,
    ')',' ',0x2014,' ','p','r','i','c','e',' ',0x0e3f,'1','2','0','.','5','0',' ',
    'f','o','r',' ',
    /* การทดสอบระบบตัดคำอัตโนมัติ */
    0x0e01,0x0e32,0x0e23,0x0e17,0x0e14,0x0e2a,0x0e2d,0x0e1a,
    0x0e23,0x0e30,0x0e1a,0x0e1a,0x0e15,0x0e31,0x0e14,0x0e04,0x0e33,
    0x0e2d,0x0e31,0x0e15,0x0e42,0x0e19,0x0e21,0x0e31,0x0e15,0x0e34,
    ' ','i','n',' ','2','0','2','6',' ','v','0','.','1','.','3','0','.',
    0
};

/* W3: Short Thai sentence (~58 code points, typical UI label / terminal line) */
static const thwchar_t sample_short_thai[] = {
    /* สวัสดีครับ กอ.รมน. นี่เป็นการทดสอบตัวเองและระบบตัดคำภาษาไทย */
    0x0e2a,0x0e27,0x0e31,0x0e2a,0x0e14,0x0e35,0x0e04,0x0e23,0x0e31,0x0e1a,' ',
    0x0e01,0x0e2d,'.',0x0e23,0x0e21,0x0e19,'.',' ',
    0x0e19,0x0e35,0x0e48,0x0e40,0x0e1b,0x0e47,0x0e19,0x0e01,0x0e32,0x0e23,
    0x0e17,0x0e14,0x0e2a,0x0e2d,0x0e1a,0x0e15,0x0e31,0x0e27,0x0e40,0x0e2d,0x0e07,
    0x0e41,0x0e25,0x0e30,0x0e23,0x0e30,0x0e1a,0x0e1a,0x0e15,0x0e31,0x0e14,
    0x0e04,0x0e33,0x0e20,0x0e32,0x0e29,0x0e32,0x0e44,0x0e17,0x0e22,
    0
};

/* Base unit for W4: continuous Thai prose with compounds & ambiguities (~125 code points) */
static const thwchar_t sample_prose_unit[] = {
    /* พันธุ์ข้าวกข43น้ำตาลต่ำกิโลละ40บาทกระดาษA4ตากลมไปไหนมาไหนการพัฒนาระบบประมวลผลภาษาธรรมชาติ */
    0x0e1e,0x0e31,0x0e19,0x0e18,0x0e38,0x0e4c,0x0e02,0x0e49,0x0e32,0x0e27,
    0x0e01,0x0e02,'4','3',
    0x0e19,0x0e49,0x0e33,0x0e15,0x0e32,0x0e25,0x0e15,0x0e48,0x0e33,
    0x0e01,0x0e34,0x0e42,0x0e25,0x0e25,0x0e30,'4','0',0x0e1a,0x0e32,0x0e17,
    0x0e01,0x0e23,0x0e30,0x0e14,0x0e32,0x0e29,'A','4',
    0x0e15,0x0e32,0x0e01,0x0e25,0x0e21,0x0e44,0x0e1b,0x0e44,0x0e2b,0x0e19,
    0x0e21,0x0e32,0x0e44,0x0e2b,0x0e19,
    0x0e01,0x0e32,0x0e23,0x0e1e,0x0e31,0x0e12,0x0e19,0x0e32,
    0x0e23,0x0e30,0x0e1a,0x0e1a,0x0e1b,0x0e23,0x0e30,0x0e21,0x0e27,0x0e25,0x0e1c,0x0e25,
    0x0e20,0x0e32,0x0e29,0x0e32,0x0e18,0x0e23,0x0e23,0x0e21,0x0e0a,0x0e32,0x0e15,0x0e34,
    /* และการใช้งานโปรแกรมคอมพิวเตอร์ในชีวิตประจำวันอย่างมีประสิทธิภาพสูงสุด */
    0x0e41,0x0e25,0x0e30,0x0e01,0x0e32,0x0e23,0x0e43,0x0e0a,0x0e49,0x0e07,0x0e32,0x0e19,
    0x0e42,0x0e1b,0x0e23,0x0e41,0x0e01,0x0e23,0x0e21,0x0e04,0x0e2d,0x0e21,0x0e1e,0x0e34,
    0x0e27,0x0e40,0x0e15,0x0e2d,0x0e23,0x0e4c,0x0e43,0x0e19,0x0e0a,0x0e35,0x0e27,0x0e34,
    0x0e15,0x0e1b,0x0e23,0x0e30,0x0e08,0x0e33,0x0e27,0x0e31,0x0e19,
    0x0e2d,0x0e22,0x0e48,0x0e32,0x0e07,0x0e21,0x0e35,0x0e1b,0x0e23,0x0e30,0x0e2a,0x0e34,
    0x0e17,0x0e18,0x0e34,0x0e20,0x0e32,0x0e1e,0x0e2a,0x0e39,0x0e07,0x0e2a,0x0e38,0x0e14,
    0
};

#define LONG_REPEAT 10

static thwchar_t sample_long_thai[2048];
static thchar_t  sample_tis_short[256];
static thchar_t  sample_tis_long[2048];

static void
init_samples (void)
{
    size_t unit_len = 0;
    size_t pos = 0;
    int    r;

    while (sample_prose_unit[unit_len])
        ++unit_len;

    for (r = 0; r < LONG_REPEAT; ++r) {
        size_t i;
        for (i = 0; i < unit_len && pos + 2 < sizeof (sample_long_thai) / sizeof (sample_long_thai[0]); ++i) {
            sample_long_thai[pos++] = sample_prose_unit[i];
        }
        if (r + 1 < LONG_REPEAT && pos + 2 < sizeof (sample_long_thai) / sizeof (sample_long_thai[0])) {
            sample_long_thai[pos++] = ' ';
        }
    }
    sample_long_thai[pos] = 0;

    th_uni2tis_line (sample_short_thai, sample_tis_short, sizeof (sample_tis_short));
    th_uni2tis_line (sample_long_thai, sample_tis_long, sizeof (sample_tis_long));
}

/*----------------------------------*
 *   PORTABLE TIMING & COUNTERS     *
 *----------------------------------*/

typedef struct {
    unsigned long ns_elapsed;
    int           has_insn;
    unsigned long insn_count;
#if !defined(__STRICT_ANSI__) && defined(__linux__)
    int           perf_fd;
    struct timespec ts_start;
#elif !defined(__STRICT_ANSI__) && defined(__APPLE__)
    struct timespec ts_start;
    uint64_t      insn_start;
#else
    clock_t       clk_start;
#endif
} BenchTimer;

static void
timer_start (BenchTimer *t)
{
    t->ns_elapsed = 0;
    t->has_insn = 0;
    t->insn_count = 0;

#if !defined(__STRICT_ANSI__) && defined(__linux__)
    {
        struct perf_event_attr pe;
        memset (&pe, 0, sizeof (pe));
        pe.type = PERF_TYPE_HARDWARE;
        pe.size = sizeof (pe);
        pe.config = PERF_COUNT_HW_INSTRUCTIONS;
        pe.disabled = 1;
        pe.exclude_kernel = 1;
        pe.exclude_hv = 1;

        t->perf_fd = (int) syscall (__NR_perf_event_open, &pe, 0, -1, -1, 0);
        if (t->perf_fd >= 0) {
            ioctl (t->perf_fd, PERF_EVENT_IOC_RESET, 0);
            ioctl (t->perf_fd, PERF_EVENT_IOC_ENABLE, 0);
        }
    }
    clock_gettime (CLOCK_MONOTONIC, &t->ts_start);
#elif !defined(__STRICT_ANSI__) && defined(__APPLE__)
    {
        struct rusage_info_v4 ri;
        memset (&ri, 0, sizeof (ri));
        if (proc_pid_rusage (getpid (), RUSAGE_INFO_V4, (rusage_info_t *) &ri) == 0
            && ri.ri_instructions > 0)
        {
            t->has_insn = 1;
            t->insn_start = ri.ri_instructions;
        }
    }
    clock_gettime (CLOCK_MONOTONIC, &t->ts_start);
#else
    t->clk_start = clock ();
#endif
}

static void
timer_stop (BenchTimer *t)
{
#if !defined(__STRICT_ANSI__) && defined(__linux__)
    struct timespec ts_end;
    long sec, nsec;

    clock_gettime (CLOCK_MONOTONIC, &ts_end);
    if (t->perf_fd >= 0) {
        uint64_t cnt = 0;
        ioctl (t->perf_fd, PERF_EVENT_IOC_DISABLE, 0);
        if (read (t->perf_fd, &cnt, sizeof (cnt)) == (ssize_t) sizeof (cnt)
            && cnt > 0)
        {
            t->has_insn = 1;
            t->insn_count = (unsigned long) cnt;
        }
        close (t->perf_fd);
        t->perf_fd = -1;
    }
    sec = (long) (ts_end.tv_sec - t->ts_start.tv_sec);
    nsec = (long) (ts_end.tv_nsec - t->ts_start.tv_nsec);
    t->ns_elapsed = (unsigned long) (sec * 1000000000L + nsec);
#elif !defined(__STRICT_ANSI__) && defined(__APPLE__)
    struct timespec ts_end;
    long sec, nsec;

    clock_gettime (CLOCK_MONOTONIC, &ts_end);
    if (t->has_insn) {
        struct rusage_info_v4 ri;
        memset (&ri, 0, sizeof (ri));
        if (proc_pid_rusage (getpid (), RUSAGE_INFO_V4, (rusage_info_t *) &ri) == 0
            && ri.ri_instructions >= t->insn_start)
        {
            t->insn_count = (unsigned long) (ri.ri_instructions - t->insn_start);
        } else {
            t->has_insn = 0;
        }
    }
    sec = (long) (ts_end.tv_sec - t->ts_start.tv_sec);
    nsec = (long) (ts_end.tv_nsec - t->ts_start.tv_nsec);
    t->ns_elapsed = (unsigned long) (sec * 1000000000L + nsec);
#else
    clock_t clk_end = clock ();
    double secs = (double) (clk_end - t->clk_start) / (double) CLOCKS_PER_SEC;
    t->ns_elapsed = (unsigned long) (secs * 1e9);
#endif
}

/*----------------------------------*
 *   ISOLATED BENCHMARK FUNCTIONS   *
 *   (Targets for callgrind toggle) *
 *----------------------------------*/

static volatile unsigned long bench_sink = 0;

static unsigned long
checksum_breaks (const int *pos, int n)
{
    unsigned long h = (unsigned long) n;
    int i;
    for (i = 0; i < n; ++i) {
        h = h * 31UL + (unsigned long) pos[i];
    }
    return h;
}

BENCH_NOINLINE unsigned long
bench_wc_non_thai (ThBrk *brk, int iters, int *out_breaks)
{
    int pos[MAX_BREAKS];
    unsigned long sum = 0;
    int i, n = 0;

    for (i = 0; i < iters; ++i) {
        n = th_brk_wc_find_breaks (brk, sample_non_thai, pos, MAX_BREAKS);
        sum += checksum_breaks (pos, n);
    }
    *out_breaks = n;
    bench_sink += sum;
    return sum;
}

BENCH_NOINLINE unsigned long
bench_wc_mixed (ThBrk *brk, int iters, int *out_breaks)
{
    int pos[MAX_BREAKS];
    unsigned long sum = 0;
    int i, n = 0;

    for (i = 0; i < iters; ++i) {
        n = th_brk_wc_find_breaks (brk, sample_mixed, pos, MAX_BREAKS);
        sum += checksum_breaks (pos, n);
    }
    *out_breaks = n;
    bench_sink += sum;
    return sum;
}

BENCH_NOINLINE unsigned long
bench_wc_short_thai (ThBrk *brk, int iters, int *out_breaks)
{
    int pos[MAX_BREAKS];
    unsigned long sum = 0;
    int i, n = 0;

    for (i = 0; i < iters; ++i) {
        n = th_brk_wc_find_breaks (brk, sample_short_thai, pos, MAX_BREAKS);
        sum += checksum_breaks (pos, n);
    }
    *out_breaks = n;
    bench_sink += sum;
    return sum;
}

BENCH_NOINLINE unsigned long
bench_wc_long_thai (ThBrk *brk, int iters, int *out_breaks)
{
    int pos[MAX_BREAKS];
    unsigned long sum = 0;
    int i, n = 0;

    for (i = 0; i < iters; ++i) {
        n = th_brk_wc_find_breaks (brk, sample_long_thai, pos, MAX_BREAKS);
        sum += checksum_breaks (pos, n);
    }
    *out_breaks = n;
    bench_sink += sum;
    return sum;
}

BENCH_NOINLINE unsigned long
bench_tis_short_thai (ThBrk *brk, int iters, int *out_breaks)
{
    int pos[MAX_BREAKS];
    unsigned long sum = 0;
    int i, n = 0;

    for (i = 0; i < iters; ++i) {
        n = th_brk_find_breaks (brk, sample_tis_short, pos, MAX_BREAKS);
        sum += checksum_breaks (pos, n);
    }
    *out_breaks = n;
    bench_sink += sum;
    return sum;
}

BENCH_NOINLINE unsigned long
bench_tis_long_thai (ThBrk *brk, int iters, int *out_breaks)
{
    int pos[MAX_BREAKS];
    unsigned long sum = 0;
    int i, n = 0;

    for (i = 0; i < iters; ++i) {
        n = th_brk_find_breaks (brk, sample_tis_long, pos, MAX_BREAKS);
        sum += checksum_breaks (pos, n);
    }
    *out_breaks = n;
    bench_sink += sum;
    return sum;
}

typedef unsigned long (*BenchFn) (ThBrk *brk, int iters, int *out_breaks);

typedef struct {
    const char *name;
    BenchFn     fn;
    int         default_iters;
} Workload;

static const Workload workloads[] = {
    { "wc_non_thai",    bench_wc_non_thai,    2000 },
    { "wc_mixed",       bench_wc_mixed,       1000 },
    { "wc_short_thai",  bench_wc_short_thai,  1000 },
    { "wc_long_thai",   bench_wc_long_thai,    100 },
    { "tis_short_thai", bench_tis_short_thai, 1000 },
    { "tis_long_thai",  bench_tis_long_thai,   100 },
    { NULL,             NULL,                    0 }
};

static void
run_workload (ThBrk *brk, const Workload *w, int iters_override)
{
    BenchTimer    timer;
    int           iters = iters_override > 0 ? iters_override : w->default_iters;
    int           n_breaks = 0;
    unsigned long sum;
    double        us_per_call;

    timer_start (&timer);
    sum = w->fn (brk, iters, &n_breaks);
    timer_stop (&timer);

    us_per_call = (double) timer.ns_elapsed / (1000.0 * (double) iters);

    if (timer.has_insn) {
        printf ("%-16s  iters=%5d  breaks=%3d  insn/call=%10lu  us/call=%8.2f  chk=%08lx\n",
                w->name, iters, n_breaks,
                timer.insn_count / (unsigned long) iters,
                us_per_call, sum & 0xffffffffUL);
    } else {
        printf ("%-16s  iters=%5d  breaks=%3d  insn/call=%10s  us/call=%8.2f  chk=%08lx\n",
                w->name, iters, n_breaks, "N/A",
                us_per_call, sum & 0xffffffffUL);
    }
}

static void
usage (const char *prog)
{
    fprintf (stderr,
             "Usage: %s [--workload NAME|all|noop] [--iters N]\n"
             "Workloads: wc_non_thai, wc_mixed, wc_short_thai, wc_long_thai,\n"
             "           tis_short_thai, tis_long_thai, noop, all\n",
             prog);
}

int
main (int argc, char *argv[])
{
    const char *selected = "all";
    int         iters_override = 0;
    int         i, found = 0;
    ThBrk      *brk;

    for (i = 1; i < argc; ++i) {
        if (strcmp (argv[i], "--workload") == 0 && i + 1 < argc) {
            selected = argv[++i];
        } else if (strncmp (argv[i], "--workload=", 11) == 0) {
            selected = argv[i] + 11;
        } else if (strcmp (argv[i], "--iters") == 0 && i + 1 < argc) {
            iters_override = atoi (argv[++i]);
        } else if (strncmp (argv[i], "--iters=", 8) == 0) {
            iters_override = atoi (argv[i] + 8);
        } else if (strcmp (argv[i], "--help") == 0 || strcmp (argv[i], "-h") == 0) {
            usage (argv[0]);
            return 0;
        } else {
            usage (argv[0]);
            return 1;
        }
    }

    init_samples ();

    brk = th_brk_new (NULL);
    if (!brk) {
        fprintf (stderr, "Error: Unable to create word breaker (check LIBTHAI_DICTDIR)\n");
        return 1;
    }

    if (strcmp (selected, "noop") == 0) {
        th_brk_delete (brk);
        return 0;
    }

    for (i = 0; workloads[i].name != NULL; ++i) {
        if (strcmp (selected, "all") == 0 || strcmp (selected, workloads[i].name) == 0) {
            run_workload (brk, &workloads[i], iters_override);
            found = 1;
        }
    }

    if (!found) {
        fprintf (stderr, "Error: Unknown workload '%s'\n", selected);
        th_brk_delete (brk);
        return 1;
    }

    th_brk_delete (brk);
    return 0;
}

/*
vi:ts=4:ai:expandtab
*/
