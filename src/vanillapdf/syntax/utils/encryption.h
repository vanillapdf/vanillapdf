#ifndef _ENCRYPTION_H
#define _ENCRYPTION_H

#include "syntax/utils/syntax_fwd.h"

#include "utils/buffer.h"
#include "utils/encryption_key_interface.h"

namespace vanillapdf {
namespace syntax {

extern const uint8_t HARDCODED_PDF_PAD[];
extern const uint8_t AES_ADDITIONAL_SALT[];

enum class EncryptionAlgorithm {
    Undefined = 0,
    None,
    RC4,
    AES
};

// What to do with a string entry of the standard security handler that is shorter than the specification requires
enum class ShortValueHandling {
    Undefined = 0,
    PadWithZeros,
    Reject
};

// The access that unlocking an encrypted file grants.
// The user access permissions apply to User, Owner has full access.
// The values are ordered from the least to the most access, File::SetEncryptionKey compares them.
enum class EncryptionAccess {
    None = 0,
    User,
    Owner
};

class EncryptionUtils {
public:
    // Lengths of the string entries of the standard security handler (ISO 32000-2, Table 21)
    static constexpr types::size_type VALIDATION_VALUE_LENGTH = 32;     // /O and /U, revision 2 to 4
    static constexpr types::size_type VALIDATION_VALUE_LENGTH_R6 = 48;  // /O and /U, revision 6
    static constexpr types::size_type ENCRYPTED_KEY_LENGTH_R6 = 32;     // /OE and /UE, revision 6
    static constexpr types::size_type PERMISSIONS_VALUE_LENGTH_R6 = 16; // /Perms, revision 6

    // Lengths of the enveloped data of a recipient of the public-key security handler:
    // a 20-byte seed, followed by the 4 bytes of the user access permissions of the recipient
    static constexpr types::size_type RECIPIENT_SEED_LENGTH = 20;
    static constexpr types::size_type RECIPIENT_PERMISSIONS_LENGTH = 4;
    static constexpr types::size_type RECIPIENT_ENVELOPED_DATA_LENGTH = RECIPIENT_SEED_LENGTH + RECIPIENT_PERMISSIONS_LENGTH;

    // ISO 32000-2 Table 24: bit 2 of the permissions of a recipient
    // permits to change the encryption and enables all other permissions
    static constexpr uint32_t RECIPIENT_PERMISSION_CHANGE_ENCRYPTION = 0x2;

    // Brings a string entry of the standard security handler to the length that the specification requires.
    // A longer value is truncated: Acrobat writes /O and /U longer than 48 bytes for revision 6.
    // A shorter value is padded with zeros, or rejected with ParseException.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/739
    static BufferPtr NormalizeSecurityHandlerValue(
        const Buffer& value,
        types::size_type length,
        const std::string& entry_name,
        ShortValueHandling short_value_handling);

    // Returns the key length in bits for revision 2 to 4 of the standard security handler.
    //
    // Rules:
    //
    //   Case                                         Result                   Log
    //   -------------------------------------------  -----------------------  ---------------------------------
    //   Revision 2                                   40 bits                  warning if /Length is not 40
    //   No /Length                                   revision 3: 40 bits      -
    //                                                revision 4: 128 bits
    //   /Length 1 to 39                              taken as bytes, x 8      warning
    //   Not a multiple of 8, or outside 40 to 128    ParseException           error
    //
    // Revision 6 does not use /Length and does not call this function.
    //
    // Why:
    //
    // The specification (ISO 32000-1, Table 20) defines /Length as the key length in bits,
    // "a multiple of 8, in the range 40 to 128", 40 by default, and only for /V 2 and /V 3.
    // Revision 2 derives a 40-bit key in any case: Algorithm 2 takes n = 5 bytes for revision 2.
    //
    // Documents do not always follow it. Writers put the length in bytes (/Length 16 for 128 bits),
    // or set a /Length that does not match revision 2. Before these rules, Vanilla.PDF used
    // /Length / 8, clamped to the 16 bytes of the MD5 digest, for every revision:
    //
    //   Document                     Before                                       Now
    //   ---------------------------  -------------------------------------------  -------------------------
    //   Revision 2, /Length 128      password accepted, 16-byte key instead of 5:  opens, decrypts
    //                                every string decrypts to garbage
    //   Revision 3, /Length 16       2-byte key, the password is refused           opens, decrypts
    //   Revision 4, no /Length       40-bit default, the password is refused       opens, decrypts
    //   /Length 129, 256, 0, -128    meaningless key, the password is refused      ParseException
    //
    // Other readers, checked in their source in December 2026:
    //
    //   Reader       Below 40              Not a multiple of 8, or outside 40-128   Revision 2
    //   -----------  --------------------  ---------------------------------------  -------------------
    //   MuPDF        bytes, x 8            error "invalid encryption key length"    -
    //   pdf.js       bytes, x 8 (*)        FormatError "invalid key length"         -
    //   iText        -                     PdfException ILLEGAL_LENGTH_VALUE        -
    //   PDFium       bytes, x 8 (*)        document rejected (RC4 key not 5-16)     -
    //   PDFBox       IOException           not checked                              /V 1 uses 40 bits
    //   Ghostscript  -                     warning, 128 bits                        not 40: error, 40
    //   Poppler      -                     clamped to 16 bytes, no message          always 40 bits (**)
    //   qpdf         -                     128 bits, no message                     -
    //
    //   (*)  for the /Length of the crypt filter
    //   (**) "revision 2 forces a 40-bit key - some buggy PDF generators set the Length value incorrectly"
    //
    // Most readers reject a broken length (MuPDF, pdf.js, iText, PDFium, PDFBox), so Vanilla.PDF reports it
    // as a damaged document instead of guessing a key. The bytes rule follows MuPDF, PDFium and pdf.js, and
    // the fixed 40 bits for revision 2 follow the specification, Poppler and Ghostscript. Every correction is
    // logged, so that a document that opens only because of a correction can be found in the log.
    static int32_t ResolveKeyLength(const syntax::DictionaryObject& encryption_dictionary);

    static BufferPtr ComputeObjectKey(
        const Buffer& key,
        types::big_uint objNumber,
        types::ushort genNumber,
        EncryptionAlgorithm alg);

    static BufferPtr PadTruncatePassword(const Buffer& password);
    static BufferPtr ComputeRC4(const Buffer& key, const Buffer& data);
    static BufferPtr ComputeRC4(const Buffer& key, types::size_type key_length, const Buffer& data);

    static BufferPtr ComputeMD5(const Buffer& data);
    static BufferPtr ComputeMD5(const Buffer& data, types::size_type length);
    static BufferPtr ComputeSHA256(const Buffer& data);
    static BufferPtr ComputeSHA384(const Buffer& data);
    static BufferPtr ComputeSHA512(const Buffer& data);

    static BufferPtr AESDecrypt(const Buffer& key, const Buffer& data);
    static BufferPtr AESDecrypt(const Buffer& key, types::size_type key_length, const Buffer& data);
    static BufferPtr AESEncrypt(const Buffer& key, const Buffer& data);
    static BufferPtr AESEncrypt(const Buffer& key, types::size_type key_length, const Buffer& data);

    static BufferPtr AESEncryptCBC_ZeroIV(const Buffer& key, const Buffer& data);
    static BufferPtr AESDecryptCBC_ZeroIV(const Buffer& key, const Buffer& data);
    static BufferPtr AESEncryptECB(const Buffer& key, const Buffer& data);
    static BufferPtr AESDecryptECB(const Buffer& key, const Buffer& data);

    static BufferPtr DecryptEnvelopedData(const syntax::ArrayObject<syntax::StringObjectPtr>& recipients, IEncryptionKey& key);
    // key_length is the key length in bits from ResolveKeyLength
    static BufferPtr ComputeAuthenticationOwnerData(
        const Buffer& pad_password,
        const syntax::DictionaryObject& encryption_dictionary,
        int32_t key_length);

    // Also returns the user access permissions of the recipient,
    // which follow the seed in the enveloped data
    static BufferPtr GetRecipientKey(
        const syntax::ArrayObject<syntax::StringObjectPtr>& recipients,
        const syntax::IntegerObject& length_bits,
        EncryptionAlgorithm algorithm,
        IEncryptionKey& key,
        uint32_t& recipient_permissions);

    // ISO 32000 Algorithm 3, step (a): the owner password, or the user password when there is no owner password.
    // An empty owner password would unlock the document with owner access without knowing the user password.
    static BufferPtr GetEffectiveOwnerPassword(const Buffer& user_password, const Buffer& owner_password);

    // Builds a complete standard security handler dictionary for the requested algorithm and
    // key length, deriving the /O, /U (and for revision 6 the /OE, /UE, /Perms) entries and
    // declaring a crypt filter where the algorithm requires one. Throws InvalidParameterException
    // for algorithm and key length combinations the standard security handler cannot express.
    // An empty owner password is replaced with the user password, see GetEffectiveOwnerPassword.
    static syntax::DictionaryObjectPtr CreateEncryptionDictionary(
        const Buffer& document_id,
        const Buffer& user_password,
        const Buffer& owner_password,
        EncryptionAlgorithm algorithm,
        int32_t key_length,
        int32_t permissions);

    static BufferPtr GenerateOwnerEncryptionKey(
        const Buffer& document_id,
        const Buffer& owner_password,
        const Buffer& user_password,
        EncryptionAlgorithm algorithm,
        int32_t key_length,
        uint32_t permissions,
        int32_t revision);

    static BufferPtr GenerateUserEncryptionKey(
        const Buffer& document_id,
        const Buffer& user_password,
        const Buffer& owner_data,
        EncryptionAlgorithm algorithm,
        int32_t key_length,
        int32_t permissions,
        int32_t revision);

    static bool CheckKey(
        const Buffer& input,
        const Buffer& document_id,
        const Buffer& owner_data,
        const Buffer& user_data,
        uint32_t permissions,
        int32_t revision,
        int32_t key_length,
        Buffer& decryption_key);

    static BufferPtr CalculateDecryptionKeyDigest(
        const Buffer& input,
        const Buffer& document_id,
        const Buffer& owner_data,
        uint32_t permissions);

    static BufferPtr CalculateDecryptionCompareDataV3(
        BufferPtr decryption_key_digest,
        const Buffer& document_id,
        int32_t key_length);

    static BufferPtr GenerateRandomData(int length);

    // R=6 (ISO 32000-2) key derivation and verification
    struct EncryptionDataR6 {
        BufferPtr file_encryption_key;  // 32 bytes
        BufferPtr u_value;              // 48 bytes
        BufferPtr ue_value;             // 32 bytes
        BufferPtr o_value;              // 48 bytes
        BufferPtr oe_value;             // 32 bytes
        BufferPtr perms_value;          // 16 bytes
    };

    static BufferPtr ComputeHashR6(
        const Buffer& password,
        const Buffer& salt,
        const Buffer& u_value);

    static EncryptionDataR6 GenerateEncryptionDataR6(
        const Buffer& user_password,
        const Buffer& owner_password,
        int32_t permissions);

    static bool CheckKeyR6(
        const Buffer& password,
        const Buffer& u_value,
        const Buffer& ue_value,
        const Buffer& o_value,
        const Buffer& oe_value,
        const Buffer& perms_value,
        Buffer& decryption_key,
        EncryptionAccess& access_type);
};

} // syntax
} // vanillapdf

#endif /* _ENCRYPTION_H */
