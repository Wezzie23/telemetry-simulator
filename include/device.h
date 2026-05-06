#pragma once

#include "auth.h"
#include "telemetry.h"

#include <cstdint>
#include <string>

class Device {
public:
    Device(std::string device_id, DeviceType type,
           std::string host, uint16_t port,
           std::string psk = PRE_SHARED_KEY);
    virtual ~Device() = default;

    virtual void run(int num_readings, int interval_ms);

protected:
    virtual Telemetry generate_reading() const;

    // Performs the HMAC challenge-response handshake on an already-connected fd.
    // Returns true if the server accepted the device; logs and returns false on failure.
    bool authenticate(int fd) const;

    std::string device_id_;
    DeviceType  device_type_;
    std::string host_;
    uint16_t    port_;
    std::string psk_;
};
