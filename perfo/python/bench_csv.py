"""Delimited row operations."""

import os
import csv

from . import bench

BENCH_CSV_NAMES = ("alpha", "beta", "gamma", "delta")
BENCH_CSV_LINE = "alpha,beta,gamma,delta\n"


def bench_parse(reader, rows, count):
	start = bench.start()

	for i in range(count):
		rows[i] = next(reader)

	return bench.elapsed(start)


def bench_serialize(writer, file, fields, count):
	start = bench.start()

	for _ in range(count):
		writer.writerow(fields)
		file.flush()

	return bench.elapsed(start)


def validate(file, parse, rows, names, count, capacity):
	checksum = 0

	file.seek(0)

	for i in range(count):
		if parse:
			if len(rows[i]) != len(names):
				return None

			for j in range(len(names)):
				if rows[i][j] != names[j]:
					return None
		elif file.readline(capacity) != BENCH_CSV_LINE:
			return None

		checksum += 1

	if not parse and file.read(1):
		return None

	return checksum


def bench_run(op: str, count: int, capacity: int):
	parse = op == "parse"
	name = os.getenv("BENCH_FILE" if parse else "BENCH_OUTPUT")
	rows = None

	if not name or (not parse and op != "serialize"):
		return 0, None

	# ROW STORAGE FOR PARSING OR FIXED FIELDS FOR WRITING #

	if parse:
		rows = [None] * count
	else:
		fields = [None] * len(BENCH_CSV_NAMES)

		for i in range(len(BENCH_CSV_NAMES)):
			fields[i] = BENCH_CSV_NAMES[i]

	# PARSE PRELOADED ROWS OR FLUSH EACH WRITTEN ROW #

	with open(name, "r" if parse else "w+", encoding="utf-8", newline="") as file:
		if parse:
			lines = file.readlines()
			if len(lines) != count:
				return 0, None

			reader = csv.reader(lines)

			elapsed = bench_parse(reader, rows, count)
		else:
			writer = csv.writer(file, lineterminator="\n")

			elapsed = bench_serialize(writer, file, fields, count)

		# FIELD VALUES AND SERIALIZED ROW BOUNDARIES #

		return elapsed, validate(file, parse, rows, BENCH_CSV_NAMES, count, capacity)


if __name__ == "__main__":
	bench.run(bench_run)
