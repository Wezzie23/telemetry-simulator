#include "device.h"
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

    // Brief pause to ensure the server socket is ready before devices connect
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    constexpr int NUM_DEVICES  = 3;
    constexpr int NUM_READINGS = 8;
    constexpr int INTERVAL_MS  = 300;

    std::vector<std::thread> device_threads;
    for (int i = 0; i < NUM_DEVICES; ++i) {
        std::string id = "sensor-0" + std::to_string(i + 1);
        device_threads.emplace_back([id]() {
            Device dev(id, DeviceType::DEVICE_SENSOR, "127.0.0.1", 9000);
            dev.run(NUM_READINGS, INTERVAL_MS);
        });
    }

    for (auto& t : device_threads) t.join();

    // Brief pause so server can finish logging the last batch of messages
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    server.stop();
    std::cout << "\n[main] all devices finished — simulator shutdown.\n";
    return 0;
}
