#include "rogue_device.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <thread>

RogueDevice::RogueDevice(std::string device_id, std::string host, uint16_t port)
    : Device(std::move(device_id), DeviceType::DEVICE_ROGUE,
             std::move(host), port) {}

void RogueDevice::run(int num_readings, int /*interval_ms*/) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        std::cerr << "[" << device_id_ << "] socket() failed\n";
        return;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port_);
    if (inet_pton(AF_INET, host_.c_str(), &addr.sin_addr) <= 0) {
        std::cerr << "[" << device_id_ << "] invalid host address\n";
        close(fd);
        return;
    }

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "[" << device_id_ << "] connect() failed\n";
        close(fd);
        return;
    }

    // Rogue device authenticates correctly — it's misbehaving, not unauthenticated
    if (!authenticate(fd)) { close(fd); return; }

    std::cout << "[" << device_id_ << "] ROGUE flooding server with "
              << num_readings << " readings\n";

    for (int i = 0; i < num_readings; ++i) {
        Telemetry t = generate_reading();
        if (send(fd, &t, sizeof(t), 0) != static_cast<ssize_t>(sizeof(t))) {
            std::cerr << "[" << device_id_ << "] send() failed at reading " << i << "\n";
            break;
        }

        // Brief pause between bursts; tight loop within each burst
        bool end_of_burst = ((i + 1) % BURST_SIZE == 0);
        auto delay = end_of_burst
            ? std::chrono::milliseconds(BETWEEN_BURST_MS)
            : std::chrono::milliseconds(FLOOD_INTERVAL_MS);
        std::this_thread::sleep_for(delay);
    }

    close(fd);
    std::cout << "[" << device_id_ << "] ROGUE done — disconnected\n";
}

Telemetry RogueDevice::generate_reading() const {
    static thread_local std::mt19937 rng{std::random_device{}()};

    // Physically impossible ranges — designed to trip anomaly detection
    std::uniform_real_distribution<double> temp_dist(500.0, 700.0);   // way above 500°C
    std::uniform_real_distribution<double> pres_dist(-500.0, -50.0);  // negative pressure
    std::uniform_real_distribution<double> vib_dist(100.0, 200.0);    // above 100 m/s²

    Telemetry t{};
    std::strncpy(t.device_id, device_id_.c_str(), sizeof(t.device_id) - 1);
    t.device_type = DeviceType::DEVICE_ROGUE;
    t.timestamp   = now_epoch();
    t.temperature = temp_dist(rng);
    t.pressure    = pres_dist(rng);
    t.vibration   = vib_dist(rng);
    return t;
}
