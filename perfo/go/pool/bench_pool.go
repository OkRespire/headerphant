package main

import (
	"sync"
	"time"

	"headerphant/perfo/go/internal/bench"
)

func acquire(pool *sync.Pool, slots []*uint64) bool {
	var ok bool

	for i := range slots {
		slots[i], ok = pool.Get().(*uint64)
		if !ok {
			return false
		}
	}

	return true
}

func release_slots(pool *sync.Pool, slots []*uint64) {
	for i := range slots {
		pool.Put(slots[i])
	}
}

func bench_release(pool *sync.Pool, slots []*uint64) (time.Duration, bool) {
	var elapsed time.Duration

	var start time.Time = bench.Start()

	release_slots(pool, slots)

	elapsed = bench.Elapsed(start)

	return elapsed, acquire(pool, slots)
}

func bench_reuse(pool *sync.Pool, slots []*uint64) (time.Duration, bool) {
	var start time.Time

	release_slots(pool, slots)

	start = bench.Start()

	if !acquire(pool, slots) {
		return 0, false
	}

	return bench.Elapsed(start), true
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var release bool = op == "release"

	var slots []*uint64 = bench.NewArray[*uint64](capacity)
	var storage []uint64
	var pool *sync.Pool

	var duration time.Duration
	var ok bool

	if (!release && op != "reuse") || count%capacity != 0 {
		return 0, 0, false
	}

	// # FRESH POOL FOR EACH BATCH #

	for base := 0; base < count; base += capacity {
		pool = new(sync.Pool)
		storage = bench.NewArray[uint64](capacity)

		// # WARM EVERY SLOT BEFORE TIMING #

		for i := range slots {
			slots[i] = &storage[i]
			*slots[i] = uint64(i)
		}

		release_slots(pool, slots)

		if !acquire(pool, slots) {
			return 0, 0, false
		}

		// # RELEASE LIVE SLOTS OR REUSE RELEASED SLOTS #

		if release {
			duration, ok = bench_release(pool, slots)
		} else {
			duration, ok = bench_reuse(pool, slots)
		}
		if !ok {
			return 0, 0, false
		}

		elapsed += duration

		// # DISTINCT WRITABLE SLOTS AFTER REACQUISITION #

		for i := range slots {
			*slots[i] = uint64(i)
		}

		for i := range slots {
			if *slots[i] != uint64(i) {
				return 0, 0, false
			}

			checksum++
		}
	}

	return elapsed, checksum, true
}

func main() {
	bench.Run(bench_run)
}
