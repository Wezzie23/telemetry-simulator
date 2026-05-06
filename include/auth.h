#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

static constexpr size_t NONCE_SIZE = 32;
static constexpr size_t HMAC_SIZE  = 32;  // SHA-256 output length

using Nonce    = std::array<uint8_t, NONCE_SIZE>;
using HmacHash = std::array<uint8_t, HMAC_SIZE>;

// Global pre-shared key — in production each device has its own, securely provisioned
inline const std::string PRE_SHARED_KEY = "telemetry-psk-2024";

// Wire format for the device's auth reply (sent after receiving the server's nonce)
#pragma pack(push, 1)
struct AuthResponse {
    char    device_id[32];
    uint8_t hmac[HMAC_SIZE];
};
#pragma pack(pop)

// Auth result byte sent by server
static constexpr uint8_t AUTH_ACCEPT = 0x01;
static constexpr uint8_t AUTH_REJECT = 0x00;

Nonce    generate_nonce();

// HMAC-SHA256(nonce || device_id, psk)
HmacHash compute_hmac(const Nonce&       nonce,
                       const std::string& device_id,
                       const std::string& psk = PRE_SHARED_KEY);

// Constant-time comparison to prevent timing attacks
bool verify_hmac(const HmacHash&    received,
                 const Nonce&       nonce,
                 const std::string& device_id,
                 const std::string& psk = PRE_SHARED_KEY);
