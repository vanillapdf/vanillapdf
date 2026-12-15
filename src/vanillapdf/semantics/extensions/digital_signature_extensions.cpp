#include "precompiled.h"

#include "semantics/extensions/digital_signature_extensions.h"
#include "semantics/objects/digital_signature.h"
#include "semantics/objects/document.h"
#include "semantics/utils/byte_range.h"

#include "syntax/files/file.h"
#include "syntax/objects/integer_object.h"
#include "syntax/objects/string_object.h"
#include "syntax/utils/name_constants.h"

#include "utils/buffer.h"
#include "utils/exceptions.h"
#include "utils/signature_verifier.h"
#include "utils/math_utils.h"

namespace vanillapdf {
namespace semantics {

static SignatureVerificationResultPtr CreateFailedResult(SignatureVerificationStatus status, std::string_view message) {
    auto result = make_deferred<SignatureVerificationResult>();
    result->SetStatus(status);
    result->SetMessage(message);
    return result;
}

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

    // Only the detached CMS encodings are verified. Without a /SubFilter the
    // value is still tried as a detached CMS.
    syntax::OutputNameObjectPtr sub_filter;
    if (signature->SubFilter(sub_filter)) {
        bool is_detached_cms = sub_filter->Equals(constant::Name::AdbePkcs7Detached)
            || sub_filter->Equals(constant::Name::EtsiCadesDetached);

        if (!is_detached_cms) {
            auto sub_filter_value = sub_filter->ToString();
            spdlog::error("Signature encoding /SubFilter {} is not supported", sub_filter_value);
            return CreateFailedResult(SignatureVerificationStatus::UnsupportedSignatureFormat,
                fmt::format("Signature encoding /SubFilter {} is not supported", sub_filter_value));
        }
    }

    // Extract ByteRange from signature
    OuputByteRangeCollectionPtr byte_range_collection;
    if (!signature->ByteRange(byte_range_collection) || byte_range_collection.empty()) {
        spdlog::error("Signature does not contain a /ByteRange");
        return CreateFailedResult(SignatureVerificationStatus::MalformedSignature,
            "Signature does not contain a /ByteRange");
    }

    auto range_count = byte_range_collection->GetSize();
    if (range_count == 0) {
        spdlog::error("Signature /ByteRange is empty");
        return CreateFailedResult(SignatureVerificationStatus::MalformedSignature,
            "Signature /ByteRange is empty");
    }

    auto signature_dictionary = signature->GetObject();
    if (!signature_dictionary->Contains(constant::Name::Contents)) {
        spdlog::error("Signature does not contain /Contents");
        return CreateFailedResult(SignatureVerificationStatus::MalformedSignature,
            "Signature does not contain /Contents");
    }

    // Every range has to lie inside of the file. The check also comes before
    // any allocation, because the lengths come from the document.
    auto file_size = file->GetFileSize();

    // Calculate total size of signed data
    types::size_type total_size = 0;
    for (types::size_type i = 0; i < range_count; ++i) {
        auto byte_range = byte_range_collection->GetValue(i);
        auto byte_offset = byte_range->ByteOffset()->GetIntegerValue();
        auto length = byte_range->Length()->GetIntegerValue();

        bool is_negative = (byte_offset < 0) || (length < 0);
        if (is_negative || file_size < byte_offset || file_size - byte_offset < length) {
            spdlog::error("Signature /ByteRange [{} {}] lies outside of the file of size {}", byte_offset, length, file_size);
            return CreateFailedResult(SignatureVerificationStatus::MalformedSignature,
                fmt::format("Signature /ByteRange [{} {}] lies outside of the file of size {}", byte_offset, length, file_size));
        }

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
    auto signature_contents_obj = signature->Contents();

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
