#include <aerocommand/communication/udp.hpp>

#include <stdexcept>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace aerocommand::communication {
namespace {
#ifdef _WIN32
using SocketHandle = SOCKET;
using AddressLength = int;
constexpr auto invalid_socket = INVALID_SOCKET;
int socket_error() {
    return WSAGetLastError();
}
void close_socket(SocketHandle socket) {
    closesocket(socket);
}
class Runtime final {
  public:
    Runtime() {
        WSADATA data{};
        const int result = WSAStartup(MAKEWORD(2, 2), &data);
        if (result != 0) {
            throw std::runtime_error{"WSAStartup failed: " + std::to_string(result)};
        }
        if (data.wVersion != MAKEWORD(2, 2)) {
            WSACleanup();
            throw std::runtime_error{"Winsock 2.2 is required"};
        }
    }
    ~Runtime() { WSACleanup(); }
    Runtime(const Runtime &) = delete;
    Runtime &operator=(const Runtime &) = delete;
};
#else
using SocketHandle = int;
using AddressLength = socklen_t;
constexpr auto invalid_socket = -1;
int socket_error() {
    return errno;
}
void close_socket(SocketHandle socket) {
    close(socket);
}
class Runtime {};
#endif
[[noreturn]] void fail(const char *operation) {
    const int error = socket_error();
    throw std::runtime_error{std::string{operation} + " failed (socket error " +
                             std::to_string(error) + ")"};
}
class Socket final {
  public:
    Socket() : handle_{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)} {
        if (handle_ == invalid_socket) {
            fail("UDP socket creation");
        }
    }
    ~Socket() { close_socket(handle_); }
    Socket(const Socket &) = delete;
    Socket &operator=(const Socket &) = delete;
    [[nodiscard]] SocketHandle get() const { return handle_; }

  private:
    // Must initialize before socket() and be destroyed after closesocket().
    [[no_unique_address]] Runtime runtime_;
    SocketHandle handle_;
};
constexpr std::size_t max_datagram = 65507;
} // namespace

struct UdpSender::Impl {
    Socket socket;
    sockaddr_in destination{};
    Impl(const std::string &host, std::uint16_t port) {
        if (host.empty() || host.find('\0') != std::string::npos || port == 0) {
            throw std::invalid_argument{"UDP destination requires a host and port 1..65535"};
        }
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        hints.ai_protocol = IPPROTO_UDP;
        addrinfo *raw = nullptr;
        const auto service = std::to_string(port);
        const int result = getaddrinfo(host.c_str(), service.c_str(), &hints, &raw);
        if (result != 0) {
            throw std::runtime_error{"UDP host resolution failed for " + host + ": " +
                                     std::to_string(result)};
        }
        const std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> addresses{raw, &freeaddrinfo};
        if (!addresses || addresses->ai_addrlen != sizeof(destination)) {
            throw std::runtime_error{"UDP host has no IPv4 destination"};
        }
        destination = *reinterpret_cast<const sockaddr_in *>(addresses->ai_addr);
    }
};
UdpSender::UdpSender(const std::string &host, std::uint16_t port)
    : impl_{std::make_unique<Impl>(host, port)} {}
UdpSender::~UdpSender() = default;
bool UdpSender::destination_is_loopback() const {
    return (ntohl(impl_->destination.sin_addr.s_addr) >> 24) == 127;
}
void UdpSender::send(std::span<const std::uint8_t> bytes) {
    if (bytes.size() > max_datagram) {
        throw std::length_error{"UDP payload exceeds 65507 bytes"};
    }
    // This cast bridges the OS byte-buffer API; no object is serialized here.
    const auto result = sendto(
        impl_->socket.get(), bytes.empty() ? "" : reinterpret_cast<const char *>(bytes.data()),
        static_cast<int>(bytes.size()), 0, reinterpret_cast<const sockaddr *>(&impl_->destination),
        sizeof(impl_->destination));
    if (result < 0) {
        fail("UDP sendto");
    }
    if (static_cast<std::size_t>(result) != bytes.size()) {
        throw std::runtime_error{"UDP sendto returned a partial datagram"};
    }
}

struct UdpReceiver::Impl {
    Socket socket;
    std::uint16_t port{};
    Impl(const std::string &address, std::uint16_t requested_port) {
        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_port = htons(requested_port);
        if (address.find('\0') != std::string::npos ||
            inet_pton(AF_INET, address.c_str(), &local.sin_addr) != 1) {
            throw std::invalid_argument{"UDP bind address must be numeric IPv4"};
        }
#ifdef _WIN32
        const int exclusive = 1;
        if (setsockopt(socket.get(), SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                       reinterpret_cast<const char *>(&exclusive), sizeof(exclusive)) != 0) {
            fail("UDP exclusive bind option");
        }
#endif
        if (bind(socket.get(), reinterpret_cast<const sockaddr *>(&local), sizeof(local)) != 0) {
            fail("UDP bind");
        }
        AddressLength length = sizeof(local);
        if (getsockname(socket.get(), reinterpret_cast<sockaddr *>(&local), &length) != 0) {
            fail("UDP getsockname");
        }
        port = ntohs(local.sin_port);
        // A readiness race must never turn a bounded receive into a blocking call.
#ifdef _WIN32
        u_long nonblocking = 1;
        if (ioctlsocket(socket.get(), FIONBIO, &nonblocking) != 0) {
            fail("UDP nonblocking mode");
        }
#else
        const int flags = fcntl(socket.get(), F_GETFL, 0);
        if (flags == -1 || fcntl(socket.get(), F_SETFL, flags | O_NONBLOCK) == -1) {
            fail("UDP nonblocking mode");
        }
#endif
    }
};
UdpReceiver::UdpReceiver(const std::string &address, std::uint16_t port)
    : impl_{std::make_unique<Impl>(address, port)} {}
UdpReceiver::~UdpReceiver() = default;
std::uint16_t UdpReceiver::local_port() const {
    return impl_->port;
}
std::vector<std::uint8_t> UdpReceiver::receive(std::size_t capacity,
                                               std::chrono::milliseconds timeout) {
    if (capacity == 0 || capacity > max_datagram || timeout.count() < 0 ||
        timeout > std::chrono::seconds{60}) {
        throw std::invalid_argument{
            "UDP receive requires capacity 1..65507 and timeout 0..60000 ms"};
    }
    fd_set readable{};
    FD_ZERO(&readable);
#ifndef _WIN32
    if (impl_->socket.get() >= FD_SETSIZE) {
        throw std::runtime_error{"UDP socket exceeds select descriptor limit"};
    }
#endif
    FD_SET(impl_->socket.get(), &readable);
    timeval wait{static_cast<long>(timeout.count() / 1000),
                 static_cast<long>((timeout.count() % 1000) * 1000)};
#ifdef _WIN32
    const int ready = select(0, &readable, nullptr, nullptr, &wait);
#else
    const int ready = select(impl_->socket.get() + 1, &readable, nullptr, nullptr, &wait);
#endif
    if (ready < 0) {
        fail("UDP receive select");
    }
    if (ready == 0) {
        throw ReceiveTimeout{};
    }
    // One extra byte detects truncation on POSIX; Windows reports WSAEMSGSIZE too.
    std::vector<std::uint8_t> bytes(capacity + 1);
    const auto received = recvfrom(impl_->socket.get(), reinterpret_cast<char *>(bytes.data()),
                                   static_cast<int>(bytes.size()), 0, nullptr, nullptr);
    if (received < 0) {
#ifdef _WIN32
        if (socket_error() == WSAEMSGSIZE) {
            throw std::length_error{"UDP datagram exceeds receive capacity"};
        }
#endif
        fail("UDP recvfrom");
    }
    if (static_cast<std::size_t>(received) > capacity) {
        throw std::length_error{"UDP datagram exceeds receive capacity"};
    }
    bytes.resize(static_cast<std::size_t>(received));
    return bytes;
}
} // namespace aerocommand::communication
