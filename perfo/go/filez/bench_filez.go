package main

import (
	"bufio"
	"io"
	"os"
	"strings"
	"time"

	"headerphant/perfo/go/internal/bench"
)

const LINE = "alpha,beta,gamma,delta\n"
const BENCH_FILE_BUFF = 4096

//go:noinline
func new_reader(file *os.File) *bufio.Reader {
	return bufio.NewReaderSize(file, BENCH_FILE_BUFF)
}

//go:noinline
func new_writer(file *os.File) *bufio.Writer {
	return bufio.NewWriterSize(file, BENCH_FILE_BUFF)
}

func bench_read_all(file *os.File, reader *bufio.Reader) (time.Duration, []string, error) {
	var lines *[]string = bench.NewSlice[string](0)
	var err error

	var line string

	var start time.Time = bench.Start()

	*lines = make([]string, 0, 1)

	for true {
		line, err = reader.ReadString('\n')
		if err == io.EOF && len(line) == 0 {
			break
		}

		if err != nil {
			return 0, nil, err
		}

		*lines = append(*lines, line)
	}

	_, err = file.Seek(0, io.SeekStart)
	if err != nil {
		return 0, nil, err
	}

	reader.Reset(file)

	return bench.Elapsed(start), *lines, nil
}

func bench_write(writer *bufio.Writer, line string, count int) (time.Duration, error) {
	var err error

	var start time.Time = bench.Start()

	for i := 0; i < count; i++ {
		_, err = writer.WriteString(line)
		if err != nil {
			return 0, err
		}
	}

	err = writer.Flush()
	if err != nil {
		return 0, err
	}

	return bench.Elapsed(start), nil
}

func bench_read_line(reader *bufio.Reader, lines []string) (time.Duration, error) {
	var err error

	var start time.Time = bench.Start()

	for i := range lines {
		lines[i], err = reader.ReadString('\n')
		if err != nil {
			return 0, err
		}
	}

	return bench.Elapsed(start), nil
}

func validate(file *os.File, write bool, text string, lines []string, count int) (uint64, bool) {
	var checksum uint64

	var reader *bufio.Reader
	var buff string
	var err error

	if !write && len(lines) != count {
		return 0, false
	}

	if write {
		_, err = file.Seek(0, io.SeekStart)
		if err != nil {
			return 0, false
		}

		reader = bufio.NewReader(file)
	}

	for i := 0; i < count; i++ {
		if write {
			buff, err = reader.ReadString('\n')
			if err != nil || buff != text {
				return 0, false
			}
		} else if lines[i] != text {
			return 0, false
		}

		checksum++
	}

	if write {
		_, err = reader.ReadByte()
		return checksum, err == io.EOF
	}

	return checksum, true
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64
	var ok bool

	var write bool = op == "write"
	var read_all bool = op == "read_all"

	var path string = os.Getenv("BENCH_FILE")
	var file *os.File
	var lines []string
	var err error

	if write {
		path = os.Getenv("BENCH_OUTPUT")
	}

	if path == "" || capacity != len(LINE) || (!write && !read_all && op != "read_line") {
		return 0, 0, false
	}

	if write {
		file, err = os.Create(path)
	} else {
		file, err = os.Open(path)
	}
	if err != nil {
		return 0, 0, false
	}
	defer file.Close()

	// # BULK READ, BUFFERED WRITE OR LINE-BY-LINE READ #

	if read_all {
		elapsed, lines, err = bench_read_all(file, new_reader(file))
	} else if write {
		elapsed, err = bench_write(new_writer(file), strings.Clone(LINE), count)
	} else {
		lines = bench.NewArray[string](count)
		clear(lines)

		elapsed, err = bench_read_line(new_reader(file), lines)
	}
	if err != nil {
		return 0, 0, false
	}

	// # EXACT LINE COUNT AND TRAILING NEWLINES #

	checksum, ok = validate(file, write, LINE, lines, count)
	return elapsed, checksum, ok
}

func main() {
	bench.Run(bench_run)
}
