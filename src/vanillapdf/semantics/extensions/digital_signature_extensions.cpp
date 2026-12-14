#include "precompiled.h"

#include "semantics/extensions/digital_signature_extensions.h"
#include "semantics/objects/digital_signature.h"
#include "semantics/objects/document.h"
#include "semantics/utils/byte_range.h"

#include "syntax/files/file.h"
#include "syntax/objects/array_object.h"
#include "syntax/objects/integer_object.h"
#include "syntax/objects/string_object.h"
#include "syntax/utils/name_constants.h"
#include "syntax/utils/object_utils.h"

#include "utils/buffer.h"
#include "utils/exceptions.h"
#include "utils/signature_verifier.h"
#include "utils/math_utils.h"

namespace vanillapdf {
namespace semantics {

SignatureVerificationResultPtr DigitalSignatureExtensions::Verify(
    DigitalSignaturePtr signature,
    DocumentPtr document,
    TrustedCertificateStorePtr trusted_store,
    SignatureVerificationSettingsPtr settings
) {
    // Get the file from the document
    auto file = document->GetFile();
    if (file.empty()) {
        LOG_ERROR_AND_THROW(CryptoErrorException,"Document file is not available");
    }

    // The entries come from the document. Their types are checked here, because
    // the getters of DigitalSignature throw on a wrong type, and a signature that
    // cannot be read is a verification status, not an error of the call.
    auto signature_dictionary = signature->GetObject();

    // Only the detached CMS encodings are verified. Without a /SubFilter the
    // value is still tried as a detached CMS.
    syntax::OutputContainableObjectPtr sub_filter_found;
    if (signature_dictionary->TryFind(constant::Name::SubFilter, sub_filter_found)) {
        bool is_name = syntax::ObjectUtils::IsType<syntax::NameObjectPtr>(*sub_filter_found);
        if (!is_name) {
            LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
                "Signature /SubFilter is not a name");
        }

        auto sub_filter = syntax::ObjectUtils::ConvertTo<syntax::NameObjectPtr>(*sub_filter_found);
        bool is_detached_cms = sub_filter->Equals(constant::Name::AdbePkcs7Detached)
            || sub_filter->Equals(constant::Name::EtsiCadesDetached);

        if (!is_detached_cms) {
            auto sub_filter_value = sub_filter->ToString();
            LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::UnsupportedSignatureFormat,
                "Signature encoding /SubFilter {} is not supported", sub_filter_value);
        }
    }

    // Extract ByteRange from signature
    syntax::OutputContainableObjectPtr byte_range_found;
    if (!signature_dictionary->TryFind(constant::Name::ByteRange, byte_range_found)) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Signature does not contain a /ByteRange");
    }

    bool is_integer_array = syntax::ObjectUtils::IsType<syntax::ArrayObjectPtr<syntax::IntegerObjectPtr>>(*byte_range_found);
    if (!is_integer_array) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Signature /ByteRange is not an array of integers");
    }

    auto byte_range_array = syntax::ObjectUtils::ConvertTo<syntax::ArrayObjectPtr<syntax::IntegerObjectPtr>>(*byte_range_found);
    auto byte_range_value_count = byte_range_array->GetSize();
    if (byte_range_value_count % 2 != 0) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Signature /ByteRange has an odd number of values: {}", byte_range_value_count);
    }

    auto byte_range_collection = make_deferred<ByteRangeCollection>(byte_range_array);
    auto range_count = byte_range_collection->GetSize();
    if (range_count == 0) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Signature /ByteRange is empty");
    }

    // Extract Contents from signature
    syntax::OutputContainableObjectPtr contents_found;
    if (!signature_dictionary->TryFind(constant::Name::Contents, contents_found)) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Signature does not contain /Contents");
    }

    bool is_hexadecimal_string = syntax::ObjectUtils::IsType<syntax::HexadecimalStringObjectPtr>(*contents_found);
    if (!is_hexadecimal_string) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Signature /Contents is not a hexadecimal string");
    }

    // Every range has to lie inside of the file. The check also comes before
    // any allocation, because the lengths come from the document.
    auto file_size = file->GetFileSize();

    // The ranges must ascend and must not overlap. Together they are then never
    // longer than the file; overlapping ranges could ask for many times its size.
    types::big_int previous_range_end = 0;

    // Calculate total size of signed data
    types::size_type total_size = 0;
    for (types::size_type i = 0; i < range_count; ++i) {
        auto byte_range = byte_range_collection->GetValue(i);
        auto byte_offset_object = byte_range->ByteOffset();
        auto length_object = byte_range->Length();
        auto byte_offset = byte_offset_object->GetIntegerValue();
        auto length = length_object->GetIntegerValue();

        bool is_negative = (byte_offset < 0) || (length < 0);
        if (is_negative || file_size < byte_offset || file_size - byte_offset < length) {
            LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
                "Signature /ByteRange [{} {}] lies outside of the file of size {}", byte_offset, length, file_size);
        }

        if (byte_offset < previous_range_end) {
            LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
                "Signature /ByteRange [{} {}] starts before the end {} of the previous range", byte_offset, length, previous_range_end);
        }

        // Both values lie inside of the file, so the sum cannot overflow
        previous_range_end = byte_offset + length;

        auto length_converted = ValueConvertUtils::SafeConvert<types::size_type>(length);

        // Perform safe addition to prevent overflows
        total_size = SafeAddition<types::size_type>(total_size, length_converted);
    }

    // Create buffer for signed data
    auto signed_data_buffer = make_deferred_container<Buffer>();

    // Make the allocation reservation, so that we can fit entire content in one allocation
    signed_data_buffer->reserve(total_size);

    // Read and concatenate byte ranges
    for (types::size_type i = 0; i < range_count; ++i) {
        auto byte_range = byte_range_collection->GetValue(i);
        auto byte_offset = byte_range->ByteOffset();
        auto length = byte_range->Length();

        auto range_offset = ValueConvertUtils::SafeConvert<types::stream_size>(byte_offset->GetIntegerValue());
        auto range_length = ValueConvertUtils::SafeConvert<types::size_type>(length->GetIntegerValue());

        // Read this range from the file
        auto range_data = file->GetByteRange(range_offset, range_length);

        // Insert into the concatenated buffer
        signed_data_buffer->insert(signed_data_buffer->end(), range_data->begin(), range_data->end());
    }

    // Extract signature contents (PKCS#7 blob)
    auto signature_contents_obj = syntax::ObjectUtils::ConvertTo<syntax::HexadecimalStringObjectPtr>(*contents_found);

    // GetValue() returns the decoded bytes (not hex-encoded)
    auto signature_contents = signature_contents_obj->GetValue();

    // Call the low-level signature verifier
    return SignatureVerifier::Verify(
        *signed_data_buffer,
        *signature_contents,
        trusted_store,
        settings
    );
}

} // semantics
} // vanillapdf
