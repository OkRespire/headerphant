"""Python list operations."""

from . import bench


def bench_set(vec, indices, count, values):
	start = bench.start()

	for i in range(count):
		vec[indices[i]] = values[i]

	return bench.elapsed(start)


def bench_get(vec, indices, count, output):
	start = bench.start()

	for i in range(count):
		output[i] = vec[indices[i]]

	return bench.elapsed(start)


def bench_run(op: str, count: int, capacity: int):
	checksum = 0

	set_values = op == "set"
	if not set_values and op != "get":
		return 0, None

	values = [0] * count
	indices = [0] * count
	output = None if set_values else [0] * count

	if capacity != count:
		return 0, None

	vec = []
	index = 0

	# ONE VISIT PER INDEX IN PERMUTED ORDER #

	for i in range(count):
		values[i] = i + 1
		index = (index * bench.BENCH_INDEX_MULTIPLIER + bench.BENCH_INDEX_INCREMENT) & (count - 1)
		indices[i] = index

		vec.append(values[i])

	# INDEXED WRITES OR READS WITH A CLEARED DESTINATION #

	if set_values:
		for i in range(count):
			vec[i] = 0

		elapsed = bench_set(vec, indices, count, values)
	else:
		for i in range(count):
			output[i] = 0

		elapsed = bench_get(vec, indices, count, output)

	for i in range(count):
		value = vec[indices[i]] if set_values else output[i]

		if value != values[i if set_values else indices[i]]:
			return elapsed, None

		checksum += value

	return elapsed, checksum


if __name__ == "__main__":
	bench.run(bench_run)
