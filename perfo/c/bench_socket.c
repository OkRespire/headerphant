#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>

#include <sys/socket.h>

#include "bench.h"
#include "socket.h"

enum { BENCH_SOCKET_BATCH = 16 };

static bool connect_batch(const int server, char *const path, socket_t **const clients, const size_t batch,
	uint64_t *const elapsed) {
	bool ret = false;

	int status, peer;

	// # CLIENT CREATION AND UNIX SOCKET CONNECTION #

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < batch; i++) {
		clients[i] = socket_client_init(SOCKET_TYPE_UNIX, path, 0U, true);
		if (clients[i] == NULL || clients[i]->err != SOCKET_ERR_OK) {
			goto CONNECT_BATCH_TEARDOWN;
		}

		do {
			status = socket_client_connect(clients[i]);
		} while (status == -1 && errno == EINTR);
		if (status == -1) {
			goto CONNECT_BATCH_TEARDOWN;
		}
	}

	*elapsed += bench_elapsed(start);

	// # DRAIN THE LISTEN BACKLOG AFTER TIMING #

	for (size_t i = 0U; i < batch; i++) {
		do {
			peer = accept(server, NULL, NULL);
		} while (peer == -1 && errno == EINTR);
		if (peer == -1) {
			goto CONNECT_BATCH_TEARDOWN;
		}

		close(peer);
	}

	ret = true;

CONNECT_BATCH_TEARDOWN:
	for (size_t i = 0U; i < batch && clients[i] != NULL; i++) {
		if (clients[i]->my_fd >= 0) {
			close(clients[i]->my_fd);
		}

		free(clients[i]);
		clients[i] = NULL;
	}

	return ret;
}

static bool connect_batches(const int server, char *const path, const size_t count,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const size_t batch = count < BENCH_SOCKET_BATCH
		? count
		: BENCH_SOCKET_BATCH;
	socket_t **const clients = (socket_t **)calloc(batch, sizeof(*clients));

	if (clients == NULL) {
		return false;
	}

	bench_zero(clients, batch * sizeof(*clients));

	for (size_t base = 0U; base < count; base += batch) {
		if (!connect_batch(server, path, clients, batch, elapsed)) {
			free(clients);
			return false;
		}

		*checksum += (uint64_t)batch;
	}

	free(clients);
	return true;
}

static bool bench_connect(const size_t count, uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false, bound = false;

	char *const path = getenv("BENCH_OUTPUT");
	struct sockaddr_un addr = { .sun_family = AF_UNIX };

	const int server = socket(AF_UNIX, SOCK_STREAM, 0);
	int status;

	if (server == -1) {
		return false;
	}

	if (path == NULL || strlen(path) >= ADDR_LEN || strlen(path) >= sizeof(addr.sun_path)) {
		goto CONNECT_BENCH_TEARDOWN;
	}

	strcpy(addr.sun_path, path);

	do {
		status = bind(server, (const struct sockaddr *)&addr, (socklen_t)sizeof(addr));
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto CONNECT_BENCH_TEARDOWN;
	}

	bound = true;

	do {
		status = listen(server, BENCH_SOCKET_BATCH);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto CONNECT_BENCH_TEARDOWN;
	}

	ret = connect_batches(server, path, count, elapsed, checksum);

CONNECT_BENCH_TEARDOWN:
	close(server);

	if (bound && unlink(path) == -1) {
		return false;
	}

	return ret;
}

static bool recv_batches(socket_t *const client, const int peer, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	const size_t batch = count < BENCH_SOCKET_BATCH
		? count
		: BENCH_SOCKET_BATCH;

	char *const data = (char *)calloc(batch, capacity);
	char *const buff = (char *)calloc(batch, capacity);
	char **const packets = (char **)calloc(batch, sizeof(*packets));
	ssize_t *const lengths = (ssize_t *)calloc(batch, sizeof(*lengths));

	ssize_t tx_len;
	uint64_t start;

	if (data == NULL || buff == NULL || packets == NULL || lengths == NULL) {
		goto SOCKET_RECV_TEARDOWN;
	}

	memset(data, 'x', batch * capacity);
	bench_zero(buff, batch * capacity);
	bench_zero(lengths, batch * sizeof(*lengths));

	// # SEPARATE BUFFER REGION FOR EACH RECEIVE #

	for (size_t i = 0U; i < batch; i++) {
		packets[i] = buff + i * capacity;
	}

	for (size_t base = 0U; base < count; base += batch) {
		do {
			tx_len = send(peer, data, batch * capacity, MSG_DONTWAIT);
		} while (tx_len == -1 && errno == EINTR);
		if (tx_len != (ssize_t)(batch * capacity)) {
			goto SOCKET_RECV_TEARDOWN;
		}

		// # RECEIVE A FULL BATCH OF PREQUEUED DATA #

		start = bench_start();

		for (size_t i = 0U; i < batch; i++) {
			lengths[i] = socket_recv(client, packets[i], capacity);
			if (lengths[i] == -1) {
				goto SOCKET_RECV_TEARDOWN;
			}
		}

		*elapsed += bench_elapsed(start);

		// # LENGTH AND CONTENTS OF EACH RECEIVE #

		for (size_t i = 0U; i < batch; i++) {
			if (lengths[i] != (ssize_t)capacity || memcmp(packets[i], data, capacity) != 0) {
				goto SOCKET_RECV_TEARDOWN;
			}

			*checksum += 1U;
		}
	}

	ret = true;

SOCKET_RECV_TEARDOWN:
	free(lengths);
	free(packets);
	free(buff);
	free(data);
	return ret;
}

static bool bench_recv(const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret;

	static char path[] = "peer";

	socket_t *const client = socket_client_init(SOCKET_TYPE_UNIX, path, 0U, true);
	int pair[2], status;

	if (client == NULL) {
		return false;
	}

	if (client->my_fd >= 0) {
		close(client->my_fd);
	}

	if (client->err != SOCKET_ERR_OK) {
		free(client);
		return false;
	}

	do {
		status = socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		free(client);
		return false;
	}

	client->my_fd = pair[0];

	ret = recv_batches(client, pair[1], count, capacity, elapsed, checksum);

	close(pair[0]);
	close(pair[1]);
	free(client);
	return ret;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	if (strcmp(op, "connect") == 0) {
		return bench_connect(count, elapsed, checksum);
	}

	if (strcmp(op, "recv") == 0) {
		return bench_recv(count, capacity, elapsed, checksum);
	}

	return false;
}
