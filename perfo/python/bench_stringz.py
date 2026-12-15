"""Byte string operations."""

from typing import NamedTuple

from . import bench

BENCH_STRINGZ_FIELDS = 3
BENCH_STRINGZ_REJECTS = (
	(b"|", 0),
	(b"cb", 1),
	(b"xyzc", 2),
	(b"de012345", 4),
	(b"0123456789ABCDEe", 5),
	(b"0123456789ABCDEFGHIJKLMNOPQRSTU|", 0),
	(b"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZfghijklmnopqrstuvwxyz:;,.?@c", 2),
)


class Sample(NamedTuple):
	"""Inputs and expected fields for one prefix length."""

	text: bytes
	other: bytes
	fields: list[bytes]


def bench_compare(inputs, out, count):
	start = bench.start()

	for i in range(count):
		out[i] = inputs[i].text < inputs[i].other

	return bench.elapsed(start)


def bench_find_byte(inputs, out, count):
	start = bench.start()

	for i in range(count):
		out[i] = inputs[i].text.find(b"|")

	return bench.elapsed(start)


def bench_find_substring(inputs, out, count, needle):
	start = bench.start()

	for i in range(count):
		out[i] = inputs[i].text.find(needle)

	return bench.elapsed(start)


def bench_cspn(inputs, out, count):
	start = bench.start()

	for i in range(count):
		reject = inputs[i].other

		for index, byte in enumerate(inputs[i].text):
			if byte in reject:
				out[i] = index
				break

	return bench.elapsed(start)


def bench_concat(inputs, out, count, end):
	start = bench.start()

	for i in range(count):
		out[i] = inputs[i].fields[0] + end

	return bench.elapsed(start)


def bench_split(inputs, out, count):
	start = bench.start()

	for i in range(count):
		out[i] = inputs[i].text.split(b"|")

	return bench.elapsed(start)


def bench_join(inputs, out, count, sep):
	start = bench.start()

	for i in range(count):
		out[i] = sep.join(inputs[i].fields)

	return bench.elapsed(start)


def bench_run(op: str, count: int, capacity: int):
	checksum = 0

	compare = op == "compare"
	find_byte = op == "find_byte"
	find_substring = op == "find_substring"
	cspn = op == "cspn"
	concat = op == "concat"
	split = op == "split"

	sep, end, needle = b"|", b"|bc|de", b"|bc"
	middle, last = b"bc", b"de"
	reject_count = len(BENCH_STRINGZ_REJECTS)

	sample_count = capacity * reject_count if cspn else capacity
	samples = [None] * sample_count
	inputs = [None] * count

	# THREE FIELDS WITH A VARIABLE-LENGTH PREFIX #

	for i in range(sample_count):
		prefix = b"a" * (i % capacity + 1)
		text = prefix + end

		# ROTATING REJECT SETS OR A LAST-BYTE MISMATCH #

		other = BENCH_STRINGZ_REJECTS[i % reject_count][0] if cspn else text[:-1] + b"f"
		samples[i] = Sample(text, other, [prefix, middle, last])

	for i in range(count):
		inputs[i] = samples[i % sample_count]

	# ONE RESULT PER INPUT IN THE TIMED BATCH #

	out = [None] * count

	if compare:
		elapsed = bench_compare(inputs, out, count)
	elif find_byte:
		elapsed = bench_find_byte(inputs, out, count)
	elif find_substring:
		elapsed = bench_find_substring(inputs, out, count, needle)
	elif cspn:
		elapsed = bench_cspn(inputs, out, count)
	elif concat:
		elapsed = bench_concat(inputs, out, count, end)
	elif split:
		elapsed = bench_split(inputs, out, count)
	elif op == "join":
		elapsed = bench_join(inputs, out, count, sep)
	else:
		return 0, None

	# COMPARISON ORDER, MATCH OFFSETS AND FIELD CONTENTS #

	for i in range(count):
		if compare:
			if not out[i]:
				return elapsed, None
		elif cspn:
			if out[i] != i % capacity + 1 + BENCH_STRINGZ_REJECTS[i % reject_count][1]:
				return elapsed, None
		elif find_byte or find_substring:
			if out[i] != i % capacity + 1:
				return elapsed, None
		elif split:
			if len(out[i]) != BENCH_STRINGZ_FIELDS:
				return elapsed, None

			for j in range(BENCH_STRINGZ_FIELDS):
				if out[i][j] != inputs[i].fields[j]:
					return elapsed, None
		elif out[i] != inputs[i].text:
			return elapsed, None

		checksum += 1

	return elapsed, checksum


if __name__ == "__main__":
	bench.run(bench_run)
