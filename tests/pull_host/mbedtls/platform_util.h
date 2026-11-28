#pragma once
#include <openssl/crypto.h>
#define mbedtls_platform_zeroize OPENSSL_cleanse
