#pragma once

#include "telemetry.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <cstdint>

class TelemetryServer {
public:
    TelemetryServer() = default;
    ~TelemetryServer();

    void start(uint16_t port);
    void stop();

protected:
    virtual void on_telemetry(const Telemetry& t);  // overridable for Phase 4

private:
    void accept_loop();
    void handle_client(int client_fd);
    void log(const std::string& msg);

    int                      server_fd_{-1};
    std::atomic<bool>        running_{false};
    std::thread              accept_thread_;
    std::vector<std::thread> client_threads_;
    std::mutex               clients_mutex_;
    std::mutex               log_mutex_;
};
