"""Buffered binary file operations."""

import os

from . import bench

BENCH_FILEZ_LINE = b"alpha,beta,gamma,delta\n"
BENCH_FILEZ_BUFF = 4096


def bench_read_all(file):
	start = bench.start()

	lines = file.readlines()
	file.seek(0)

	return bench.elapsed(start), lines


def bench_write(file, line, count):
	start = bench.start()

	for _ in range(count):
		file.write(line)

	file.flush()

	return bench.elapsed(start)


def bench_read_line(file, lines, count):
	start = bench.start()

	for i in range(count):
		lines[i] = file.readline()

	return bench.elapsed(start)


def validate(file, write, text, lines, count):
	checksum = 0

	if not write and len(lines) != count:
		return None

	if write:
		file.seek(0)

	for i in range(count):
		if write:
			if file.readline() != text:
				return None
		elif lines[i] != text:
			return None

		checksum += 1

	if write and file.read(1):
		return None

	return checksum


def bench_run(op: str, count: int, capacity: int):
	write = op == "write"
	read_all = op == "read_all"

	path = os.getenv("BENCH_OUTPUT" if write else "BENCH_FILE")
	lines = None

	if not path or capacity != len(BENCH_FILEZ_LINE) or (not write and not read_all and op != "read_line"):
		return 0, None

	# BULK READ, BUFFERED WRITE OR LINE-BY-LINE READ #

	with open(path, "w+b" if write else "rb", buffering=BENCH_FILEZ_BUFF) as file:
		if read_all:
			elapsed, lines = bench_read_all(file)
		elif write:
			elapsed = bench_write(file, BENCH_FILEZ_LINE, count)
		else:
			lines = [None] * count

			elapsed = bench_read_line(file, lines, count)

		# EXACT LINE COUNT AND TRAILING NEWLINES #

		return elapsed, validate(file, write, BENCH_FILEZ_LINE, lines, count)


if __name__ == "__main__":
	bench.run(bench_run)
