#pragma once

#include "auth.h"
#include "telemetry.h"

#include <openssl/ssl.h>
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

    // HMAC challenge-response over an established TLS connection.
    // Returns true if the server accepts the device.
    bool authenticate(SSL* ssl) const;

    std::string device_id_;
    DeviceType  device_type_;
    std::string host_;
    uint16_t    port_;
    std::string psk_;
};
