#pragma once

#include "anomaly_detector.h"
#include "telemetry.h"

#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

// Forward declare to keep httplib.h out of every translation unit that includes
// this header — only dashboard.cpp pulls in the full single-header library.
namespace httplib { class Server; }

class Dashboard {
public:
    Dashboard();
    ~Dashboard();   // defined in .cpp where httplib.h is fully included

    void start(uint16_t port);
    void stop();

    // Called by TelemetryServer::on_telemetry() after each packet is processed
    void update(const Telemetry& t, const std::vector<AnomalyEvent>& events);

private:
    std::string make_events_json()    const;
    std::string make_anomalies_json() const;

    struct DeviceState {
        Telemetry latest{};
        bool      in_anomaly{false};
    };

    mutable std::mutex                            mutex_;
    std::unordered_map<std::string, DeviceState>  states_;
    std::deque<AnomalyEvent>                      anomaly_log_;
    int                                           total_anomalies_{0};

    std::unique_ptr<httplib::Server>              http_;
    std::thread                                   http_thread_;
    std::atomic<bool>                             running_{false};
};
