package bench

import (
	"bufio"
	"fmt"
	"log"
	"log/slog"
	"os"
	"strconv"
	"strings"
	"time"
)

const INDEX_MULTIPLIER = 1664525
const INDEX_INCREMENT = 1013904223
const EXIT_FAILURE = 1

type Workload func(op string, count, capacity int) (time.Duration, uint64, bool)

//go:noinline
func NewArray[T any](count int) []T {
	return make([]T, count)
}

//go:noinline
func NewSlice[T any](capacity int) *[]T {
	var items = make([]T, 0, capacity)

	return &items
}

func bench_sample(bench_run Workload, args []string, batch bool) {
	const ELEMENT_BYTES = strconv.IntSize / 8
	const ARG_COUNT = 4

	var elapsed time.Duration
	var checksum uint64

	var op string
	var count, rounds, capacity int
	var err error

	var duration time.Duration
	var result uint64
	var ok bool

	if len(args) != ARG_COUNT {
		slog.Error("expected operation count rounds capacity")
		os.Exit(EXIT_FAILURE)
	}

	op = args[0]
	count, err = strconv.Atoi(args[1])
	if err != nil || count <= 0 || count&(count-1) != 0 {
		slog.Error("count must be a positive power of two", "count", args[1])
		os.Exit(EXIT_FAILURE)
	}

	rounds, err = strconv.Atoi(args[2])
	if err != nil || rounds <= 0 {
		slog.Error("rounds must be positive", "rounds", args[2])
		os.Exit(EXIT_FAILURE)
	}

	capacity, err = strconv.Atoi(args[3])
	if err != nil || capacity <= 0 {
		slog.Error("capacity must be positive", "capacity", args[3])
		os.Exit(EXIT_FAILURE)
	}

	// # FRESH FIXTURES EACH ROUND WITH ONE TOTAL PER SAMPLE #

	m_batches, m_minor, m_major = 0, 0, 0

	for round := 0; round < rounds; round++ {
		duration, result, ok = bench_run(op, count, capacity)
		if !ok {
			slog.Error("operation or validation failed", "program", os.Args[0], "operation", op)
			os.Exit(EXIT_FAILURE)
		}

		elapsed += duration
		checksum += result
	}

	if batch {
		fmt.Printf("%d %d %d %d %d %d\n", elapsed.Nanoseconds(), checksum, ELEMENT_BYTES, m_batches, m_minor, m_major)
	} else {
		fmt.Printf("%d %d %d\n", elapsed.Nanoseconds(), checksum, ELEMENT_BYTES)
	}
}

func Run(bench_run Workload) {
	var input *bufio.Scanner
	var err error

	log.SetFlags(log.Ltime)

	// # SINGLE SAMPLE FROM COMMAND-LINE ARGUMENTS #

	if len(os.Args) != 2 || os.Args[1] != "--batch" {
		bench_sample(bench_run, os.Args[1:], false)
		return
	}

	// # REUSE THE WORKER ACROSS BENCHMARK REQUESTS #

	input = bufio.NewScanner(os.Stdin)

	for input.Scan() {
		bench_sample(bench_run, strings.Fields(input.Text()), true)
	}

	err = input.Err()
	if err != nil {
		slog.Error("reading benchmark input failed", "error", err)
		os.Exit(EXIT_FAILURE)
	}
}
