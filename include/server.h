#pragma once

#include "anomaly_detector.h"
#include "dashboard.h"
#include "telemetry.h"

#include <openssl/ssl.h>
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

    // cert_file / key_file: paths to PEM certificate and private key
    void start(uint16_t port,
               const std::string& cert_file = "certs/server.crt",
               const std::string& key_file  = "certs/server.key");
    void stop();

    const AnomalyDetector& detector() const { return detector_; }

private:
    void on_telemetry(const Telemetry& t);
    void accept_loop();
    void handle_client(int client_fd);
    void log(const std::string& msg);
    void log_anomaly(const AnomalyEvent& ev);

    int                      server_fd_{-1};
    SSL_CTX*                 ssl_ctx_{nullptr};
    std::atomic<bool>        running_{false};
    std::thread              accept_thread_;
    std::vector<std::thread> client_threads_;
    std::mutex               clients_mutex_;
    std::mutex               log_mutex_;
    AnomalyDetector          detector_;
    Dashboard                dashboard_;
};
