#pragma once

#include "anomaly_detector.h"
#include "telemetry.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class TelemetryServer {
public:
    TelemetryServer() = default;
    ~TelemetryServer();

    void start(uint16_t port);
    void stop();

    // Expose detector for Phase 7 web dashboard
    const AnomalyDetector& detector() const { return detector_; }

private:
    void on_telemetry(const Telemetry& t);
    void accept_loop();
    void handle_client(int client_fd);
    void log(const std::string& msg);
    void log_anomaly(const AnomalyEvent& ev);

    int                      server_fd_{-1};
    std::atomic<bool>        running_{false};
    std::thread              accept_thread_;
    std::vector<std::thread> client_threads_;
    std::mutex               clients_mutex_;
    std::mutex               log_mutex_;
    AnomalyDetector          detector_;
};
