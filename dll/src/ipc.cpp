#include "ipc.h"

#include <ws2tcpip.h>

namespace {

bool recvExact(SOCKET s, char* buffer, int length) {
    int received = 0;
    while (received < length) {
        int n = ::recv(s, buffer + received, length - received, 0);
        if (n <= 0) return false;
        received += n;
    }
    return true;
}

} // namespace

IPCClient::IPCClient(std::string host, uint16_t port)
    : m_host(std::move(host)), m_port(port) {
    WSADATA wsa{};
    ::WSAStartup(MAKEWORD(2, 2), &wsa);
}

IPCClient::~IPCClient() {
    disconnect();
    ::WSACleanup();
}

void IPCClient::disconnect() {
    if (m_socket != INVALID_SOCKET) {
        ::closesocket(m_socket);
        m_socket = INVALID_SOCKET;
    }
}

bool IPCClient::connectOnce() {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;
    std::string port = std::to_string(m_port);
    if (::getaddrinfo(m_host.c_str(), port.c_str(), &hints, &result) != 0) {
        return false;
    }

    SOCKET s = ::socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    bool ok = s != INVALID_SOCKET &&
              ::connect(s, result->ai_addr, static_cast<int>(result->ai_addrlen)) == 0;
    ::freeaddrinfo(result);

    if (!ok) {
        if (s != INVALID_SOCKET) ::closesocket(s);
        return false;
    }

    int timeoutMs = 50; // never stall the game thread for more than 50 ms
    ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<char*>(&timeoutMs), sizeof(timeoutMs));
    ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO,
                 reinterpret_cast<char*>(&timeoutMs), sizeof(timeoutMs));

    m_socket = s;
    return true;
}

bool IPCClient::exchange(const BotState& state, BotParams& out) {
    using clock = std::chrono::steady_clock;

    if (m_socket == INVALID_SOCKET) {
        auto now = clock::now();
        if (now - m_lastTry < std::chrono::milliseconds(500)) return false;
        m_lastTry = now;
        if (!connectOnce()) return false;
    }

    if (::send(m_socket, reinterpret_cast<const char*>(&state),
               sizeof(state), 0) != sizeof(state)) {
        disconnect();
        return false;
    }

    if (!recvExact(m_socket, reinterpret_cast<char*>(&out), sizeof(out))) {
        disconnect();
        return false;
    }
    return true;
}
