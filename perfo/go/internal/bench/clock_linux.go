//go:build linux

package bench

import (
	"log/slog"
	"os"
	"syscall"
	"time"
)

var m_before syscall.Rusage
var m_minor, m_major int64
var m_batches int

func Start() time.Time {
	var err error = syscall.Getrusage(syscall.RUSAGE_SELF, &m_before)
	if err != nil {
		slog.Error("getrusage failed", "error", err)
		os.Exit(EXIT_FAILURE)
	}

	return time.Now()
}

func Elapsed(start time.Time) time.Duration {
	var elapsed time.Duration = time.Since(start)

	var after syscall.Rusage
	var err error = syscall.Getrusage(syscall.RUSAGE_SELF, &after)
	if err != nil {
		slog.Error("getrusage failed", "error", err)
		os.Exit(EXIT_FAILURE)
	}

	m_minor += int64(after.Minflt - m_before.Minflt)
	m_major += int64(after.Majflt - m_before.Majflt)
	m_batches++

	return elapsed
}
