#include "auth.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

#include <stdexcept>

Nonce generate_nonce() {
    Nonce n;
    if (RAND_bytes(n.data(), static_cast<int>(NONCE_SIZE)) != 1)
        throw std::runtime_error("RAND_bytes() failed — OpenSSL entropy unavailable");
    return n;
}

HmacHash compute_hmac(const Nonce&       nonce,
                       const std::string& device_id,
                       const std::string& psk) {
    // Input = nonce bytes || device_id bytes
    std::vector<uint8_t> input(nonce.begin(), nonce.end());
    input.insert(input.end(), device_id.begin(), device_id.end());

    HmacHash     result{};
    unsigned int outlen = HMAC_SIZE;

    HMAC(EVP_sha256(),
         psk.data(),    static_cast<int>(psk.size()),
         input.data(),  input.size(),
         result.data(), &outlen);

    return result;
}

bool verify_hmac(const HmacHash&    received,
                 const Nonce&       nonce,
                 const std::string& device_id,
                 const std::string& psk) {
    auto expected = compute_hmac(nonce, device_id, psk);
    // CRYPTO_memcmp runs in constant time regardless of where bytes differ
    return CRYPTO_memcmp(received.data(), expected.data(), HMAC_SIZE) == 0;
}
