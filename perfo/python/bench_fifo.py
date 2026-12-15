"""Deque operations."""

from collections import deque

from . import bench


def drain(q, out, count):
	for i in range(count):
		out[i] = q.popleft()


def bench_pop(q, values, out, count):
	for i in range(count):
		q.append(values[i])

	if len(q) != count:
		return 0, False

	# POP FROM A PREFILLED QUEUE #

	start = bench.start()

	drain(q, out, count)

	elapsed = bench.elapsed(start)

	return elapsed, True


def bench_run(op: str, count: int, _capacity: int):
	checksum = 0

	if op != "pop":
		return 0, None

	values = [0] * count
	out = [0] * count

	q = deque()

	for i in range(count):
		values[i] = i + 1

	elapsed, ok = bench_pop(q, values, out, count)
	if not ok:
		return 0, None

	# EMPTY QUEUE AND FIFO ORDER AFTER DRAINING #

	if len(q) != 0:
		return elapsed, None

	for i in range(count):
		if out[i] != values[i]:
			return elapsed, None

		checksum += out[i]

	return elapsed, checksum


if __name__ == "__main__":
	bench.run(bench_run)
