#pragma once

#include <openssl/ssl.h>
#include <string>

// RAII owner for an SSL* — shuts down and frees on destruction
class SslHandle {
public:
    explicit SslHandle(SSL* ssl) : ssl_(ssl) {}
    ~SslHandle() {
        if (ssl_) {
            SSL_shutdown(ssl_);
            SSL_free(ssl_);
        }
    }
    SslHandle(const SslHandle&)            = delete;
    SslHandle& operator=(const SslHandle&) = delete;

    SSL* get() const { return ssl_; }

private:
    SSL* ssl_;
};

// Build a server SSL_CTX from PEM cert + key files; enforces TLS 1.2 minimum
SSL_CTX* create_server_ctx(const std::string& cert_file,
                            const std::string& key_file);

// Build a client SSL_CTX; skips certificate verification (self-signed cert)
SSL_CTX* create_client_ctx();

// Read exactly `len` bytes from ssl (emulates MSG_WAITALL semantics)
bool ssl_read_all(SSL* ssl, void* buf, int len);

// Write exactly `len` bytes to ssl
bool ssl_write_all(SSL* ssl, const void* buf, int len);
