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
    static BufferPtr ComputeAuthenticationOwnerData(const Buffer& pad_password, const syntax::DictionaryObject& encryption_dictionary);
    static BufferPtr GetRecipientKey(
        const syntax::ArrayObject<syntax::StringObjectPtr>& recipients,
        const syntax::IntegerObject& length_bits,
        EncryptionAlgorithm algorithm,
        IEncryptionKey& key);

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
        Buffer& decryption_key);
};

} // syntax
} // vanillapdf

#endif /* _ENCRYPTION_H */
