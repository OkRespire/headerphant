package main

import (
	"bytes"
	"container/list"
	"time"

	"headerphant/perfo/go/internal/bench"
)

const BENCH_KEY_SIZES = 4
const BENCH_KEY_BYTES = 1 << (BENCH_KEY_SIZES - 1)

type entry struct {
	key   [BENCH_KEY_BYTES]byte
	key_s int
	value uint64
}

func find(items *list.List, query *entry) *list.Element {
	var item *entry

	for node := items.Front(); node != nil; node = node.Next() {
		item = node.Value.(*entry)
		if item.key_s == query.key_s && bytes.Equal(item.key[:item.key_s], query.key[:query.key_s]) {
			return node
		}
	}

	return nil
}

func fill(items *list.List, entries []entry) {
	for i := range entries {
		items.PushBack(&entries[i])
	}
}

func bench_search(items *list.List, entries []entry, out []*uint64) (time.Duration, bool) {
	var node *list.Element

	var start time.Time = bench.Start()

	for i := range entries {
		node = find(items, &entries[i])
		if node == nil {
			return 0, false
		}

		out[i] = &node.Value.(*entry).value
	}

	return bench.Elapsed(start), true
}

func drain(items *list.List, entries []entry) bool {
	var node *list.Element

	for i := range entries {
		node = find(items, &entries[i])
		if node == nil {
			return false
		}

		items.Remove(node)
	}

	return true
}

func bench_remove(items *list.List, entries []entry) (time.Duration, bool) {
	var start time.Time = bench.Start()

	if !drain(items, entries) {
		return 0, false
	}

	return bench.Elapsed(start), items.Len() == 0
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var search bool = op == "search"
	var remove bool = op == "remove"

	var entries []entry = bench.NewArray[entry](count)
	var queries []entry = bench.NewArray[entry](capacity)
	var out []*uint64 = bench.NewArray[*uint64](capacity)

	var batch []entry
	var items *list.List

	var duration time.Duration
	var ok bool

	if (!search && !remove) || count%capacity != 0 {
		return 0, 0, false
	}

	// # FOUR KEY LENGTHS PER LEADING BYTE #

	for i := range entries {
		entries[i].key[0] = byte((i % capacity) / BENCH_KEY_SIZES)
		entries[i].key_s = 1 << (i % BENCH_KEY_SIZES)
		entries[i].value = uint64(i + 1)
	}

	// # SEPARATE QUERY KEYS FOR EACH BATCH #

	for base := 0; base < count; base += capacity {
		batch = entries[base : base+capacity]
		copy(queries, batch)
		clear(out)

		items = list.New()
		fill(items, batch)
		if items.Len() != capacity {
			return 0, 0, false
		}

		// # REMOVE OR SEARCH IN INSERTION ORDER #

		if search {
			duration, ok = bench_search(items, queries, out)
		} else {
			duration, ok = bench_remove(items, queries)
		}
		if !ok {
			return 0, 0, false
		}

		elapsed += duration

		// # MISSING KEYS AFTER REMOVAL OR ORIGINAL VALUES #

		if remove {
			for i := range queries {
				if find(items, &queries[i]) != nil {
					return 0, 0, false
				}
			}
		}

		for i := range batch {
			if !remove && (out[i] == nil || *out[i] != batch[i].value) {
				return 0, 0, false
			}

			checksum += batch[i].value
		}
	}

	return elapsed, checksum, true
}

func main() {
	bench.Run(bench_run)
}
