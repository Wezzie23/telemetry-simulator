#pragma once

#include "device.h"

// Simulates a malfunctioning / malicious device.
// Sends physically impossible telemetry values and floods the server
// with rapid bursts of messages to stress the anomaly detector.
class RogueDevice : public Device {
public:
    RogueDevice(std::string device_id, std::string host, uint16_t port);

    // Ignores interval_ms — floods with BURST_SIZE packets at FLOOD_INTERVAL_MS,
    // then pauses briefly, until num_readings total have been sent.
    void run(int num_readings, int interval_ms) override;

protected:
    Telemetry generate_reading() const override;

private:
    static constexpr int FLOOD_INTERVAL_MS  = 15;   // ms between packets within a burst
    static constexpr int BURST_SIZE         = 10;   // packets per burst
    static constexpr int BETWEEN_BURST_MS   = 80;   // ms pause between bursts
};
