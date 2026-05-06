#pragma once

#include "telemetry.h"

#include <cstdint>
#include <string>

class Device {
public:
    Device(std::string device_id, DeviceType type,
           std::string host, uint16_t port);
    virtual ~Device() = default;

    // Connect to server, send num_readings packets spaced interval_ms apart, then disconnect
    virtual void run(int num_readings, int interval_ms);

protected:
    virtual Telemetry generate_reading() const;

    std::string device_id_;
    DeviceType  device_type_;
    std::string host_;
    uint16_t    port_;
};
