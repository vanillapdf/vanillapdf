#ifndef _MESSAGE_DIGEST_ALGORITHM_H
#define _MESSAGE_DIGEST_ALGORITHM_H

namespace vanillapdf {

enum class MessageDigestAlgorithm {
    Undefined = 0,
    MDNULL,
    MD2,
    MD4,
    MD5,
    SHA1,
    SHA224,
    SHA256,
    SHA384,
    SHA512,
    MDC2,
    RIPEMD160,
    WHIRLPOOL,

    // SHA-3 family (FIPS 202), see ISO/TS 32001
    SHA3_256,
    SHA3_384,
    SHA3_512
};

} // vanillapdf

#endif /* _MESSAGE_DIGEST_ALGORITHM_H */
