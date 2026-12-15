package main

import (
	"bytes"
	"net"
	"os"
	"syscall"
	"time"

	"headerphant/perfo/go/internal/bench"
)

const SOCKET_BATCH = 16

func connect_batch(server *net.UnixListener, addr *net.UnixAddr, clients []*net.UnixConn) (time.Duration, bool) {
	var elapsed time.Duration

	var batch int = len(clients)
	var peer *net.UnixConn
	var err error

	// # CLIENT CREATION AND UNIX SOCKET CONNECTION #

	var start time.Time = bench.Start()

	for i := 0; i < batch; i++ {
		clients[i], err = net.DialUnix("unix", nil, addr)
		if err != nil {
			goto CONNECT_BATCH_TEARDOWN
		}
	}

	elapsed = bench.Elapsed(start)

	// # DRAIN THE LISTEN BACKLOG AFTER TIMING #

	for i := 0; i < batch; i++ {
		peer, err = server.AcceptUnix()
		if err != nil {
			goto CONNECT_BATCH_TEARDOWN
		}

		peer.Close()
	}

CONNECT_BATCH_TEARDOWN:
	for i := 0; i < batch && clients[i] != nil; i++ {
		clients[i].Close()
		clients[i] = nil
	}

	return elapsed, err == nil
}

func connect_batches(server *net.UnixListener, addr *net.UnixAddr, count int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var batch int = min(count, SOCKET_BATCH)
	var clients []*net.UnixConn = bench.NewArray[*net.UnixConn](batch)

	var duration time.Duration
	var ok bool

	clear(clients)

	for base := 0; base < count; base += batch {
		duration, ok = connect_batch(server, addr, clients)
		if !ok {
			return 0, 0, false
		}

		elapsed += duration
		checksum += uint64(batch)
	}

	return elapsed, checksum, true
}

func bench_connect(count int) (time.Duration, uint64, bool) {
	var addr = net.UnixAddr{Name: os.Getenv("BENCH_OUTPUT"), Net: "unix"}
	var server *net.UnixListener
	var err error

	if addr.Name == "" {
		return 0, 0, false
	}

	server, err = net.ListenUnix("unix", &addr)
	if err != nil {
		return 0, 0, false
	}
	defer server.Close()

	return connect_batches(server, &addr, count)
}

func recv_batches(client net.Conn, peer, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var batch int = min(count, SOCKET_BATCH)

	var data []byte = bytes.Repeat([]byte{'x'}, batch*capacity)
	var buff []byte = bench.NewArray[byte](len(data))
	var packets [][]byte = bench.NewArray[[]byte](batch)
	var lengths []int = bench.NewArray[int](batch)

	var tx_len int
	var err error

	var start time.Time

	clear(buff)
	clear(lengths)

	// # SEPARATE BUFFER REGION FOR EACH RECEIVE #

	for i := range packets {
		packets[i] = buff[i*capacity : (i+1)*capacity]
	}

	for base := 0; base < count; base += batch {
		tx_len, err = syscall.SendmsgN(peer, data, nil, nil, syscall.MSG_DONTWAIT)
		if err != nil || tx_len != len(data) {
			return 0, 0, false
		}

		// # RECEIVE A FULL BATCH OF PREQUEUED DATA #

		start = bench.Start()

		for i := 0; i < batch; i++ {
			lengths[i], err = client.Read(packets[i])
			if err != nil {
				return 0, 0, false
			}
		}

		elapsed += bench.Elapsed(start)

		// # LENGTH AND CONTENTS OF EACH RECEIVE #

		for i := 0; i < batch; i++ {
			if lengths[i] != capacity || !bytes.Equal(packets[i], data[:capacity]) {
				return 0, 0, false
			}

			checksum++
		}
	}

	return elapsed, checksum, true
}

func bench_recv(count, capacity int) (time.Duration, uint64, bool) {
	var pair [2]int
	var file *os.File
	var client net.Conn
	var err error

	pair, err = syscall.Socketpair(syscall.AF_UNIX, syscall.SOCK_STREAM, 0)
	if err != nil {
		return 0, 0, false
	}
	defer syscall.Close(pair[1])

	file = os.NewFile(uintptr(pair[0]), "client")
	client, err = net.FileConn(file)
	file.Close()
	if err != nil {
		return 0, 0, false
	}
	defer client.Close()

	return recv_batches(client, pair[1], count, capacity)
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	if op == "connect" {
		return bench_connect(count)
	}

	if op == "recv" {
		return bench_recv(count, capacity)
	}

	return 0, 0, false
}

func main() {
	bench.Run(bench_run)
}
