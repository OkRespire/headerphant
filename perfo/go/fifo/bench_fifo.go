package main

import (
	"time"

	"headerphant/perfo/go/internal/bench"
)

func bench_push(q *[]uint64, values []uint64) (time.Duration, bool) {
	var elapsed time.Duration

	var start time.Time = bench.Start()

	for i := range values {
		*q = append(*q, values[i])
	}

	elapsed = bench.Elapsed(start)

	return elapsed, len(*q) == len(values)
}

func drain(q *[]uint64, out []uint64) {
	for i := range out {
		out[i] = (*q)[0]
		*q = (*q)[1:]
	}
}

func bench_pop(q *[]uint64, values, out []uint64) (time.Duration, bool) {
	var start time.Time

	for i := range values {
		*q = append(*q, values[i])
	}

	if len(*q) != len(values) {
		return 0, false
	}

	// # POP FROM A PREFILLED QUEUE #

	start = bench.Start()

	drain(q, out)

	return bench.Elapsed(start), true
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64
	var ok bool

	var pop bool = op == "pop"

	var values []uint64 = bench.NewArray[uint64](count)
	var out []uint64 = bench.NewArray[uint64](count)

	var q *[]uint64 = bench.NewSlice[uint64](capacity)

	if !pop && op != "push" {
		return 0, 0, false
	}

	for i := range values {
		values[i] = uint64(i + 1)
	}

	clear(out)
	clear((*q)[:capacity])

	// # PUSH OR POP WITH THE OPPOSITE OPERATION OUTSIDE TIMING #

	if pop {
		elapsed, ok = bench_pop(q, values, out)
	} else {
		elapsed, ok = bench_push(q, values)
	}

	if !ok {
		return 0, 0, false
	}

	// # EMPTY QUEUE AND FIFO ORDER AFTER DRAINING #

	if !pop {
		drain(q, out)
	}

	if len(*q) != 0 {
		return 0, 0, false
	}

	for i := range out {
		if out[i] != values[i] {
			return 0, 0, false
		}

		checksum += out[i]
	}

	return elapsed, checksum, true
}

func main() {
	bench.Run(bench_run)
}
