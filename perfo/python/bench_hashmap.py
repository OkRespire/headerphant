"""String-keyed dictionary operations."""

from . import bench


def bench_get(items, queries, output, count):
	start = bench.start()

	for i in range(count):
		output[i] = items.get(queries[i], 0)

	return bench.elapsed(start)


def bench_delete(items, queries, count):
	start = bench.start()

	for i in range(count):
		del items[queries[i]]

	return bench.elapsed(start)


def bench_run(op: str, count: int, capacity: int):
	checksum = 0

	get = op == "get"
	miss = get and capacity != count

	domain = "example.net" if miss else "example.com"

	keys = [None] * count
	values = [0] * count
	queries = [None] * count
	output = [0] * count if get else None

	items = {}
	index = 0

	if not get and op != "delete":
		return 0, None

	# PERMUTED QUERIES WITH MATCHING KEY LENGTHS #

	for i in range(count):
		keys[i] = f"user-{i}@example.com"
		values[i] = i + 1

		index = (index * bench.BENCH_INDEX_MULTIPLIER + bench.BENCH_INDEX_INCREMENT) & (count - 1)
		queries[i] = f"user-{index}@{domain}"

	# PREFILL THE MAP FOR LOOKUP AND DELETION #

	for i in range(count):
		items[keys[i]] = values[i]

	if get:
		for i in range(count):
			output[i] = bench.BENCH_MASK

		elapsed = bench_get(items, queries, output, count)
	else:
		elapsed = bench_delete(items, queries, count)

	# FINAL SIZE AND VALUE FOR EACH KEY #

	if len(items) != (count if get else 0):
		return elapsed, None

	index = 0
	for i in range(count):
		if get:
			index = (index * bench.BENCH_INDEX_MULTIPLIER + bench.BENCH_INDEX_INCREMENT) & (count - 1)

			if output[i] != (0 if miss else values[index]):
				return elapsed, None

			checksum += output[i]
			continue

		if items.get(keys[i]) is not None:
			return elapsed, None

		checksum += 1

	return elapsed, checksum


if __name__ == "__main__":
	bench.run(bench_run)
