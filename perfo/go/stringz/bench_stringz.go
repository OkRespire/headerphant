package main

import (
	"strings"
	"time"

	"headerphant/perfo/go/internal/bench"
)

const BENCH_FIELDS = 3

type sample struct {
	text, other string
	fields      [BENCH_FIELDS]string
}

type reject struct {
	bytes  string
	offset int
}

func bench_compare(inputs []*sample, out []bool) time.Duration {
	var start time.Time = bench.Start()

	for i := range inputs {
		out[i] = strings.Compare(inputs[i].text, inputs[i].other) < 0
	}

	return bench.Elapsed(start)
}

func bench_find_byte(inputs []*sample, out []int) time.Duration {
	var start time.Time = bench.Start()

	for i := range inputs {
		out[i] = strings.IndexByte(inputs[i].text, '|')
	}

	return bench.Elapsed(start)
}

func bench_find_substring(inputs []*sample, out []int, needle string) time.Duration {
	var start time.Time = bench.Start()

	for i := range inputs {
		out[i] = strings.Index(inputs[i].text, needle)
	}

	return bench.Elapsed(start)
}

func bench_cspn(inputs []*sample, out []int) time.Duration {
	var start time.Time = bench.Start()

	for i := range inputs {
		out[i] = strings.IndexAny(inputs[i].text, inputs[i].other)
	}

	return bench.Elapsed(start)
}

func bench_concat(inputs []*sample, out []string, end string) time.Duration {
	var start time.Time = bench.Start()

	for i := range inputs {
		out[i] = inputs[i].fields[0] + end
	}

	return bench.Elapsed(start)
}

func bench_split(inputs []*sample, out [][]string) time.Duration {
	var start time.Time = bench.Start()

	for i := range inputs {
		out[i] = strings.Split(inputs[i].text, "|")
	}

	return bench.Elapsed(start)
}

func bench_join(inputs []*sample, out []string, sep string) time.Duration {
	var start time.Time = bench.Start()

	for i := range inputs {
		out[i] = strings.Join(inputs[i].fields[:], sep)
	}

	return bench.Elapsed(start)
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var compare bool = op == "compare"
	var find_byte bool = op == "find_byte"
	var find_substring bool = op == "find_substring"
	var cspn bool = op == "cspn"
	var concat bool = op == "concat"
	var split bool = op == "split"

	const SEP, END, NEEDLE = "|", "|bc|de", "|bc"
	const MIDDLE, LAST = "bc", "de"

	var rejects = [...]reject{
		{"|", 0},
		{"cb", 1},
		{"xyzc", 2},
		{"de012345", 4},
		{"0123456789ABCDEe", 5},
		{"0123456789ABCDEFGHIJKLMNOPQRSTU|", 0},
		{"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZfghijklmnopqrstuvwxyz:;,.?@c", 2},
	}

	var sample_count int = capacity
	var samples []sample
	var inputs []*sample

	var less []bool
	var indices []int
	var rows [][]string
	var texts []string

	if cspn {
		sample_count *= len(rejects)
	}

	samples = bench.NewArray[sample](sample_count)
	inputs = bench.NewArray[*sample](count)

	// # THREE FIELDS WITH A VARIABLE-LENGTH PREFIX #

	for i := range samples {
		samples[i].fields = [BENCH_FIELDS]string{strings.Repeat("a", i%capacity+1), MIDDLE, LAST}
		samples[i].text = samples[i].fields[0] + END

		// # ROTATING REJECT SETS OR A LAST-BYTE MISMATCH #

		if cspn {
			samples[i].other = rejects[i%len(rejects)].bytes
		} else {
			samples[i].other = samples[i].text[:len(samples[i].text)-1] + "f"
		}
	}

	for i := range inputs {
		inputs[i] = &samples[i%sample_count]
	}

	// # ONE RESULT PER INPUT IN THE TIMED BATCH #

	if compare {
		less = bench.NewArray[bool](count)
		clear(less)

		elapsed = bench_compare(inputs, less)
	} else if find_byte || find_substring || cspn {
		indices = bench.NewArray[int](count)
		clear(indices)

		if find_byte {
			elapsed = bench_find_byte(inputs, indices)
		} else if find_substring {
			elapsed = bench_find_substring(inputs, indices, NEEDLE)
		} else {
			elapsed = bench_cspn(inputs, indices)
		}
	} else if split {
		rows = bench.NewArray[[]string](count)
		clear(rows)

		elapsed = bench_split(inputs, rows)
	} else if concat || op == "join" {
		texts = bench.NewArray[string](count)
		clear(texts)

		if concat {
			elapsed = bench_concat(inputs, texts, END)
		} else {
			elapsed = bench_join(inputs, texts, SEP)
		}
	} else {
		return 0, 0, false
	}

	// # COMPARISON ORDER, MATCH OFFSETS AND FIELD CONTENTS #

	for i := range inputs {
		if compare {
			if !less[i] {
				return 0, 0, false
			}
		} else if cspn {
			if indices[i] != i%capacity+1+rejects[i%len(rejects)].offset {
				return 0, 0, false
			}
		} else if find_byte || find_substring {
			if indices[i] != i%capacity+1 {
				return 0, 0, false
			}
		} else if split {
			if len(rows[i]) != BENCH_FIELDS {
				return 0, 0, false
			}

			for j := 0; j < BENCH_FIELDS; j++ {
				if rows[i][j] != inputs[i].fields[j] {
					return 0, 0, false
				}
			}
		} else if texts[i] != inputs[i].text {
			return 0, 0, false
		}

		checksum++
	}

	return elapsed, checksum, true
}

func main() {
	bench.Run(bench_run)
}
