#pragma once

#include "stdlib/native/native.h"

#include <cstddef>
#include <string>

namespace virex {

// posix sockets live in their own table, appended after the json natives so
// existing bytecode keeps its native ids. handles are plain ints and the file
// descriptors stay inside this module.
extern const native_entry net_native_table[];
extern const std::size_t net_native_count;

// the http module builds on the same connect and close path instead of
// duplicating address resolution and errno reporting.
namespace net_detail {

int connect_tcp(native_context& ctx, const std::string& host, int port,
                const char* what);
void close_fd(int fd) noexcept;
void set_receive_timeout(int fd, int ms);

// helpers for the extra socket natives. a handle stays owned by the net
// registry; these only lend the descriptor or adopt one under a new handle.
bool fd_of(int handle, int& fd);
bool kind_of(int handle, int& kind);
// kind is 0 for a listener, 1 for a connected stream and 2 for a datagram.
int register_fd(int fd, int kind);
// forgets the handle and closes its descriptor. false when the handle is gone.
bool close_handle(int handle);

} // namespace net_detail

} // namespace virex
