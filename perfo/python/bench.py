"""Shared benchmark round loop."""

import sys
import struct
import resource

from time import perf_counter_ns
from typing import Callable, Optional

BENCH_MASK = (1 << 64) - 1
BENCH_WORD_BYTES = struct.calcsize("P")
BENCH_ARG_COUNT = 4
BENCH_FAILURE = 1
BENCH_INDEX_MULTIPLIER = 1664525
BENCH_INDEX_INCREMENT = 1013904223

Workload = Callable[[str, int, int], tuple[int, Optional[int]]]

M_BEFORE = None
M_BATCHES = M_MINOR = M_MAJOR = 0


def start():
	global M_BEFORE

	M_BEFORE = resource.getrusage(resource.RUSAGE_SELF)
	return perf_counter_ns()


def elapsed(begin):
	global M_BATCHES, M_MINOR, M_MAJOR

	end = perf_counter_ns()
	after = resource.getrusage(resource.RUSAGE_SELF)

	M_MINOR += after.ru_minflt - M_BEFORE.ru_minflt
	M_MAJOR += after.ru_majflt - M_BEFORE.ru_majflt
	M_BATCHES += 1

	return end - begin


def bench_sample(bench_run: Workload, args: list[str], batch: bool) -> None:
	global M_BATCHES, M_MINOR, M_MAJOR

	elapsed = checksum = 0

	if len(args) != BENCH_ARG_COUNT:
		print("BENCH: expected operation count rounds capacity.", file=sys.stderr)
		sys.exit(BENCH_FAILURE)

	op = args[0]
	count, rounds, capacity = map(int, args[1:])
	if count <= 0 or count & (count - 1) or rounds <= 0 or capacity <= 0:
		print("BENCH: invalid power-of-two count, rounds or capacity.", file=sys.stderr)
		sys.exit(BENCH_FAILURE)

	# FRESH FIXTURES EACH ROUND WITH ONE TOTAL PER SAMPLE #

	M_BATCHES = M_MINOR = M_MAJOR = 0

	for _ in range(rounds):
		duration, result = bench_run(op, count, capacity)
		if result is None:
			print(f"BENCH: {sys.argv[0]} {op} operation or validation failed.", file=sys.stderr)
			sys.exit(BENCH_FAILURE)

		elapsed += duration
		checksum += result

	metrics = (M_BATCHES, M_MINOR, M_MAJOR) if batch else ()
	print(elapsed, checksum & BENCH_MASK, BENCH_WORD_BYTES, *metrics, flush=True)


def run(bench_run: Workload) -> None:

	# SINGLE SAMPLE FROM COMMAND-LINE ARGUMENTS #

	if sys.argv[1:] != ["--batch"]:
		bench_sample(bench_run, sys.argv[1:], False)
		return

	# REUSE THE WORKER ACROSS BENCHMARK REQUESTS #

	for line in sys.stdin:
		bench_sample(bench_run, line.split(), True)
