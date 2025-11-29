# ssl module requires one of the TLS libraries below
MICROPY_PY_SSL = 1
# mbedTLS is more up to date and complete implementation, but also
# more bloated.
MICROPY_SSL_AXTLS = 0
MICROPY_SSL_MBEDTLS = 1