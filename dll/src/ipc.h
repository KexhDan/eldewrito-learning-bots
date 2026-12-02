#pragma once
#include <chrono>
#include <string>
#include <winsock2.h>

#include "protocol.h"

class IPCClient {
public:
    IPCClient(std::string host, uint16_t port);
    ~IPCClient();

    IPCClient(const IPCClient&) = delete;
    IPCClient& operator=(const IPCClient&) = delete;

    // Sends one state and waits for one params packet.
    // Returns false if the trainer is not available; caller keeps last params.
    bool exchange(const BotState& state, BotParams& out);

    bool connected() const { return m_socket != INVALID_SOCKET; }

private:
    bool connectOnce();
    void disconnect();

    std::string  m_host;
    uint16_t     m_port;
    SOCKET       m_socket = INVALID_SOCKET;
    std::chrono::steady_clock::time_point m_lastTry{};
};
