/*
obs-playlister
Copyright (C) 2026 Jeffrey A. Brick

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

/* R-REM-5 and R-LNX-6 against an HTTP server inside this test on 127.0.0.1: no network, no admin rights, no
 * PowerShell. The same cases run against WinHTTP on Windows and libcurl on Linux. HTTPS, names that do not resolve
 * and real servers are TESTING.md items (tests/manual/serve-fixtures.ps1). */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <signal.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>

#include "test-common.h"

#include "providers/fetch.h"
#include "providers/os.h"

/* ---- the server ---- */

#ifndef _WIN32
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SD_SEND SHUT_WR
#define closesocket close
#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL /* a client that closed early must not end the test with SIGPIPE */
#else
#define SEND_FLAGS 0 /* macOS: SIGPIPE is ignored in main instead */
#endif
#else
#define SEND_FLAGS 0
#endif

static SOCKET listener = INVALID_SOCKET;
static uint16_t port;
/* the same server on a second port: to a client another origin on the same host, as https is to http */
static SOCKET second_listener = INVALID_SOCKET;
static uint16_t second_port;
static os_event_t *release_hangs; /* manual reset: hanging connections give up */
static volatile long connections;
static volatile long moved_to_requests;
/* the request each open connection is serving, so a connection left open can be named */
#define MAX_LIVE 64
static pthread_mutex_t live_mutex = PTHREAD_MUTEX_INITIALIZER;
static char live_paths[MAX_LIVE][64];

static int live_add(void)
{
	pthread_mutex_lock(&live_mutex);
	int slot = -1;
	for (int i = 0; i < MAX_LIVE && slot < 0; i++) {
		if (!live_paths[i][0]) {
			snprintf(live_paths[i], sizeof(live_paths[i]), "(no request yet)");
			slot = i;
		}
	}
	pthread_mutex_unlock(&live_mutex);
	return slot;
}

static void live_set(int slot, const char *text)
{
	if (slot < 0)
		return;
	pthread_mutex_lock(&live_mutex);
	snprintf(live_paths[slot], sizeof(live_paths[slot]), "%s", text);
	pthread_mutex_unlock(&live_mutex);
}
static char *gzip_body;
static size_t gzip_size;

#define GZIP_PLAIN_SIZE (1 + 258 * 100)
#define BIG_SIZE 300000

static void send_all(SOCKET s, const char *data, size_t size)
{
	while (size) {
		int sent = (int)send(s, data, size > 65536 ? 65536 : (int)size, SEND_FLAGS);
		if (sent <= 0)
			return;
		data += sent;
		size -= (size_t)sent;
	}
}

static void send_text(SOCKET s, const char *text)
{
	send_all(s, text, strlen(text));
}

/* Waits up to 30 s for stop_server. Polled, because on Linux libobs wakes only one waiter of a signalled event, and
 * several connections may hang at once */
static void hang(void)
{
	for (int i = 0; i < 300 && os_event_try(release_hangs) != 0; i++)
		os_sleep_ms(100);
}

static void *serve(void *param)
{
	SOCKET s = (SOCKET)(uintptr_t)param;
	int slot = live_add();
	char request[8192];
	size_t got = 0;
	while (got < sizeof(request) - 1) {
		int n = (int)recv(s, request + got, (int)(sizeof(request) - 1 - got), 0);
		if (n <= 0)
			break;
		got += (size_t)n;
		request[got] = '\0';
		if (strstr(request, "\r\n\r\n"))
			break;
	}
	request[got] = '\0';

	char path[1024] = "";
	sscanf(request, "GET %1023s", path);
	live_set(slot, *path ? path : "(no request line)");
	struct dstr reply = {0};

	if (strcmp(path, "/ok") == 0 || strcmp(path, "/redirect/0") == 0) {
		const char *body = "#EXTM3U\na.mp3\n";
		dstr_printf(&reply,
			    "HTTP/1.1 200 OK\r\nContent-Type: Audio/X-MpegURL; charset=utf-8\r\nContent-Length: %zu\r\n"
			    "Connection: close\r\n\r\n%s",
			    strlen(body), body);
		send_text(s, reply.array);
	} else if (strncmp(path, "http://", 7) == 0) {
		/* asked as a proxy is asked: the whole address in the request line */
		send_text(s, "HTTP/1.1 200 OK\r\nContent-Length: 7\r\nConnection: close\r\n\r\nproxied");
	} else if (strcmp(path, "/auth-needed") == 0 && !strstr(request, "\r\nAuthorization: ")) {
		/* a server that asks for the credentials, as real ones do */
		send_text(s, "HTTP/1.1 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"test\"\r\n"
			     "Content-Length: 0\r\nConnection: close\r\n\r\n");
	} else if (strcmp(path, "/auth") == 0 || strcmp(path, "/auth-needed") == 0) {
		/* the body says which credentials came with the request */
		char sent[256] = "none";
		const char *header = strstr(request, "\r\nAuthorization: ");
		if (header)
			sscanf(header + 17, "%255[^\r]", sent);
		dstr_printf(&reply, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
			    strlen(sent), sent);
		send_text(s, reply.array);
	} else if (strncmp(path, "/auth-", 6) == 0) {
		/* a redirect to /auth: by a relative address, by an absolute one to the same host and port, to this
		 * server's second port, and to this server under another host name */
		const char *where = path + 6;
		if (strcmp(where, "relative") == 0)
			dstr_copy(&reply, "HTTP/1.1 302 Found\r\nLocation: /auth-needed\r\n");
		else if (strcmp(where, "same") == 0)
			dstr_printf(&reply, "HTTP/1.1 302 Found\r\nLocation: http://127.0.0.1:%u/auth-needed\r\n",
				    port);
		else if (strcmp(where, "port") == 0)
			dstr_printf(&reply, "HTTP/1.1 302 Found\r\nLocation: http://127.0.0.1:%u/auth-needed\r\n",
				    second_port);
		else
			dstr_printf(&reply, "HTTP/1.1 302 Found\r\nLocation: http://localhost:%u/auth-needed\r\n",
				    port);
		dstr_cat(&reply, "Content-Length: 0\r\nConnection: close\r\n\r\n");
		send_text(s, reply.array);
	} else if (strcmp(path, "/to-proxied") == 0) {
		send_text(s, "HTTP/1.1 302 Found\r\nLocation: http://lists.playlister.invalid/list.m3u\r\n"
			     "Content-Length: 0\r\nConnection: close\r\n\r\n");
	} else if (strcmp(path, "/to-ftp") == 0) {
		send_text(s, "HTTP/1.1 302 Found\r\nLocation: ftp://127.0.0.1/x\r\nContent-Length: 0\r\n"
			     "Connection: close\r\n\r\n");
	} else if (strcmp(path, "/binary") == 0) {
		/* UTF-16 text: every other byte is a NUL, and the body starts with one */
		send_text(s, "HTTP/1.1 200 OK\r\nContent-Length: 6\r\nConnection: close\r\n\r\n");
		send_all(s, "\0a\0b\0c", 6);
	} else if (strcmp(path, "/nolength") == 0) {
		send_text(s, "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nhello");
	} else if (strncmp(path, "/redirect/", 10) == 0) {
		int n = atoi(path + 10);
		/* this server answers one request per connection and says so; without it a client may send the next
		 * request on a connection the server has already closed */
		dstr_printf(
			&reply,
			"HTTP/1.1 302 Found\r\nLocation: /redirect/%d\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
			n - 1);
		send_text(s, reply.array);
	} else if (strncmp(path, "/status/", 8) == 0) {
		dstr_printf(&reply, "HTTP/1.1 %s Status\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", path + 8);
		send_text(s, reply.array);
	} else if (strcmp(path, "/gzip") == 0) {
		dstr_printf(&reply,
			    "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Encoding: gzip\r\n"
			    "Content-Length: %zu\r\nConnection: close\r\n\r\n",
			    gzip_size);
		send_text(s, reply.array);
		send_all(s, gzip_body, gzip_size);
	} else if (strcmp(path, "/short") == 0) {
		send_text(s, "HTTP/1.1 200 OK\r\nContent-Length: 100\r\nConnection: close\r\n\r\n");
		send_text(s, "0123456789012345678901234567890123456789012345678");
	} else if (strcmp(path, "/big") == 0) {
		dstr_printf(&reply, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\nConnection: close\r\n\r\n", BIG_SIZE);
		send_text(s, reply.array);
		char *big = bmalloc(BIG_SIZE);
		memset(big, 'b', BIG_SIZE);
		send_all(s, big, BIG_SIZE);
		bfree(big);
	} else if (strcmp(path, "/hang-headers") == 0) {
		hang();
	} else if (strcmp(path, "/hang-body") == 0) {
		send_text(s, "HTTP/1.1 200 OK\r\nContent-Length: 1000\r\n\r\n0123456789");
		hang();
	} else if (strcmp(path, "/media") == 0) {
		/* a 50 MB video: only the headers are sent, so a client that read the body would hang */
		send_text(s, "HTTP/1.1 200 OK\r\nContent-Type: video/mp4\r\nContent-Length: 52428800\r\n\r\n");
		hang();
	} else if (strcmp(path, "/accept") == 0) {
		char sent[256] = "none";
		const char *header = strstr(request, "\r\nAccept: ");
		if (header)
			sscanf(header + 10, "%255[^\r]", sent);
		dstr_printf(&reply, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
			    strlen(sent), sent);
		send_text(s, reply.array);
	} else if (strcmp(path, "/cookie-set") == 0) {
		send_text(s, "HTTP/1.1 302 Found\r\nSet-Cookie: pl=1; Path=/\r\nLocation: /cookie-echo\r\n"
			     "Content-Length: 0\r\nConnection: close\r\n\r\n");
	} else if (strcmp(path, "/cookie-echo") == 0) {
		char sent[256] = "none";
		const char *header = strstr(request, "\r\nCookie: ");
		if (header)
			sscanf(header + 10, "%255[^\r]", sent);
		dstr_printf(&reply, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
			    strlen(sent), sent);
		send_text(s, reply.array);
	} else if (strcmp(path, "/moved") == 0) {
		const char *body = "{\"message\":\"Moved Permanently\"}";
		dstr_printf(&reply,
			    "HTTP/1.1 301 Moved Permanently\r\nLocation: /moved-to\r\n"
			    "Content-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
			    strlen(body), body);
		send_text(s, reply.array);
	} else if (strcmp(path, "/moved-to") == 0) {
		os_atomic_inc_long(&moved_to_requests);
		send_text(s, "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok");
	} else {
		send_text(s, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
	}

	dstr_free(&reply);
	shutdown(s, SD_SEND);
	closesocket(s);
	live_set(slot, "");
	os_atomic_dec_long(&connections);
	return NULL;
}

static void *accept_loop(void *param)
{
	SOCKET from = *(SOCKET *)param;
	for (;;) {
		SOCKET s = accept(from, NULL, NULL);
		if (s == INVALID_SOCKET)
			return NULL;
		os_atomic_inc_long(&connections);
		pthread_t thread;
		if (pthread_create(&thread, NULL, serve, (void *)(uintptr_t)s) == 0)
			pthread_detach(thread);
		else
			os_atomic_dec_long(&connections);
	}
}

static uint16_t bound_port(SOCKET s)
{
	struct sockaddr_in address;
	socklen_t length = sizeof(address);
	getsockname(s, (struct sockaddr *)&address, &length);
	return ntohs(address.sin_port);
}

static SOCKET listen_on_loopback(uint16_t *bound)
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	struct sockaddr_in address = {0};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	assert(bind(s, (struct sockaddr *)&address, sizeof(address)) == 0);
	assert(listen(s, 16) == 0);
	*bound = bound_port(s);
	return s;
}

static pthread_t second_thread;

static pthread_t start_server(void)
{
#ifdef _WIN32
	WSADATA wsa;
	assert(WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
#endif
	listener = listen_on_loopback(&port);
	second_listener = listen_on_loopback(&second_port);
	assert(os_event_init(&release_hangs, OS_EVENT_TYPE_MANUAL) == 0);
	pthread_t thread;
	assert(pthread_create(&thread, NULL, accept_loop, &listener) == 0);
	assert(pthread_create(&second_thread, NULL, accept_loop, &second_listener) == 0);
	return thread;
}

static void stop_server(pthread_t thread)
{
	os_event_signal(release_hangs);
#ifndef _WIN32
	/* close alone does not wake a thread blocked in accept on Linux */
	shutdown(listener, SHUT_RDWR);
	shutdown(second_listener, SHUT_RDWR);
#endif
	closesocket(listener);
	closesocket(second_listener);
	pthread_join(thread, NULL);
	pthread_join(second_thread, NULL);
	for (int i = 0; i < 200 && os_atomic_load_long(&connections); i++)
		os_sleep_ms(25);
	if (os_atomic_load_long(&connections)) {
		pthread_mutex_lock(&live_mutex);
		for (int i = 0; i < MAX_LIVE; i++) {
			if (live_paths[i][0])
				fprintf(stderr, "connection still open: %s\n", live_paths[i]);
		}
		pthread_mutex_unlock(&live_mutex);
	}
	assert(os_atomic_load_long(&connections) == 0);
	os_event_destroy(release_hangs);
#ifdef _WIN32
	WSACleanup();
#endif
}

/* ---- a gzip body of 'a' * GZIP_PLAIN_SIZE: one literal and 100 copies of 258 bytes, fixed Huffman codes ---- */

/* dstr_ncat drops bytes that start with a NUL; a binary body needs every byte */
static void append_raw(struct dstr *out, const char *bytes, size_t count)
{
	dstr_ensure_capacity(out, out->len + count + 1);
	memcpy(out->array + out->len, bytes, count);
	out->len += count;
	out->array[out->len] = '\0';
}

struct bits {
	struct dstr out;
	uint32_t value;
	int count;
};

static void put_bits(struct bits *b, uint32_t value, int count)
{
	for (int i = 0; i < count; i++) {
		b->value |= ((value >> i) & 1) << b->count;
		if (++b->count == 8) {
			char byte = (char)b->value;
			append_raw(&b->out, &byte, 1);
			b->value = 0;
			b->count = 0;
		}
	}
}

/* Huffman codes go most significant bit first */
static void put_code(struct bits *b, uint32_t code, int count)
{
	for (int i = count - 1; i >= 0; i--)
		put_bits(b, (code >> i) & 1, 1);
}

static uint32_t crc32_of_run(char c, size_t count)
{
	uint32_t crc = 0xFFFFFFFF;
	for (size_t i = 0; i < count; i++) {
		crc ^= (uint8_t)c;
		for (int k = 0; k < 8; k++)
			crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
	}
	return ~crc;
}

static void build_gzip(void)
{
	struct bits b = {0};
	const unsigned char header[] = {0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 0xff};
	append_raw(&b.out, (const char *)header, sizeof(header));
	put_bits(&b, 1, 1);          /* final block */
	put_bits(&b, 1, 2);          /* fixed Huffman */
	put_code(&b, 0x30 + 'a', 8); /* literal 'a' */
	for (int i = 0; i < 100; i++) {
		put_code(&b, 0xC5, 8); /* length 258 (code 285) */
		put_code(&b, 0, 5);    /* distance 1 */
	}
	put_code(&b, 0, 7); /* end of block */
	if (b.count)
		put_bits(&b, 0, 8 - b.count);
	uint32_t trailer[2] = {crc32_of_run('a', GZIP_PLAIN_SIZE), GZIP_PLAIN_SIZE};
	append_raw(&b.out, (const char *)trailer, sizeof(trailer));
	gzip_body = b.out.array;
	gzip_size = b.out.len;
}

/* ---- the tests ---- */

static char url_buffer[256];

static const char *url(const char *path)
{
	snprintf(url_buffer, sizeof(url_buffer), "http://127.0.0.1:%u%s", port, path);
	return url_buffer;
}

static void options_for_test(struct pl_fetch_options *options)
{
	pl_fetch_default_options(options);
	options->user_agent = "obs-playlister/test";
	options->deadline_ms = 5000;
}

/* No WinHTTP or libcurl callback may run once pl_fetch_close has returned */
static void close_and_check(struct pl_fetch *fetch)
{
	pl_fetch_close(fetch);
	int64_t after = pl_fetch_callback_count();
	os_sleep_ms(150);
	assert(pl_fetch_callback_count() == after);
}

static struct pl_fetch *open_expect(const char *path, const struct pl_fetch_options *options,
				    enum pl_fetch_result expected)
{
	enum pl_fetch_result result;
	struct pl_fetch *fetch = pl_fetch_open(url(path), options, &result);
	assert(fetch);
	if (result != expected) {
		const struct pl_fetch_info *info = pl_fetch_get_info(fetch);
		fprintf(stderr, "%s: result %d (error %u, status %u), expected %d\n", path, result, info->error,
			info->status, expected);
		assert(false);
	}
	return fetch;
}

static void test_ok(void)
{
	struct pl_fetch_options options;
	options_for_test(&options);
	struct pl_fetch *fetch = open_expect("/ok", &options, PL_FETCH_OK);
	const struct pl_fetch_info *info = pl_fetch_get_info(fetch);
	assert(info->status == 200);
	assert(strcmp(info->content_type, "audio/x-mpegurl") == 0);
	assert(info->charset && strcmp(info->charset, "utf-8") == 0);
	assert(info->has_length && info->content_length == 14 && !info->encoded);
	assert(strcmp(info->final_url, url("/ok")) == 0 && info->redirects == 0);
	char *body;
	size_t size;
	assert(pl_fetch_read(fetch, 16 * 1024 * 1024, false, &body, &size) == PL_FETCH_OK);
	assert(size == 14 && strcmp(body, "#EXTM3U\na.mp3\n") == 0);
	bfree(body);
	close_and_check(fetch);

	fetch = open_expect("/binary", &options, PL_FETCH_OK);
	assert(pl_fetch_read(fetch, 1024, false, &body, &size) == PL_FETCH_OK);
	assert(size == 6 && memcmp(body, "\0a\0b\0c", 6) == 0 && body[6] == '\0');
	bfree(body);
	close_and_check(fetch);

	fetch = open_expect("/nolength", &options, PL_FETCH_OK);
	assert(!pl_fetch_get_info(fetch)->has_length && !pl_fetch_get_info(fetch)->charset);
	assert(pl_fetch_read(fetch, 1024, false, &body, &size) == PL_FETCH_OK);
	assert(size == 5 && strcmp(body, "hello") == 0);
	bfree(body);
	close_and_check(fetch);
}

static void test_redirects(void)
{
	struct pl_fetch_options options;
	options_for_test(&options);
	struct pl_fetch *fetch = open_expect("/redirect/5", &options, PL_FETCH_OK);
	const struct pl_fetch_info *info = pl_fetch_get_info(fetch);
	assert(info->redirects == 5);
	assert(strcmp(info->final_url, url("/redirect/0")) == 0);
	close_and_check(fetch);

	close_and_check(open_expect("/redirect/6", &options, PL_FETCH_TOO_MANY_REDIRECTS));

	/* fetch.h: a redirect to something that is not http(s) is refused, and says so */
	fetch = open_expect("/to-ftp", &options, PL_FETCH_NETWORK_ERROR);
	assert(pl_fetch_get_info(fetch)->failure == PL_FETCH_FAILURE_REDIRECT_REFUSED);
	close_and_check(fetch);
}

static void test_redirect_refused(void)
{
	os_atomic_set_long(&moved_to_requests, 0);
	struct pl_fetch_options options;
	options_for_test(&options);
	options.max_redirects = 0;

	struct pl_fetch *fetch = open_expect("/moved", &options, PL_FETCH_TOO_MANY_REDIRECTS);
	const struct pl_fetch_info *info = pl_fetch_get_info(fetch);
	assert(info->status == 301 && info->redirects == 0);
	close_and_check(fetch);
	assert(os_atomic_load_long(&moved_to_requests) == 0);

	fetch = open_expect("/ok", &options, PL_FETCH_OK);
	close_and_check(fetch);
}

/* The body of a small response */
static char *body_with(const char *path, const struct pl_fetch_options *options, enum pl_fetch_result *result)
{
	struct pl_fetch *fetch = pl_fetch_open(url(path), options, result);
	char *body = NULL;
	size_t size = 0;
	if (*result == PL_FETCH_OK)
		*result = pl_fetch_read(fetch, 1024, false, &body, &size);
	close_and_check(fetch);
	return body;
}

static char *body_of(const char *address, enum pl_fetch_result *result)
{
	struct pl_fetch_options options;
	options_for_test(&options);
	struct pl_fetch *fetch = pl_fetch_open(address, &options, result);
	char *body = NULL;
	size_t size = 0;
	if (*result == PL_FETCH_OK)
		*result = pl_fetch_read(fetch, 1024, false, &body, &size);
	close_and_check(fetch);
	return body;
}

/* fetch.h: a user name and password in the address are sent to that server as Basic, percent-decoded, with the
 * first request, and never to another host a redirect names; without them nothing is sent */
static void test_credentials(void)
{
	enum pl_fetch_result result;
	char address[256];
	char *body = body_of(url("/auth"), &result);
	assert(result == PL_FETCH_OK && strcmp(body, "none") == 0);
	bfree(body);

	/* "us@er" and "p:ss" */
	snprintf(address, sizeof(address), "http://us%%40er:p%%3Ass@127.0.0.1:%u/auth", port);
	body = body_of(address, &result);
	if (result != PL_FETCH_OK || strcmp(body, "Basic dXNAZXI6cDpzcw==") != 0) {
		fprintf(stderr, "credentials: result %d, the server got \"%s\"\n", result, body ? body : "(no body)");
		assert(false);
	}
	bfree(body);

	/* a server that asks for them (401) gets them: directly, and after a redirect that stays with the origin they
	 * were given for, by a relative address or an absolute one. After a redirect to another origin it never does,
	 * and the fetch ends at its 401: another port of the same host, which stands in here for the http to https
	 * redirect of a real server (that changes the port too, and this test has no TLS), and another host name. */
	const struct {
		const char *route;
		bool sent;
	} cases[] = {{"needed", true}, {"relative", true}, {"same", true}, {"port", false}, {"elsewhere", false}};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		snprintf(address, sizeof(address), "http://us%%40er:p%%3Ass@127.0.0.1:%u/auth-%s", port,
			 cases[i].route);
		body = body_of(address, &result);
		bool sent = result == PL_FETCH_OK && body && strcmp(body, "Basic dXNAZXI6cDpzcw==") == 0;
		bool refused = result == PL_FETCH_HTTP_STATUS && !body;
		if (cases[i].sent ? !sent : !refused) {
			fprintf(stderr, "credentials, case \"%s\": result %d, the server got \"%s\"\n", cases[i].route,
				result, body ? body : "(no body)");
			assert(false);
		}
		bfree(body);
	}
}

/* fetch.h: the address a fetch ended at has the user name and password back while it is on the origin they were
 * given for, so the entries of a list there are asked for with them too; on another origin it has none */
static void test_final_url_credentials(void)
{
	struct pl_fetch_options options;
	options_for_test(&options);
	char address[256];
	char expected[256];
	enum pl_fetch_result result;
	const struct {
		const char *route;
		bool carried;
		uint16_t *final_port;
		const char *final_host;
	} cases[] = {
		{"needed", true, &port, "127.0.0.1"},     {"relative", true, &port, "127.0.0.1"},
		{"same", true, &port, "127.0.0.1"},       {"port", false, &second_port, "127.0.0.1"},
		{"elsewhere", false, &port, "localhost"},
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		snprintf(address, sizeof(address), "http://us%%40er:p%%3Ass@127.0.0.1:%u/auth-%s", port,
			 cases[i].route);
		snprintf(expected, sizeof(expected), "http://%s%s:%u/auth-needed",
			 cases[i].carried ? "us%40er:p%3Ass@" : "", cases[i].final_host, *cases[i].final_port);
		struct pl_fetch *fetch = pl_fetch_open(address, &options, &result);
		const char *final_url = pl_fetch_get_info(fetch)->final_url;
		if (!final_url || strcmp(final_url, expected) != 0) {
			fprintf(stderr, "final address, case \"%s\": \"%s\", expected \"%s\"\n", cases[i].route,
				final_url ? final_url : "(none)", expected);
			assert(false);
		}
		close_and_check(fetch);
	}
}

static void test_accept_and_cookies(void)
{
	struct pl_fetch_options options;
	enum pl_fetch_result result;

	options_for_test(&options);
	options.accept = "application/vnd.github+json";
	char *body = body_with("/accept", &options, &result);
	if (result != PL_FETCH_OK || !body || strcmp(body, "application/vnd.github+json") != 0) {
		fprintf(stderr, "accept: result %d, the server got \"%s\"\n", result, body ? body : "(no body)");
		assert(false);
	}
	bfree(body);

	options_for_test(&options);
	options.no_cookies = true;
	body = body_with("/cookie-set", &options, &result);
	if (result != PL_FETCH_OK || !body || strcmp(body, "none") != 0) {
		fprintf(stderr, "no_cookies: result %d, the server got \"%s\"\n", result, body ? body : "(no body)");
		assert(false);
	}
	bfree(body);
}

static void set_environment(const char *name, const char *value)
{
#ifdef _WIN32
	_putenv_s(name, value ? value : "");
#else
	if (value)
		setenv(name, value, 1);
	else
		unsetenv(name);
#endif
}

/* A copy of the variable's value (malloc), or NULL when it is not set */
static char *get_environment(const char *name)
{
#ifdef _WIN32
	char *value = NULL;
	size_t size = 0;
	return _dupenv_s(&value, &size, name) == 0 ? value : NULL;
#else
	const char *value = getenv(name);
	return value ? strdup(value) : NULL;
#endif
}

/* fetch.h: the proxy the environment names is used, except for the hosts no_proxy names. The test's own server
 * plays the proxy: asked for an address on a host that does not exist, it answers "proxied". */
static void test_proxy(void)
{
	enum pl_fetch_result result;
	char proxy[64];
	snprintf(proxy, sizeof(proxy), "http://127.0.0.1:%u", port);
	set_environment("http_proxy", proxy);
	char *body = body_of("http://lists.playlister.invalid/list.m3u", &result);
	if (result != PL_FETCH_OK || strcmp(body, "proxied") != 0) {
		fprintf(stderr, "through the proxy: result %d, body \"%s\"\n", result, body ? body : "(none)");
		assert(false);
	}
	bfree(body);

	/* a proxy nobody listens at, and the server's host in no_proxy: asked directly */
	set_environment("http_proxy", "http://127.0.0.1:9");
	set_environment("no_proxy", "example.com, 127.0.0.1");
	body = body_of(url("/nolength"), &result);
	assert(result == PL_FETCH_OK && strcmp(body, "hello") == 0);
	bfree(body);
	/* a redirect chain goes address by address: the first is asked directly (no_proxy), the address it redirects
	 * to through the proxy, which is the test's own server again */
	set_environment("http_proxy", proxy);
	set_environment("no_proxy", "127.0.0.1");
	body = body_of(url("/to-proxied"), &result);
	if (result != PL_FETCH_OK || strcmp(body, "proxied") != 0) {
		fprintf(stderr, "a redirect out of no_proxy: result %d, body \"%s\"\n", result, body ? body : "(none)");
		assert(false);
	}
	bfree(body);
#ifdef _WIN32
	/* Windows' own reading of the variables (fetch-winhttp.c), with an address on a host that does not exist, as
	 * WinHTTP never asks a proxy for an address on this computer: through the proxy the answer is "proxied",
	 * directly the name is not found. A no_proxy entry with a port counts for that port only. */
	set_environment("http_proxy", proxy);
	set_environment("no_proxy", "example.com, lists.playlister.invalid:8080");
	body = body_of("http://lists.playlister.invalid:8080/list.m3u", &result);
	assert(result == PL_FETCH_NETWORK_ERROR && !body);
	body = body_of("http://lists.playlister.invalid:8081/list.m3u", &result);
	assert(result == PL_FETCH_OK && strcmp(body, "proxied") == 0);
	bfree(body);
	/* a host below a named one is named too */
	set_environment("no_proxy", "playlister.invalid");
	body = body_of("http://lists.playlister.invalid/list.m3u", &result);
	assert(result == PL_FETCH_NETWORK_ERROR && !body);
	/* a lone "*" names every host; a port that is no port names none, and does not run a number over */
	set_environment("no_proxy", "example.com, *");
	body = body_of("http://lists.playlister.invalid/list.m3u", &result);
	assert(result == PL_FETCH_NETWORK_ERROR && !body);
	set_environment("no_proxy", "lists.playlister.invalid:99999999999999999999, lists.playlister.invalid:65536");
	body = body_of("http://lists.playlister.invalid/list.m3u", &result);
	assert(result == PL_FETCH_OK && strcmp(body, "proxied") == 0);
	bfree(body);
	/* an IPv6 address in no_proxy, bare or in brackets, is an address and not a host with a port: with another
	 * address or another port named, this one is asked through the proxy */
	set_environment("no_proxy", "fd00::6, [fd00::5]:8081, fd00::5:8080");
	body = body_of("http://[fd00::5]:8080/list.m3u", &result);
	assert(result == PL_FETCH_OK && strcmp(body, "proxied") == 0);
	bfree(body);
	/* only https has a proxy: an http address is asked directly; all_proxy serves the scheme that has none */
	set_environment("http_proxy", NULL);
	set_environment("no_proxy", NULL);
	set_environment("https_proxy", proxy);
	body = body_of("http://lists.playlister.invalid/list.m3u", &result);
	assert(result == PL_FETCH_NETWORK_ERROR && !body);
	set_environment("all_proxy", proxy);
	body = body_of("http://lists.playlister.invalid/list.m3u", &result);
	assert(result == PL_FETCH_OK && strcmp(body, "proxied") == 0);
	bfree(body);
	set_environment("https_proxy", NULL);
	set_environment("all_proxy", NULL);
#endif
	set_environment("http_proxy", NULL);
	set_environment("no_proxy", NULL);
}

static void test_status(void)
{
	struct pl_fetch_options options;
	options_for_test(&options);
	struct pl_fetch *fetch = open_expect("/status/404", &options, PL_FETCH_HTTP_STATUS);
	assert(pl_fetch_get_info(fetch)->status == 404);
	char *body;
	size_t size;
	/* nothing to read after a failed open */
	assert(pl_fetch_read(fetch, 1024, false, &body, &size) != PL_FETCH_OK && !body && !size);
	close_and_check(fetch);

	fetch = open_expect("/status/429", &options, PL_FETCH_HTTP_STATUS);
	assert(pl_fetch_get_info(fetch)->status == 429);
	close_and_check(fetch);

	fetch = open_expect("/status/503", &options, PL_FETCH_HTTP_STATUS);
	assert(pl_fetch_get_info(fetch)->status == 503);
	close_and_check(fetch);
}

static void read_expect(const char *path, size_t limit, bool prefix, enum pl_fetch_result expected, size_t size,
			char fill)
{
	struct pl_fetch_options options;
	options_for_test(&options);
	struct pl_fetch *fetch = open_expect(path, &options, PL_FETCH_OK);
	char *body;
	size_t got;
	enum pl_fetch_result result = pl_fetch_read(fetch, limit, prefix, &body, &got);
	if (result != expected || got != size) {
		fprintf(stderr, "%s limit %zu prefix %d: result %d, %zu bytes (error %u); expected %d, %zu\n", path,
			limit, prefix, result, got, pl_fetch_get_info(fetch)->error, expected, size);
		for (size_t i = 0; body && i < got; i++) {
			if (body[i] != fill) {
				fprintf(stderr, "  first other byte at %zu: %02x\n", i, (unsigned char)body[i]);
				break;
			}
		}
		assert(false);
	}
	for (size_t i = 0; i < got; i++)
		assert(body[i] == fill);
	assert(!body || body[got] == '\0');
	bfree(body);
	close_and_check(fetch);
}

static void test_sizes(void)
{
	/* the cap counts decompressed bytes: about 180 compressed bytes are over a 10000 byte cap */
	read_expect("/gzip", 1 << 20, false, PL_FETCH_OK, GZIP_PLAIN_SIZE, 'a');
	read_expect("/gzip", GZIP_PLAIN_SIZE, false, PL_FETCH_OK, GZIP_PLAIN_SIZE, 'a');
	read_expect("/gzip", 10000, false, PL_FETCH_TOO_LARGE, 0, 'a');
	read_expect("/gzip", 64, true, PL_FETCH_OK, 64, 'a');

	read_expect("/big", 16 * 1024 * 1024, false, PL_FETCH_OK, BIG_SIZE, 'b');
	read_expect("/big", BIG_SIZE, false, PL_FETCH_OK, BIG_SIZE, 'b');
	read_expect("/big", BIG_SIZE - 1, false, PL_FETCH_TOO_LARGE, 0, 'b');
	read_expect("/big", 65536, true, PL_FETCH_OK, 65536, 'b');

	read_expect("/short", 1024, false, PL_FETCH_TRUNCATED, 0, 0);

	struct pl_fetch_options options;
	options_for_test(&options);
	struct pl_fetch *fetch = open_expect("/gzip", &options, PL_FETCH_OK);
	/* WinHTTP removes Content-Encoding and Content-Length once it decompresses, and the libcurl backend reports the
	 * same, so the compressed length can never make a decompressed body look truncated */
	assert(!pl_fetch_get_info(fetch)->encoded && !pl_fetch_get_info(fetch)->has_length);
	close_and_check(fetch);
}

struct stopper {
	struct pl_stop *stop;
	uint32_t delay_ms;
};

static void *set_later(void *param)
{
	struct stopper *stopper = param;
	os_sleep_ms(stopper->delay_ms);
	pl_stop_set(stopper->stop);
	return NULL;
}

static double seconds_since(uint64_t start)
{
	return (double)(os_gettime_ns() - start) / 1e9;
}

static void test_stops(void)
{
	/* the bounds are loose so a busy machine passes: they only have to tell a prompt return from the 20 s deadline
	 * these waits would otherwise reach */
	struct pl_fetch_options options;
	options_for_test(&options);

	/* the overall deadline, while the server never answers */
	options.deadline_ms = 1500;
	uint64_t start = os_gettime_ns();
	struct pl_fetch *fetch = open_expect("/hang-headers", &options, PL_FETCH_TIMEOUT);
	double waited = seconds_since(start);
	assert(waited >= 1.4 && waited < 8.0);
	start = os_gettime_ns();
	close_and_check(fetch);
	assert(seconds_since(start) < 8.0);

	/* the stop while waiting for headers, then while reading the body */
	options.deadline_ms = 20000;
	struct stopper stopper = {pl_stop_create(), 300};
	options.stop = stopper.stop;
	pthread_t thread;
	assert(pthread_create(&thread, NULL, set_later, &stopper) == 0);
	start = os_gettime_ns();
	fetch = open_expect("/hang-headers", &options, PL_FETCH_CANCELLED);
	assert(seconds_since(start) < 8.0);
	close_and_check(fetch);
	assert(seconds_since(start) < 8.0);
	pthread_join(thread, NULL);

	pl_stop_reset(stopper.stop);
	fetch = open_expect("/hang-body", &options, PL_FETCH_OK);
	assert(pthread_create(&thread, NULL, set_later, &stopper) == 0);
	start = os_gettime_ns();
	char *body;
	size_t size;
	assert(pl_fetch_read(fetch, 4096, false, &body, &size) == PL_FETCH_CANCELLED && !body);
	assert(seconds_since(start) < 8.0);
	close_and_check(fetch);
	pthread_join(thread, NULL);
	pl_stop_destroy(stopper.stop);

	/* a direct media URL: closed after its headers, at once, without reading the body */
	options.stop = NULL;
	fetch = open_expect("/media", &options, PL_FETCH_OK);
	assert(strcmp(pl_fetch_get_info(fetch)->content_type, "video/mp4") == 0);
	start = os_gettime_ns();
	close_and_check(fetch);
	assert(seconds_since(start) < 8.0);
}

static void test_failures(void)
{
	struct pl_fetch_options options;
	options_for_test(&options);
	enum pl_fetch_result result;

	struct pl_fetch *fetch = pl_fetch_open("ftp://127.0.0.1/x", &options, &result);
	assert(result == PL_FETCH_NETWORK_ERROR && pl_fetch_get_info(fetch)->failure == PL_FETCH_FAILURE_BAD_URL);
	close_and_check(fetch);

	fetch = pl_fetch_open("not a url", &options, &result);
	assert(result == PL_FETCH_NETWORK_ERROR);
	close_and_check(fetch);

	/* a port nobody listens on */
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	struct sockaddr_in address = {0};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind(s, (struct sockaddr *)&address, sizeof(address));
	uint16_t closed_port = bound_port(s);
	closesocket(s);
	char closed[64];
	snprintf(closed, sizeof(closed), "http://127.0.0.1:%u/x", closed_port);
	fetch = pl_fetch_open(closed, &options, &result);
	assert(result == PL_FETCH_NETWORK_ERROR && pl_fetch_get_info(fetch)->error != 0);
	close_and_check(fetch);

	pl_fetch_close(NULL);
}

int main(void)
{
	pl_test_no_crash_dialogs();
	/* the server is on 127.0.0.1, which a proxy the caller's environment names would be asked for (test_proxy sets
	 * its own). The variables are cleared for the run, in both spellings, and put back at its end. */
	const char *proxies[] = {"http_proxy", "HTTP_PROXY", "https_proxy", "HTTPS_PROXY",
				 "all_proxy",  "ALL_PROXY",  "no_proxy",    "NO_PROXY"};
	char *kept[sizeof(proxies) / sizeof(proxies[0])];
	for (size_t i = 0; i < sizeof(proxies) / sizeof(proxies[0]); i++) {
		kept[i] = get_environment(proxies[i]);
	}
	for (size_t i = 0; i < sizeof(proxies) / sizeof(proxies[0]); i++)
		set_environment(proxies[i], NULL);
#ifndef _WIN32
	signal(SIGPIPE, SIG_IGN);
#endif
	long allocations = bnum_allocs();
	build_gzip();
	pthread_t server = start_server();

	test_ok();
	test_redirects();
	test_redirect_refused();
	test_credentials();
	test_final_url_credentials();
	test_accept_and_cookies();
	test_proxy();
	test_status();
	test_sizes();
	test_stops();
	test_failures();

	stop_server(server);
	bfree(gzip_body);
	assert(bnum_allocs() == allocations);
	for (size_t i = 0; i < sizeof(proxies) / sizeof(proxies[0]); i++) {
		if (kept[i])
			set_environment(proxies[i], kept[i]);
		free(kept[i]);
	}
	printf("test-fetch: all passed\n");
	return 0;
}
