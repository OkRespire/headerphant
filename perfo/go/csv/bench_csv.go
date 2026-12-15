package main

import (
	"bufio"
	"bytes"
	"encoding/csv"
	"io"
	"os"
	"strings"
	"time"

	"headerphant/perfo/go/internal/bench"
)

var m_names = []string{"alpha", "beta", "gamma", "delta"}

//go:noinline
func new_reader(file *os.File, count int) *csv.Reader {
	var data []byte
	var err error

	data, err = io.ReadAll(file)
	if err != nil || bytes.Count(data, []byte{'\n'}) != count {
		return nil
	}

	return csv.NewReader(bytes.NewReader(data))
}

//go:noinline
func new_writer(file *os.File) *csv.Writer {
	return csv.NewWriter(file)
}

func bench_parse(reader *csv.Reader, rows [][]string) (time.Duration, bool) {
	var err error

	var start time.Time = bench.Start()

	for i := range rows {
		rows[i], err = reader.Read()
		if err != nil || rows[i] == nil {
			return 0, false
		}
	}

	return bench.Elapsed(start), true
}

func bench_serialize(writer *csv.Writer, fields []string, count int) (time.Duration, bool) {
	var err error

	var start time.Time = bench.Start()

	for i := 0; i < count; i++ {
		err = writer.Write(fields)
		if err != nil {
			return 0, false
		}

		writer.Flush()
		if writer.Error() != nil {
			return 0, false
		}
	}

	return bench.Elapsed(start), true
}

func validate(file *os.File, parse bool, rows [][]string, names []string, count, capacity int) (uint64, bool) {
	var checksum uint64

	var reader *bufio.Reader
	var buff string
	var err error

	_, err = file.Seek(0, io.SeekStart)
	if err != nil {
		return 0, false
	}

	reader = bufio.NewReader(file)

	for i := 0; i < count; i++ {
		if parse {
			if len(rows[i]) != len(names) {
				return 0, false
			}

			for j := range names {
				if rows[i][j] != names[j] {
					return 0, false
				}
			}
		} else {
			buff, err = reader.ReadString('\n')
			if err != nil || len(buff) > capacity || buff != "alpha,beta,gamma,delta\n" {
				return 0, false
			}
		}

		checksum++
	}

	if !parse {
		_, err = reader.ReadByte()
		return checksum, err == io.EOF
	}

	return checksum, true
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64
	var ok bool

	var parse bool = op == "parse"
	var name string = os.Getenv("BENCH_OUTPUT")

	var file *os.File
	var err error

	var reader *csv.Reader
	var rows [][]string
	var fields []string

	if parse {
		name = os.Getenv("BENCH_FILE")
	}

	if name == "" || (!parse && op != "serialize") {
		return 0, 0, false
	}

	// # ROW STORAGE FOR PARSING OR FIXED FIELDS FOR WRITING #

	if parse {
		rows = bench.NewArray[[]string](count)
		clear(rows)

		file, err = os.Open(name)
	} else {
		fields = bench.NewArray[string](len(m_names))

		for i := range m_names {
			fields[i] = strings.Clone(m_names[i])
		}

		file, err = os.Create(name)
	}
	if err != nil {
		return 0, 0, false
	}
	defer file.Close()

	// # PARSE PRELOADED ROWS OR FLUSH EACH WRITTEN ROW #

	if parse {
		reader = new_reader(file, count)
		if reader == nil {
			return 0, 0, false
		}

		elapsed, ok = bench_parse(reader, rows)
	} else {
		elapsed, ok = bench_serialize(new_writer(file), fields, count)
	}
	if !ok {
		return 0, 0, false
	}

	// # FIELD VALUES AND SERIALIZED ROW BOUNDARIES #

	checksum, ok = validate(file, parse, rows, m_names, count, capacity)
	return elapsed, checksum, ok
}

func main() {
	bench.Run(bench_run)
}
