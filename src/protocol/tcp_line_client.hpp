// src/protocol/tcp_line_client.hpp
//
// Minimal non-blocking POSIX TCP line reader used by opents4_viewer to receive
// live newline-delimited snapshots from opents4_pyboot (--serve-port).

#pragma once

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <string>
#include <vector>

namespace opents4::protocol {

class TcpLineClient {
public:
    ~TcpLineClient() { close(); }

    bool connect_localhost(int port) {
        close();
        fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd_ < 0) return false;

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

        if (::connect(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            close();
            return false;
        }

        const int flags = ::fcntl(fd_, F_GETFL, 0);
        if (flags >= 0) {
            ::fcntl(fd_, F_SETFL, flags | O_NONBLOCK);
        }
        return true;
    }

    [[nodiscard]] bool is_connected() const noexcept { return fd_ >= 0; }

    // Send a single newline-terminated command to the server (two-way IPC).
    bool send_line(const std::string& line) {
        if (fd_ < 0) return false;
        const std::string payload = line + "\n";
        const ssize_t sent = ::send(fd_, payload.data(), payload.size(), 0);
        return sent == static_cast<ssize_t>(payload.size());
    }

    void close() {
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
        buffer_.clear();
    }

    // Drain any currently available bytes and append complete lines to `out_lines`.
    void poll_lines(std::vector<std::string>& out_lines) {
        out_lines.clear();
        if (fd_ < 0) return;

        char chunk[4096];
        for (;;) {
            const ssize_t n = ::recv(fd_, chunk, sizeof(chunk), 0);
            if (n > 0) {
                buffer_.append(chunk, static_cast<size_t>(n));
            } else if (n == 0) {
                close();
                return;
            } else {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                }
                close();
                return;
            }
        }

        size_t nl = 0;
        while ((nl = buffer_.find('\n')) != std::string::npos) {
            out_lines.push_back(buffer_.substr(0, nl));
            buffer_.erase(0, nl + 1);
        }
    }

private:
    int fd_ = -1;
    std::string buffer_;
};

} // namespace opents4::protocol
