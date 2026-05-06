#include "device.h"
#include "rogue_device.h"
#include "server.h"

#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

int main() {
    std::cout << "Telemetry Simulator initialised\n\n";

    TelemetryServer server;
    server.start(9000);

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // Normal sensors: 8 readings × 300ms ≈ 2.4 s
    constexpr int SENSOR_READINGS  = 8;
    constexpr int SENSOR_INTERVAL  = 300;

    // Rogue device: 120 readings in rapid bursts of 10 (15ms intra-burst,
    // 80ms inter-burst) ≈ 2.3 s total — runs concurrently with sensors
    constexpr int ROGUE_READINGS   = 120;

    std::vector<std::thread> threads;

    for (int i = 1; i <= 3; ++i) {
        std::string id = "sensor-0" + std::to_string(i);
        threads.emplace_back([id]() {
            Device dev(id, DeviceType::DEVICE_SENSOR, "127.0.0.1", 9000);
            dev.run(SENSOR_READINGS, SENSOR_INTERVAL);
        });
    }

    threads.emplace_back([]() {
        RogueDevice rogue("rogue-01", "127.0.0.1", 9000);
        rogue.run(ROGUE_READINGS, 0);  // interval ignored — uses burst flooding
    });

    for (auto& t : threads) t.join();

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    server.stop();

    std::cout << "\n[main] all devices finished — simulator shutdown.\n";
    return 0;
}
