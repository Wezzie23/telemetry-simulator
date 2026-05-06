#include "auth.h"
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

    std::vector<std::thread> threads;

    // 3 legitimate sensors — correct PSK, normal telemetry
    for (int i = 1; i <= 3; ++i) {
        std::string id = "sensor-0" + std::to_string(i);
        threads.emplace_back([id]() {
            Device dev(id, DeviceType::DEVICE_SENSOR, "127.0.0.1", 9000);
            dev.run(8, 300);
        });
    }

    // Rogue device — correct PSK, impossible telemetry values + flooding
    threads.emplace_back([]() {
        RogueDevice rogue("rogue-01", "127.0.0.1", 9000);
        rogue.run(120, 0);
    });

    // Impostor — wrong PSK, should be rejected before sending any telemetry
    threads.emplace_back([]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        Device impostor("impostor-01", DeviceType::DEVICE_SENSOR,
                        "127.0.0.1", 9000, "wrong-key-definitely-not-right");
        impostor.run(5, 300);
    });

    for (auto& t : threads) t.join();

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    server.stop();

    std::cout << "\n[main] all devices finished — simulator shutdown.\n";
    return 0;
}
