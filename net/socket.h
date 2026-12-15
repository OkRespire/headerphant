/**
 * @file socket.h
 * @author you
 * @brief TCP, UDP and Unix domain socket exercise.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <sys/types.h>

#define ADDR_LEN 64

typedef enum {
	SOCKET_ERR_OK,
	SOCKET_ERR_ALLOC,
	SOCKET_ERR_IVARG,
	SOCKET_ERR_BIND,
	SOCKET_ERR_SPAWN,
	SOCKET_ERR_PTON,
	SOCKET_ERR_LISTEN,
	SOCKET_ERR_FATAL,
	SOCKET_ERR_OPT,
	SOCKET_ERR_AGAIN
} socket_err_e;

typedef enum {
	SOCKET_PEER_CLIENT,
	SOCKET_PEER_SERVER
} socket_peer_e;

typedef enum {
	SOCKET_TYPE_TCP,
	SOCKET_TYPE_UDP,
	SOCKET_TYPE_UNIX
} socket_type_e;

/**
 * @brief IPv4 stream or datagram socket, or a Unix domain stream socket.
 * @req
 * - `socket_err_e err`: Socket status, including `SOCKET_ERR_OK`.
 * - `socket_type_e s_type`: Requested socket type.
 * - `socket_peer_e i_am`: Client or server role.
 * - `int my_fd`: Local descriptor or -1 if unopened.
 * - `char addr[ADDR_LEN]`: Null-terminated IPv4 address or Unix path.
 * - `struct sockaddr_in s_in`: IPv4 address and port in network byte order.
 * - `struct sockaddr_un s_un`: Unix domain address.
 */
typedef struct socket_s socket_t;

/**
 * @brief Create an unconnected client in caller-provided storage.
 * @param[out] sock Client to initialize.
 * @param[in] s_type TCP, UDP or Unix domain stream.
 * @param[in] addr Numeric IPv4 address or nonempty Unix path to copy into addr and convert to s_in or s_un.
 * @param[in] port Peer port in host byte order, ignored for Unix sockets.
 * @param[in] blocking Use blocking I/O if true or nonblocking I/O if false.
 * @post Set i_am to SOCKET_PEER_CLIENT. Unsupported types and empty Unix paths set
 * SOCKET_ERR_IVARG. Malformed IPv4 addresses set SOCKET_ERR_PTON. Leave my_fd at -1 in these cases.
 * @post Report socket creation and option failures as SOCKET_ERR_SPAWN and SOCKET_ERR_OPT.
 */
static inline void socket_client_pinit(socket_t *const sock, const socket_type_e s_type,
	char *const addr, const unsigned short port, const bool blocking);

/**
 * @brief Allocate a client and prepare its peer address without connecting.
 * @param[in] s_type TCP, UDP or Unix domain stream.
 * @param[in] addr Numeric IPv4 address or nonempty Unix path.
 * @param[in] port Peer port in host byte order, ignored for Unix sockets.
 * @param[in] blocking Use blocking I/O if true or nonblocking I/O if false.
 * @return Client with status from socket_client_pinit, or NULL if allocation fails.
 */
static inline socket_t *socket_client_init(const socket_type_e s_type, char *const addr,
	const unsigned short port, const bool blocking);

/**
 * @brief Connect my_fd to the address in s_in or s_un according to s_type.
 * @param[in,out] sock Client with a prepared peer address.
 * @return Zero on success or -1 with errno from connect on failure.
 * @post For an unsupported type, return -1 with SOCKET_ERR_IVARG and errno set to EINVAL.
 */
static inline int socket_client_connect(socket_t *const sock);

/**
 * @brief Bind a server in caller-provided storage. Listen only on stream sockets.
 * @param[in,out] sock Server to initialize. For Unix sockets, supply the path in sock->addr.
 * @param[in] s_type TCP, UDP or Unix domain stream.
 * @param[in] port Local IPv4 port in host byte order or zero for a system-assigned port.
 * @param[in] n Listen backlog, ignored for UDP.
 * @param[in] blocking Use blocking I/O if true or nonblocking I/O if false.
 * @note For Unix sockets, remove a stale socket left by a previous server before binding.
 * @post Set i_am to SOCKET_PEER_SERVER. Unsupported types and missing or invalid Unix
 * paths leave my_fd at -1 with SOCKET_ERR_IVARG.
 * @post Report bind and listen failures as SOCKET_ERR_BIND and SOCKET_ERR_LISTEN.
 */
static inline void socket_server_pinit(socket_t *const sock, const socket_type_e s_type,
	const unsigned short port, const int n, const bool blocking);

/**
 * @brief Allocate and bind an IPv4 server. Use socket_server_pinit for a Unix path.
 * @param[in] s_type TCP or UDP.
 * @param[in] port Local port in host byte order or zero for a system-assigned port.
 * @param[in] n Listen backlog, ignored for UDP.
 * @param[in] blocking Use blocking I/O if true or nonblocking I/O if false.
 * @return Server with status from socket_server_pinit, or NULL if allocation fails.
 */
static inline socket_t *socket_server_init(const socket_type_e s_type, const unsigned short port,
	const int n, const bool blocking);

/**
 * @brief Receive raw bytes from my_fd, retrying interrupted reads.
 * @param[in,out] sock Receiving socket.
 * @param[out] buff Destination for binary data, including embedded nulls.
 * @param[in] buff_s Maximum number of bytes to receive.
 * @return Byte count, zero at stream EOF or -1 on error with errno preserved.
 * @post Set SOCKET_ERR_OK on success including EOF, SOCKET_ERR_AGAIN for EAGAIN
 * or EWOULDBLOCK and SOCKET_ERR_FATAL for other failures.
 */
static inline ssize_t socket_recv(socket_t *const sock, char *const buff, const size_t buff_s);
