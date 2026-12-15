"""Local Unix stream operations."""

import os
import socket

from . import bench

BENCH_SOCKET_BATCH = 16


def connect_batch(server, path, clients):
	batch = len(clients)

	# CLIENT CREATION AND UNIX SOCKET CONNECTION #

	start = bench.start()

	for i in range(batch):
		clients[i] = socket.socket(socket.AF_UNIX)
		clients[i].connect(path)

	elapsed = bench.elapsed(start)

	# DRAIN THE LISTEN BACKLOG AFTER TIMING #

	for _ in range(batch):
		peer, _ = server.accept()
		peer.close()

	for i in range(batch):
		clients[i].close()
		clients[i] = None

	return elapsed


def connect_batches(server, path, count):
	elapsed = checksum = 0

	batch = min(count, BENCH_SOCKET_BATCH)
	clients = [None] * batch

	for _ in range(0, count, batch):
		elapsed += connect_batch(server, path, clients)
		checksum += batch

	return elapsed, checksum


def bench_connect(count):
	path = os.getenv("BENCH_OUTPUT")
	if not path:
		return 0, None

	with socket.socket(socket.AF_UNIX) as server:
		server.bind(path)

		try:
			server.listen(BENCH_SOCKET_BATCH)
			return connect_batches(server, path, count)
		finally:
			os.unlink(path)


def recv_batches(client, peer, count, capacity):
	elapsed = checksum = 0

	batch = min(count, BENCH_SOCKET_BATCH)

	data = b"x" * (batch * capacity)
	buff = memoryview(bytearray(len(data)))
	packets = [None] * batch
	lengths = [0] * batch

	# SEPARATE BUFFER REGION FOR EACH RECEIVE #

	for i in range(batch):
		packets[i] = buff[i * capacity:(i + 1) * capacity]

	for _ in range(0, count, batch):
		tx_len = peer.send(data, socket.MSG_DONTWAIT)
		if tx_len != len(data):
			return elapsed, None

		# RECEIVE A FULL BATCH OF PREQUEUED DATA #

		start = bench.start()

		for i in range(batch):
			lengths[i] = client.recv_into(packets[i])

		elapsed += bench.elapsed(start)

		# LENGTH AND CONTENTS OF EACH RECEIVE #

		for i in range(batch):
			if lengths[i] != capacity or packets[i] != data[:capacity]:
				return elapsed, None

			checksum += 1

	return elapsed, checksum


def bench_recv(count, capacity):
	client, peer = socket.socketpair()
	with client, peer:
		return recv_batches(client, peer, count, capacity)


def bench_run(op: str, count: int, capacity: int):
	if op == "connect":
		return bench_connect(count)

	if op == "recv":
		return bench_recv(count, capacity)

	return 0, None


if __name__ == "__main__":
	bench.run(bench_run)
