#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
typedef CC_SHA256_CTX host_sha256;
#define HOST_HASH_START CC_SHA256_Init
#define HOST_HASH_UPDATE CC_SHA256_Update
#define HOST_HASH_FINISH CC_SHA256_Final
#else
#include <openssl/sha.h>
typedef SHA256_CTX host_sha256;
#define HOST_HASH_START SHA256_Init
#define HOST_HASH_UPDATE SHA256_Update
#define HOST_HASH_FINISH SHA256_Final
#endif

typedef host_sha256 psa_hash_operation_t;
#define PSA_HASH_OPERATION_INIT {0}
#define PSA_SUCCESS 0
#define PSA_ALG_SHA_256 1
static inline int psa_hash_setup(psa_hash_operation_t *ctx,int algorithm){
    return algorithm==PSA_ALG_SHA_256&&HOST_HASH_START(ctx)?PSA_SUCCESS:-1;
}
static inline int psa_hash_update(psa_hash_operation_t *ctx,const uint8_t *data,size_t size){
    return HOST_HASH_UPDATE(ctx,data,size)?PSA_SUCCESS:-1;
}
static inline int psa_hash_finish(psa_hash_operation_t *ctx,uint8_t *digest,size_t size,size_t *written){
    if(size<32||!HOST_HASH_FINISH(digest,ctx))return -1;
    *written=32;
    return PSA_SUCCESS;
}
static inline int psa_hash_abort(psa_hash_operation_t *ctx){(void)ctx;return PSA_SUCCESS;}
