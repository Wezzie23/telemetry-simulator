#include <gtest/gtest.h>
#include "auth.h"

TEST(Auth, NonceHasCorrectLength) {
    auto n = generate_nonce();
    EXPECT_EQ(n.size(), NONCE_SIZE);
}

TEST(Auth, TwoNoncesAreDifferent) {
    // Probability of collision is 1/2^256 — effectively impossible
    EXPECT_NE(generate_nonce(), generate_nonce());
}

TEST(Auth, HmacIsDeterministic) {
    Nonce nonce{};
    nonce.fill(0xAB);
    auto h1 = compute_hmac(nonce, "device-01", "test-key");
    auto h2 = compute_hmac(nonce, "device-01", "test-key");
    EXPECT_EQ(h1, h2);
}

TEST(Auth, HmacHasCorrectLength) {
    Nonce nonce = generate_nonce();
    auto hmac = compute_hmac(nonce, "sensor-01", PRE_SHARED_KEY);
    EXPECT_EQ(hmac.size(), HMAC_SIZE);
}

TEST(Auth, VerifyCorrectHmacSucceeds) {
    Nonce nonce = generate_nonce();
    auto hmac = compute_hmac(nonce, "sensor-01", PRE_SHARED_KEY);
    EXPECT_TRUE(verify_hmac(hmac, nonce, "sensor-01", PRE_SHARED_KEY));
}

TEST(Auth, VerifyWrongKeyFails) {
    Nonce nonce = generate_nonce();
    auto hmac = compute_hmac(nonce, "sensor-01", PRE_SHARED_KEY);
    EXPECT_FALSE(verify_hmac(hmac, nonce, "sensor-01", "wrong-key-definitely-not-right"));
}

TEST(Auth, VerifyWrongDeviceIdFails) {
    Nonce nonce = generate_nonce();
    auto hmac = compute_hmac(nonce, "sensor-01", PRE_SHARED_KEY);
    EXPECT_FALSE(verify_hmac(hmac, nonce, "sensor-02", PRE_SHARED_KEY));
}

TEST(Auth, VerifyTamperedNonceFails) {
    Nonce nonce = generate_nonce();
    auto hmac = compute_hmac(nonce, "sensor-01", PRE_SHARED_KEY);
    nonce[0] ^= 0xFF;  // flip all bits in first byte
    EXPECT_FALSE(verify_hmac(hmac, nonce, "sensor-01", PRE_SHARED_KEY));
}

TEST(Auth, VerifyTamperedHmacFails) {
    Nonce nonce = generate_nonce();
    auto hmac = compute_hmac(nonce, "sensor-01", PRE_SHARED_KEY);
    hmac[0] ^= 0xFF;
    EXPECT_FALSE(verify_hmac(hmac, nonce, "sensor-01", PRE_SHARED_KEY));
}

TEST(Auth, DifferentDevicesDifferentHmac) {
    Nonce nonce{};
    nonce.fill(0x42);
    auto h1 = compute_hmac(nonce, "device-01", PRE_SHARED_KEY);
    auto h2 = compute_hmac(nonce, "device-02", PRE_SHARED_KEY);
    EXPECT_NE(h1, h2);
}

TEST(Auth, ImpostorCannotForgePsk) {
    Nonce nonce = generate_nonce();
    // Impostor computes HMAC with wrong key
    auto forged = compute_hmac(nonce, "sensor-01", "attacker-key");
    // Server verifies with the real PSK — must reject
    EXPECT_FALSE(verify_hmac(forged, nonce, "sensor-01", PRE_SHARED_KEY));
}
