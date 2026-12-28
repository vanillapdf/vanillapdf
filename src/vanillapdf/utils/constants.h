#ifndef _CONSTANTS_H
#define _CONSTANTS_H

#include "vanillapdf/c_types.h"

namespace vanillapdf {
namespace types {

// Forward type definitions from C API
typedef ::real_type real;
typedef ::ushort_type ushort;
typedef ::size_type size_type;
typedef ::bigint_type big_int;
typedef ::biguint_type big_uint;

// Custom internal types
typedef ::offset_type stream_offset;
typedef ::offset_type stream_size;

} // types

namespace constant {

// General constants
extern const int BUFFER_SIZE;
extern const uint32_t TOKENIZER_CACHE_SIZE;
extern const types::stream_offset BAD_OFFSET;
extern const types::ushort MAX_GENERATION_NUMBER;

// Compiler time required
const uint32_t MAX_MESSAGE_SIZE = 256;

// The dimensions of an image are declared by the document and are independent of the
// amount of data behind them, so they cannot be trusted to describe an allocation the
// machine can serve. The value is fixed by the build through VANILLAPDF_MAX_IMAGE_SIZE.
#ifndef VANILLAPDF_MAX_IMAGE_SIZE
#define VANILLAPDF_MAX_IMAGE_SIZE 0x40000000
#endif

constexpr types::big_uint MAX_IMAGE_SIZE = VANILLAPDF_MAX_IMAGE_SIZE;

// Arrays and dictionaries are parsed recursively, so the nesting declared by the
// document decides how much stack the parser uses. The form field hierarchy is
// walked recursively too and has the same limit. The value is fixed by the build
// through VANILLAPDF_MAX_NESTING_DEPTH.
#ifndef VANILLAPDF_MAX_NESTING_DEPTH
#define VANILLAPDF_MAX_NESTING_DEPTH 256
#endif

constexpr types::size_type MAX_NESTING_DEPTH = VANILLAPDF_MAX_NESTING_DEPTH;

// FNV-1a hash parameters (64-bit)
constexpr size_t FNV1A_OFFSET_BASIS = 14695981039346656037ULL;
constexpr size_t FNV1A_PRIME = 1099511628211ULL;

} // constant
} // vanillapdf

#endif /* _CONSTANTS_H */
