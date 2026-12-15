package main

import (
	"strconv"
	"time"

	"headerphant/perfo/go/internal/bench"
)

//go:noinline
func new_map(size int) map[string]uint64 {
	return make(map[string]uint64, size)
}

func bench_insert(items map[string]uint64, keys []string, values []uint64) time.Duration {
	var start time.Time = bench.Start()

	for i := range keys {
		items[keys[i]] = values[i]
	}

	return bench.Elapsed(start)
}

func bench_get(items map[string]uint64, queries []string, output []uint64) time.Duration {
	var start time.Time = bench.Start()

	for i := range queries {
		output[i] = items[queries[i]]
	}

	return bench.Elapsed(start)
}

func bench_delete(items map[string]uint64, queries []string) time.Duration {
	var start time.Time = bench.Start()

	for i := range queries {
		delete(items, queries[i])
	}

	return bench.Elapsed(start)
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var insert bool = op == "insert"
	var get bool = op == "get"
	var miss bool = get && capacity != count

	var domain string = "example.com"
	var size int = count * 2
	var expected_len int = count

	var keys []string = bench.NewArray[string](count)
	var values []uint64 = bench.NewArray[uint64](count)
	var queries []string
	var output []uint64

	var items map[string]uint64
	var index int

	var item, expected uint64
	var found bool

	if miss {
		domain = "example.net"
	}

	if insert {
		size = capacity
	} else {
		queries = bench.NewArray[string](count)
	}

	if get {
		output = bench.NewArray[uint64](count)
	}

	items = new_map(size)

	if !insert && !get && op != "delete" {
		return 0, 0, false
	}

	// # PERMUTED QUERIES WITH MATCHING KEY LENGTHS #

	for i := range keys {
		keys[i] = "user-" + strconv.Itoa(i) + "@example.com"
		values[i] = uint64(i + 1)

		if insert {
			continue
		}

		index = (index*bench.INDEX_MULTIPLIER + bench.INDEX_INCREMENT) & (count - 1)
		queries[i] = "user-" + strconv.Itoa(index) + "@" + domain
	}

	// # PREFILL THE MAP FOR LOOKUP AND DELETION #

	if !insert {
		for i := range keys {
			items[keys[i]] = values[i]
		}
	}

	// # INSERT, LOOKUP OR DELETION WITH WARM STORAGE #

	if insert {
		items[keys[0]] = values[0]
		clear(items)

		elapsed = bench_insert(items, keys, values)
	} else if get {
		for i := range output {
			output[i] = ^uint64(0)
		}

		elapsed = bench_get(items, queries, output)
	} else {
		elapsed = bench_delete(items, queries)
		expected_len = 0
	}

	// # FINAL SIZE AND VALUE FOR EACH KEY #

	if len(items) != expected_len {
		return 0, 0, false
	}

	index = 0
	for i := range keys {
		if get {
			index = (index*bench.INDEX_MULTIPLIER + bench.INDEX_INCREMENT) & (count - 1)
			expected = 0
			if !miss {
				expected = values[index]
			}

			if output[i] != expected {
				return 0, 0, false
			}

			checksum += output[i]
			continue
		}

		item, found = items[keys[i]]
		if insert {
			if !found || item != values[i] {
				return 0, 0, false
			}

			checksum += item
		} else if found {
			return 0, 0, false
		} else {
			checksum++
		}
	}

	return elapsed, checksum, true
}

func main() {
	bench.Run(bench_run)
}
