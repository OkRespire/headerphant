#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#include <arpa/inet.h>

#include <sys/socket.h>
#include <sys/un.h>

#include "socket.h"

enum { SOCKET_TEST_PORT = 0x1234U, SOCKET_TEST_BACKLOG = 1 };

typedef struct {
	const char *name;
	socket_type_e type;
	int family, kind;
} socket_case_t;

static bool invalid_ops(void) {
	const socket_type_e invalid = (socket_type_e)-1;
	static char loopback[] = "127.0.0.1";
	static char bad_ip[] = "127.0.0.256";
	static char empty_path[] = "";

	socket_t *sock;
	int status;

	// # UNSUPPORTED CLIENT SOCKET TYPE #

	printf("[HEADERPHANT] (socket): Checking unsupported socket types...");

	sock = socket_client_init(invalid, loopback, SOCKET_TEST_PORT, false);
	if (sock == NULL) {
		return false;
	}
	assert(sock->err == SOCKET_ERR_IVARG);
	assert(sock->my_fd == -1);
	assert(sock->i_am == SOCKET_PEER_CLIENT);

	// # CONNECT WITH AN UNSUPPORTED SOCKET TYPE #

	sock->err = SOCKET_ERR_OK;
	status = socket_client_connect(sock);
	assert(status == -1 && errno == EINVAL);
	assert(sock->err == SOCKET_ERR_IVARG);
	free(sock);
	sock = NULL;

	// # UNSUPPORTED SERVER SOCKET TYPE #

	sock = socket_server_init(invalid, 0U, SOCKET_TEST_BACKLOG, false);
	if (sock == NULL) {
		return false;
	}
	assert(sock->err == SOCKET_ERR_IVARG);
	assert(sock->my_fd == -1);
	assert(sock->i_am == SOCKET_PEER_SERVER);
	free(sock);
	sock = NULL;

	printf("PASS\n");

	// # MALFORMED IPV4 ADDRESS #

	printf("[HEADERPHANT] (socket): Checking malformed IPv4 addresses...");

	sock = socket_client_init(SOCKET_TYPE_TCP, bad_ip, SOCKET_TEST_PORT, false);
	if (sock == NULL) {
		return false;
	}
	assert(sock->err == SOCKET_ERR_PTON);
	assert(sock->my_fd == -1);
	free(sock);
	sock = NULL;

	printf("PASS\n");

	// # EMPTY UNIX CLIENT PATH #

	printf("[HEADERPHANT] (socket): Checking an empty Unix client path...");

	sock = socket_client_init(SOCKET_TYPE_UNIX, empty_path, 0U, false);
	if (sock == NULL) {
		return false;
	}
	assert(sock->err == SOCKET_ERR_IVARG);
	assert(sock->my_fd == -1);
	free(sock);
	sock = NULL;

	printf("PASS\n");

	// # MISSING UNIX SERVER PATH #

	printf("[HEADERPHANT] (socket): Checking a missing Unix server path...");

	sock = socket_server_init(SOCKET_TYPE_UNIX, 0U, SOCKET_TEST_BACKLOG, false);
	if (sock == NULL) {
		return false;
	}
	assert(sock->err == SOCKET_ERR_IVARG);
	assert(sock->my_fd == -1);

	printf("PASS\n");

	// # CONNECT WITH AN INVALID DESCRIPTOR #

	printf("[HEADERPHANT] (socket): Checking connect failures on invalid descriptors...");

	sock->s_type = SOCKET_TYPE_TCP;
	status = socket_client_connect(sock);
	assert(status == -1 && errno == EBADF);

	sock->s_type = SOCKET_TYPE_UNIX;
	status = socket_client_connect(sock);
	assert(status == -1 && errno == EBADF);

	free(sock);
	printf("PASS\n");
	return true;
}

static bool rx_ops(void) {
	bool ret = false;

	static const char data[] = {'a', '\0', 'b'};
	static char path[] = "peer";
	char buff[sizeof(data) + 1U];

	socket_t *const sock = socket_client_init(SOCKET_TYPE_UNIX, path, 0U, false);
	int pair[2], status;
	ssize_t rx_len, tx_len;

	if (sock == NULL) {
		return false;
	}
	if (sock->my_fd >= 0) {
		close(sock->my_fd);
		sock->my_fd = -1;
	}
	if (sock->err != SOCKET_ERR_OK) {
		free(sock);
		return false;
	}

	// # RECEIVE WITH AN INVALID DESCRIPTOR #

	printf("[HEADERPHANT] (socket): Checking receive on an invalid descriptor...");

	rx_len = socket_recv(sock, buff, sizeof(buff));
	assert(rx_len == -1 && errno == EBADF);
	assert(sock->err == SOCKET_ERR_FATAL);

	printf("PASS\n");

	// # NONBLOCKING RECEIVE WITHOUT PENDING DATA #

	printf("[HEADERPHANT] (socket): Checking nonblocking receive and recovery...");

	do {
		status = socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, pair);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		free(sock);
		return false;
	}

	sock->my_fd = pair[0];
	rx_len = socket_recv(sock, buff, sizeof(buff));
	assert(rx_len == -1 && (errno == EAGAIN || errno == EWOULDBLOCK));
	assert(sock->err == SOCKET_ERR_AGAIN);

	// # RECEIVE BINARY DATA AFTER EAGAIN #

	do {
		tx_len = send(pair[1], data, sizeof(data), 0);
	} while (tx_len == -1 && errno == EINTR);
	if (tx_len != (ssize_t)sizeof(data)) {
		goto SOCKET_RX_TEARDOWN;
	}

	rx_len = socket_recv(sock, buff, sizeof(buff));
	assert(rx_len == tx_len);
	assert(sock->err == SOCKET_ERR_OK);
	assert(memcmp(buff, data, sizeof(data)) == 0);

	printf("PASS\n");

	// # END OF STREAM AFTER PEER SHUTDOWN #

	printf("[HEADERPHANT] (socket): Checking stream EOF...");

	do {
		status = shutdown(pair[1], SHUT_WR);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto SOCKET_RX_TEARDOWN;
	}

	rx_len = socket_recv(sock, buff, sizeof(buff));
	assert(rx_len == 0);
	assert(sock->err == SOCKET_ERR_OK);

	printf("PASS\n");

	ret = true;

SOCKET_RX_TEARDOWN:
	close(pair[0]);
	close(pair[1]);
	free(sock);
	return ret;
}

static bool check_mode(const int fd, const bool blocking) {
	int flags;

	do {
		flags = fcntl(fd, F_GETFL);
	} while (flags == -1 && errno == EINTR);
	if (flags == -1) {
		return false;
	}

	assert(((flags & O_NONBLOCK) == 0) == blocking);
	return true;
}

static bool client_ops(const socket_case_t *const test, const char *const path, const bool blocking,
	const bool in_place) {
	bool ret = false;

	const char *const addr = test->family == AF_UNIX ? path : "127.0.0.1";
	char input[ADDR_LEN];

	socket_t storage = {0};
	socket_t *client = &storage;
	int kind, status;
	socklen_t len = (socklen_t)sizeof(kind);

	// # CLIENT ROLE AND SOCKET TYPE #

	printf("[HEADERPHANT] (socket): Checking %s %s client initialization %s...",
		blocking ? "blocking" : "nonblocking", test->name, in_place ? "in place" : "on the heap");

	strcpy(input, addr);
	if (in_place) {
		socket_client_pinit(client, test->type, input, SOCKET_TEST_PORT, blocking);
	} else {
		client = socket_client_init(test->type, input, SOCKET_TEST_PORT, blocking);
		if (client == NULL) {
			return false;
		}
	}

	assert(client->i_am == SOCKET_PEER_CLIENT);
	assert(client->s_type == test->type);
	if (client->err != SOCKET_ERR_OK) {
		printf("FAIL (err=%d)\n", client->err);
		goto SOCKET_CLIENT_TEARDOWN;
	}

	// # CLIENT OWNS ITS ADDRESS COPY #

	input[0] = '\0';
	assert(strcmp(client->addr, addr) == 0);

	// # CLIENT DESCRIPTOR MODE AND SOCKET KIND #

	assert(client->my_fd >= 0);
	if (!check_mode(client->my_fd, blocking)) {
		goto SOCKET_CLIENT_TEARDOWN;
	}

	do {
		status = getsockopt(client->my_fd, SOL_SOCKET, SO_TYPE, &kind, &len);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto SOCKET_CLIENT_TEARDOWN;
	}

	assert(kind == test->kind);

	// # UNIX PATH OR IPV4 LOOPBACK ADDRESS AND PORT #

	if (test->family == AF_UNIX) {
		assert(client->s_un.sun_family == AF_UNIX);
		assert(strcmp(client->s_un.sun_path, path) == 0);
	} else {
		assert(client->s_in.sin_family == AF_INET);
		assert(client->s_in.sin_addr.s_addr == htonl(INADDR_LOOPBACK));
		assert(ntohs(client->s_in.sin_port) == SOCKET_TEST_PORT);
	}

	printf("PASS\n");

	ret = true;

SOCKET_CLIENT_TEARDOWN:
	if (client->my_fd >= 0) {
		close(client->my_fd);
	}

	if (!in_place) {
		free(client);
	}
	return ret;
}

static bool server_ops(const socket_case_t *const test, const char *const path, const bool blocking) {
	bool ret = false;

	socket_t *const server = socket_server_init(test->type, 0U, SOCKET_TEST_BACKLOG, blocking);
	socket_t *client = NULL;

	struct sockaddr_storage addr = { .ss_family = AF_UNSPEC };
	socklen_t len = (socklen_t)sizeof(addr);
	int listening, status, peer;

	// # SERVER INITIALIZATION AND BLOCKING MODE #

	printf("[HEADERPHANT] (socket): Checking %s %s server binding and listen state...",
		blocking ? "blocking" : "nonblocking", test->name);

	if (server == NULL) {
		return false;
	}

	if (test->family == AF_UNIX) {
		// Only the in-place constructor accepts a path, via server->addr.
		assert(server->err == SOCKET_ERR_IVARG && server->my_fd == -1);
		strcpy(server->addr, path);
		socket_server_pinit(server, test->type, 0U, SOCKET_TEST_BACKLOG, blocking);
	}

	assert(server->i_am == SOCKET_PEER_SERVER);
	assert(server->s_type == test->type);
	if (server->err != SOCKET_ERR_OK) {
		printf("FAIL (err=%d)\n", server->err);
		goto SOCKET_SERVER_TEARDOWN;
	}

	assert(server->my_fd >= 0);
	if (!check_mode(server->my_fd, blocking)) {
		goto SOCKET_SERVER_TEARDOWN;
	}

	// # BOUND UNIX PATH OR ASSIGNED IPV4 PORT #

	do {
		status = getsockname(server->my_fd, (struct sockaddr *)&addr, &len);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto SOCKET_SERVER_TEARDOWN;
	}

	assert(addr.ss_family == test->family);
	if (test->family == AF_UNIX) {
		assert(strcmp(((const struct sockaddr_un *)&addr)->sun_path, path) == 0);
	} else {
		assert(((const struct sockaddr_in *)&addr)->sin_port != 0U);
	}

	// # ONLY STREAM SOCKETS LISTEN #

	len = (socklen_t)sizeof(listening);
	do {
		status = getsockopt(server->my_fd, SOL_SOCKET, SO_ACCEPTCONN, &listening, &len);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto SOCKET_SERVER_TEARDOWN;
	}

	assert((listening != 0) == (test->kind == SOCK_STREAM));

	printf("PASS\n");

	// # CONNECT AND ACCEPT A UNIX CLIENT #

	if (test->family == AF_UNIX) {
		printf("[HEADERPHANT] (socket): Connecting a Unix client to the initialized server...");

		client = socket_client_init(SOCKET_TYPE_UNIX, server->addr, 0U, blocking);
		if (client == NULL || client->err != SOCKET_ERR_OK || !check_mode(client->my_fd, blocking)) {
			goto SOCKET_SERVER_TEARDOWN;
		}

		do {
			status = socket_client_connect(client);
		} while (status == -1 && errno == EINTR);
		assert(status == 0);

		do {
			peer = accept(server->my_fd, NULL, NULL);
		} while (peer == -1 && errno == EINTR);
		if (peer == -1) {
			goto SOCKET_SERVER_TEARDOWN;
		}

		close(peer);

		printf("PASS\n");
	}

	ret = true;

SOCKET_SERVER_TEARDOWN:
	if (client != NULL && client->my_fd >= 0) {
		close(client->my_fd);
	}
	free(client);

	if (server->my_fd >= 0) {
		close(server->my_fd);
	}

	free(server);
	return ret;
}

static bool connect_ops(const socket_case_t *const test, char *const path) {
	bool ret = false;

	static char loopback[] = "127.0.0.1";
	char *const host = test->family == AF_UNIX ? path : loopback;
	socket_t *const client = socket_client_init(test->type, host, 0U, true);
	struct sockaddr *addr;
	struct sockaddr_storage peer = { .ss_family = AF_UNSPEC };
	socklen_t len, peer_len = (socklen_t)sizeof(peer);

	int server = -1, status;

	printf("[HEADERPHANT] (socket): Checking %s connect and peer address...", test->name);

	if (client == NULL) {
		return false;
	}
	if (client->err != SOCKET_ERR_OK) {
		goto SOCKET_CONNECT_TEARDOWN;
	}

	if (test->family == AF_UNIX) {
		addr = (struct sockaddr *)&client->s_un;
		len = (socklen_t)sizeof(client->s_un);
	} else {
		addr = (struct sockaddr *)&client->s_in;
		len = (socklen_t)sizeof(client->s_in);
	}

	server = socket(test->family, test->kind, 0);
	if (server == -1) {
		goto SOCKET_CONNECT_TEARDOWN;
	}

	do {
		status = bind(server, addr, len);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto SOCKET_CONNECT_TEARDOWN;
	}

	do {
		status = getsockname(server, addr, &len);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto SOCKET_CONNECT_TEARDOWN;
	}

	if (test->kind == SOCK_STREAM) {
		do {
			status = listen(server, SOCKET_TEST_BACKLOG);
		} while (status == -1 && errno == EINTR);
		if (status == -1) {
			goto SOCKET_CONNECT_TEARDOWN;
		}
	}

	// # CONNECT TO THE BOUND ENDPOINT #

	do {
		status = socket_client_connect(client);
	} while (status == -1 && errno == EINTR);
	assert(status == 0);

	// # PEER ADDRESS MATCHES THE BOUND ENDPOINT #

	do {
		status = getpeername(client->my_fd, (struct sockaddr *)&peer, &peer_len);
	} while (status == -1 && errno == EINTR);
	if (status == -1) {
		goto SOCKET_CONNECT_TEARDOWN;
	}

	assert(peer_len == len);
	assert(memcmp(&peer, addr, len) == 0);

	printf("PASS\n");

	ret = true;

SOCKET_CONNECT_TEARDOWN:
	if (client->my_fd >= 0) {
		close(client->my_fd);
	}
	free(client);

	if (server >= 0) {
		close(server);
	}

	if (test->family == AF_UNIX && unlink(path) == -1 && errno != ENOENT) {
		return false;
	}

	return ret;
}

int main(void) {
	bool ok = true;

	static const bool modes[] = {false, true};
	static const socket_case_t cases[] = {
		{ .name = "TCP", .type = SOCKET_TYPE_TCP, .family = AF_INET, .kind = SOCK_STREAM },
		{ .name = "UDP", .type = SOCKET_TYPE_UDP, .family = AF_INET, .kind = SOCK_DGRAM },
		{ .name = "Unix", .type = SOCKET_TYPE_UNIX, .family = AF_UNIX, .kind = SOCK_STREAM }
	};

	char dir[] = "socket-XXXXXX";
	char path[ADDR_LEN];

	if (!invalid_ops()) {
		perror("MAIN: invalid socket fixture");
		return EXIT_FAILURE;
	}

	if (!rx_ops()) {
		perror("MAIN: receive fixture");
		return EXIT_FAILURE;
	}

	if (mkdtemp(dir) == NULL) {
		perror("MAIN: mkdtemp");
		return EXIT_FAILURE;
	}

	snprintf(path, sizeof(path), "%s/peer", dir);

	for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++) {
		if (!connect_ops(&cases[i], path)) {
			perror("MAIN: connect fixture");
			ok = false;
		}

		for (size_t j = 0U; j < sizeof(modes) / sizeof(modes[0]); j++) {
			if (!client_ops(&cases[i], path, modes[j], false) ||
					!client_ops(&cases[i], path, modes[j], true)) {
				fprintf(stderr, "MAIN: %s client test failed.\n", cases[i].name);
				ok = false;
			}

			if (!server_ops(&cases[i], path, modes[j])) {
				fprintf(stderr, "MAIN: %s server test failed.\n", cases[i].name);
				ok = false;
			}
		}
	}

	if (unlink(path) == -1 && errno != ENOENT) {
		perror("MAIN: unlink");
		ok = false;
	}

	if (rmdir(dir) == -1) {
		perror("MAIN: rmdir");
		ok = false;
	}

	return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
