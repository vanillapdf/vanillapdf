#include "unittest.h"
#include "handle_guard.h"
#include "test_data.h"

#include "vanillapdf/c_vanillapdf_api.h"

namespace digital_signature_objects {

// DocumentSignatureSettings reserved signature size

TEST(DocumentSignatureSettings, ReservedSignatureSizeRoundtrip) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type reserved_size = 0;
    ASSERT_EQ(DocumentSignatureSettings_GetReservedSignatureSize(settings, &reserved_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(reserved_size, 16384u);

    // Long-term validation embeds revocation information and needs more room
    ASSERT_EQ(DocumentSignatureSettings_SetReservedSignatureSize(settings, 65536), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_GetReservedSignatureSize(settings, &reserved_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(reserved_size, 65536u);
}

// Settings signing with the test certificate
static void CreateSigningSettings(HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release>& settings) {
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
        SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningKey(settings, signing_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetDigest(settings, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
}

// Signs an empty in-memory document and hands back the signed stream, so the
// signature actually written can be inspected
static void SignEmptyDocument(
    DocumentSignatureSettingsHandle* settings,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& signed_stream,
    error_type* sign_result
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "reserved_source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> signed_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(signed_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(signed_stream, "reserved_signed.pdf", signed_file.out()), VANILLAPDF_ERROR_SUCCESS);

    *sign_result = Document_Sign(source_document, signed_file, settings);
}

static void SignWithReservedSize(
    size_type reserved_size,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& signed_stream,
    error_type* sign_result
) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    CreateSigningSettings(settings);
    ASSERT_EQ(DocumentSignatureSettings_SetReservedSignatureSize(settings, reserved_size), VANILLAPDF_ERROR_SUCCESS);

    SignEmptyDocument(settings, signed_stream, sign_result);
}

// Opens the single signature in a signed stream
static void OpenSignature(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& signed_stream,
    HandleGuard<FileHandle, File_Release>& signed_file,
    HandleGuard<DocumentHandle, Document_Release>& signed_document,
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release>& digital_signature
) {
    ASSERT_EQ(File_OpenStream(signed_stream, "reserved_signed.pdf", signed_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(signed_file, signed_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    ASSERT_EQ(Document_GetCatalog(signed_document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InteractiveFormHandle, InteractiveForm_Release> acro_form;
    ASSERT_EQ(Catalog_GetAcroForm(catalog, acro_form.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FieldTreeHandle, FieldTree_Release> field_tree;
    ASSERT_EQ(InteractiveForm_GetFieldTree(acro_form, field_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FieldHandle, Field_Release> field;
    ASSERT_EQ(FieldTree_GetField(field_tree, 0, field.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<SignatureFieldHandle, SignatureField_Release> signature_field;
    ASSERT_EQ(SignatureField_FromField(field, signature_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureField_GetValue(signature_field, digital_signature.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Reads back the /Contents of the single signature in a signed stream
static void ReadSignatureContentsSize(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& signed_stream,
    size_type* contents_size
) {
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    OpenSignature(signed_stream, signed_file, signed_document, digital_signature);

    HandleGuard<HexadecimalStringObjectHandle, HexadecimalStringObject_Release> contents;
    ASSERT_EQ(DigitalSignature_GetContents(digital_signature, contents.out()), VANILLAPDF_ERROR_SUCCESS);

    // The decoded value - two hexadecimal characters collapse into one byte
    HandleGuard<BufferHandle, Buffer_Release> contents_value;
    ASSERT_EQ(HexadecimalStringObject_GetValue(contents, contents_value.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    ASSERT_EQ(Buffer_GetData(contents_value, &data, contents_size), VANILLAPDF_ERROR_SUCCESS);
}

// The setting has to reach the placeholder actually written, not just round
// trip through the settings object
TEST(DocumentSignatureSettings, ReservedSignatureSizeDeterminesWrittenContents) {
    const size_type reserved_size = 4096;

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    error_type sign_result = VANILLAPDF_ERROR_GENERAL;
    SignWithReservedSize(reserved_size, signed_stream, &sign_result);
    ASSERT_EQ(sign_result, VANILLAPDF_ERROR_SUCCESS);

    size_type contents_size = 0;
    ReadSignatureContentsSize(signed_stream, &contents_size);

    // The signature is padded out to fill the reservation, so the decoded
    // /Contents is exactly the reserved size
    EXPECT_EQ(contents_size, reserved_size);
}

TEST(DocumentSignatureSettings, DefaultReservedSignatureSizeDeterminesWrittenContents) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    error_type sign_result = VANILLAPDF_ERROR_GENERAL;
    SignWithReservedSize(16384, signed_stream, &sign_result);
    ASSERT_EQ(sign_result, VANILLAPDF_ERROR_SUCCESS);

    size_type contents_size = 0;
    ReadSignatureContentsSize(signed_stream, &contents_size);
    EXPECT_EQ(contents_size, 16384u);
}

// A reservation too small for the signature has to fail rather than truncate
TEST(DocumentSignatureSettings, ReservedSignatureSizeTooSmallFails) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    error_type sign_result = VANILLAPDF_ERROR_SUCCESS;
    SignWithReservedSize(64, signed_stream, &sign_result);

    EXPECT_NE(sign_result, VANILLAPDF_ERROR_SUCCESS);
}

TEST(DocumentSignatureSettings, ReservedSignatureSizeRejectsZero) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(DocumentSignatureSettings_SetReservedSignatureSize(settings, 0), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // The rejected value leaves the previous one in place
    size_type reserved_size = 0;
    ASSERT_EQ(DocumentSignatureSettings_GetReservedSignatureSize(settings, &reserved_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(reserved_size, 16384u);
}

TEST(DocumentSignatureSettings, ReservedSignatureSizeNullChecks) {
    size_type reserved_size = 0;

    EXPECT_EQ(DocumentSignatureSettings_GetReservedSignatureSize(nullptr, &reserved_size), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(DocumentSignatureSettings_SetReservedSignatureSize(nullptr, 1024), VANILLAPDF_ERROR_PARAMETER_VALUE);

    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(DocumentSignatureSettings_GetReservedSignatureSize(settings, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// DocumentSignatureSettings sub filter

static bool NamesEqual(const NameObjectHandle* left, const NameObjectHandle* right) {
    boolean_type equal = VANILLAPDF_RV_FALSE;
    EXPECT_EQ(NameObject_Equals(left, right, &equal), VANILLAPDF_ERROR_SUCCESS);
    return equal == VANILLAPDF_RV_TRUE;
}

TEST(DocumentSignatureSettings, SubFilterRoundtrip) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> sub_filter;
    ASSERT_EQ(DocumentSignatureSettings_GetSubFilter(settings, sub_filter.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_TRUE(NamesEqual(sub_filter, NameConstant_AdbePkcs7Detached));

    HandleGuard<NameObjectHandle, NameObject_Release> cades;
    ASSERT_EQ(NameObject_CreateFromDecodedString("ETSI.CAdES.detached", cades.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSubFilter(settings, cades), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> changed_sub_filter;
    ASSERT_EQ(DocumentSignatureSettings_GetSubFilter(settings, changed_sub_filter.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_TRUE(NamesEqual(changed_sub_filter, NameConstant_EtsiCadesDetached));
}

TEST(DocumentSignatureSettings, DefaultSubFilterIsWritten) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    CreateSigningSettings(settings);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    error_type sign_result = VANILLAPDF_ERROR_GENERAL;
    SignEmptyDocument(settings, signed_stream, &sign_result);
    ASSERT_EQ(sign_result, VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    OpenSignature(signed_stream, signed_file, signed_document, digital_signature);

    HandleGuard<NameObjectHandle, NameObject_Release> sub_filter;
    ASSERT_EQ(DigitalSignature_GetSubFilter(digital_signature, sub_filter.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_TRUE(NamesEqual(sub_filter, NameConstant_AdbePkcs7Detached));
}

// The library writes the declared encoding through without interpreting it, so
// a CAdES declaration over the built-in CMS still verifies
TEST(DocumentSignatureSettings, SubFilterIsWritten) {
    HandleGuard<NameObjectHandle, NameObject_Release> cades;
    ASSERT_EQ(NameObject_CreateFromDecodedString("ETSI.CAdES.detached", cades.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    CreateSigningSettings(settings);
    ASSERT_EQ(DocumentSignatureSettings_SetSubFilter(settings, cades), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    error_type sign_result = VANILLAPDF_ERROR_GENERAL;
    SignEmptyDocument(settings, signed_stream, &sign_result);
    ASSERT_EQ(sign_result, VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    OpenSignature(signed_stream, signed_file, signed_document, digital_signature);

    HandleGuard<NameObjectHandle, NameObject_Release> sub_filter;
    ASSERT_EQ(DigitalSignature_GetSubFilter(digital_signature, sub_filter.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_TRUE(NamesEqual(sub_filter, NameConstant_EtsiCadesDetached));

    // The test certificate is self-signed, so the first pass extracts it and
    // the second trusts it
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> result;
    ASSERT_EQ(DigitalSignatureExtensions_Verify(digital_signature, signed_document, trust_store, nullptr, result.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> signer_certificate;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCertificate(result, signer_certificate.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, signer_certificate), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DigitalSignatureExtensions_Verify(digital_signature, signed_document, trust_store, nullptr, result.out()), VANILLAPDF_ERROR_SUCCESS);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(result, &status), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(status, SignatureStatus_Valid);
}

TEST(DocumentSignatureSettings, SubFilterNullChecks) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> sub_filter;
    EXPECT_EQ(DocumentSignatureSettings_GetSubFilter(nullptr, sub_filter.out()), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(DocumentSignatureSettings_GetSubFilter(settings, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);

    HandleGuard<NameObjectHandle, NameObject_Release> cades;
    ASSERT_EQ(NameObject_CreateFromDecodedString("ETSI.CAdES.detached", cades.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(DocumentSignatureSettings_SetSubFilter(nullptr, cades), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(DocumentSignatureSettings_SetSubFilter(settings, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);

    HandleGuard<NameObjectHandle, NameObject_Release> result;
    EXPECT_EQ(DigitalSignature_GetSubFilter(nullptr, result.out()), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// Verification statuses that tell a signature that cannot be checked from tampering

// Signs an empty document with the test certificate and opens its signature
static void SignAndOpenSignature(
    const char* sub_filter_value,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& signed_stream,
    HandleGuard<FileHandle, File_Release>& signed_file,
    HandleGuard<DocumentHandle, Document_Release>& signed_document,
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release>& digital_signature
) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    ASSERT_NO_FATAL_FAILURE(CreateSigningSettings(settings));

    if (sub_filter_value != nullptr) {
        HandleGuard<NameObjectHandle, NameObject_Release> sub_filter;
        ASSERT_EQ(NameObject_CreateFromDecodedString(sub_filter_value, sub_filter.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentSignatureSettings_SetSubFilter(settings, sub_filter), VANILLAPDF_ERROR_SUCCESS);
    }

    error_type sign_result = VANILLAPDF_ERROR_GENERAL;
    ASSERT_NO_FATAL_FAILURE(SignEmptyDocument(settings, signed_stream, &sign_result));
    ASSERT_EQ(sign_result, VANILLAPDF_ERROR_SUCCESS);

    ASSERT_NO_FATAL_FAILURE(OpenSignature(signed_stream, signed_file, signed_document, digital_signature));
}

// Verifies the signature with its own certificate trusted, so that only the
// signature value and the byte range decide the status
static void VerifyWithSignerTrusted(
    DigitalSignatureHandle* digital_signature,
    DocumentHandle* signed_document,
    SignatureVerificationStatusType* status
) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);

    // The self-signed test certificate goes into the store through a first verification
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> result;
    ASSERT_EQ(DigitalSignatureExtensions_Verify(digital_signature, signed_document, trust_store, nullptr, result.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> signer_certificate;
    if (SignatureVerificationResult_GetSignerCertificate(result, signer_certificate.out()) == VANILLAPDF_ERROR_SUCCESS
        && signer_certificate.get() != nullptr) {
        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, signer_certificate), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> trusted_result;
    ASSERT_EQ(DigitalSignatureExtensions_Verify(digital_signature, signed_document, trust_store, nullptr, trusted_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerificationResult_GetStatus(trusted_result, status), VANILLAPDF_ERROR_SUCCESS);
}

// Sets one value of the /ByteRange of the signature in memory
static void SetByteRangeValue(DigitalSignatureHandle* digital_signature, size_type range_index, bool set_offset, bigint_type value) {
    HandleGuard<ByteRangeCollectionHandle, ByteRangeCollection_Release> byte_ranges;
    ASSERT_EQ(DigitalSignature_GetByteRange(digital_signature, byte_ranges.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ByteRangeHandle, ByteRange_Release> byte_range;
    ASSERT_EQ(ByteRangeCollection_GetValue(byte_ranges, range_index, byte_range.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> range_value;
    if (set_offset) {
        ASSERT_EQ(ByteRange_GetOffset(byte_range, range_value.out()), VANILLAPDF_ERROR_SUCCESS);
    } else {
        ASSERT_EQ(ByteRange_GetLength(byte_range, range_value.out()), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(IntegerObject_SetIntegerValue(range_value, value), VANILLAPDF_ERROR_SUCCESS);
}

static bigint_type GetByteRangeLength(DigitalSignatureHandle* digital_signature, size_type range_index) {
    HandleGuard<ByteRangeCollectionHandle, ByteRangeCollection_Release> byte_ranges;
    HandleGuard<ByteRangeHandle, ByteRange_Release> byte_range;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> range_length;
    bigint_type value = 0;

    EXPECT_EQ(DigitalSignature_GetByteRange(digital_signature, byte_ranges.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(ByteRangeCollection_GetValue(byte_ranges, range_index, byte_range.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(ByteRange_GetLength(byte_range, range_length.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(IntegerObject_GetIntegerValue(range_length, &value), VANILLAPDF_ERROR_SUCCESS);
    return value;
}

// One byte less of the document is signed data that does not match the signature
TEST(DigitalSignatureVerification, ChangedSignedBytesAreInvalid) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(nullptr, signed_stream, signed_file, signed_document, digital_signature));

    auto first_length = GetByteRangeLength(digital_signature, 0);
    ASSERT_NO_FATAL_FAILURE(SetByteRangeValue(digital_signature, 0, false, first_length - 1));

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_Invalid);
}

// A /Contents of 16 zero bytes is no CMS, so nothing is proven about the signed bytes
TEST(DigitalSignatureVerification, ContentsThatAreNoCmsAreMalformed) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(nullptr, signed_stream, signed_file, signed_document, digital_signature));

    HandleGuard<HexadecimalStringObjectHandle, HexadecimalStringObject_Release> contents;
    ASSERT_EQ(DigitalSignature_GetContents(digital_signature, contents.out()), VANILLAPDF_ERROR_SUCCESS);

    const std::string zero_bytes(16, '\0');
    HandleGuard<BufferHandle, Buffer_Release> zero_value;
    ASSERT_EQ(Buffer_CreateFromData(zero_bytes.data(), zero_bytes.size(), zero_value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HexadecimalStringObject_SetValue(contents, zero_value), VANILLAPDF_ERROR_SUCCESS);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_MalformedSignature);
}

struct ByteRangeOutsideParam {
    ByteRangeOutsideParam(const char* name, size_type range_index, bool set_offset, bigint_type value)
        : name(name), range_index(range_index), set_offset(set_offset), value(value) {
    }

    const char* name;
    size_type range_index;
    bool set_offset;
    bigint_type value;
};

class ByteRangeOutsideOfFile : public ::testing::TestWithParam<ByteRangeOutsideParam> {
};

// A range outside of the file is reported before anything is read or allocated
TEST_P(ByteRangeOutsideOfFile, IsMalformed) {
    auto param = GetParam();

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(nullptr, signed_stream, signed_file, signed_document, digital_signature));

    ASSERT_NO_FATAL_FAILURE(SetByteRangeValue(digital_signature, param.range_index, param.set_offset, param.value));

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_MalformedSignature);
}

INSTANTIATE_TEST_SUITE_P(
    DigitalSignatureVerification,
    ByteRangeOutsideOfFile,
    ::testing::Values(
        ByteRangeOutsideParam("negative_offset", 0, true, -1),
        ByteRangeOutsideParam("negative_length", 0, false, -1),
        ByteRangeOutsideParam("offset_beyond_end", 1, true, 0x7FFFFFFF),
        ByteRangeOutsideParam("length_beyond_end", 1, false, 0x7FFFFFFF),
        ByteRangeOutsideParam("huge_length", 1, false, 0x7FFFFFFFFFFFFFFF)
    ),
    [](const ::testing::TestParamInfo<ByteRangeOutsideParam>& info) {
        return std::string(info.param.name);
    }
);

// Finds the signature dictionary in memory. The signature handle does not
// expose its dictionary, so it is reached through the signature field.
static void FindSignatureDictionary(DocumentHandle* signed_document, HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& signature_dictionary) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    ASSERT_EQ(Document_GetCatalog(signed_document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InteractiveFormHandle, InteractiveForm_Release> acro_form;
    ASSERT_EQ(Catalog_GetAcroForm(catalog, acro_form.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FieldTreeHandle, FieldTree_Release> field_tree;
    ASSERT_EQ(InteractiveForm_GetFieldTree(acro_form, field_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FieldHandle, Field_Release> field;
    ASSERT_EQ(FieldTree_GetField(field_tree, 0, field.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> field_dictionary;
    ASSERT_EQ(Field_GetBaseObject(field, field_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    // The signature dictionary is the value of the field, the library writes it as an indirect object
    HandleGuard<ObjectHandle, Object_Release> value_object;
    ASSERT_EQ(DictionaryObject_Find(field_dictionary, NameConstant_V, value_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> value_reference;
    ASSERT_EQ(IndirectReferenceObject_FromObject(value_object, value_reference.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> signature_object;
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(value_reference, signature_object.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_FromObject(signature_object, signature_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Replaces one entry of the signature dictionary in memory
static void ReplaceSignatureEntry(DocumentHandle* signed_document, const NameObjectHandle* key, ObjectHandle* value) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> signature_dictionary;
    ASSERT_NO_FATAL_FAILURE(FindSignatureDictionary(signed_document, signature_dictionary));
    ASSERT_EQ(DictionaryObject_InsertConst(signature_dictionary, key, value, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// Removes one entry of the signature dictionary in memory
static void RemoveSignatureEntry(DocumentHandle* signed_document, const NameObjectHandle* key) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> signature_dictionary;
    ASSERT_NO_FATAL_FAILURE(FindSignatureDictionary(signed_document, signature_dictionary));

    boolean_type removed = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(DictionaryObject_Remove(signature_dictionary, key, &removed), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(removed, VANILLAPDF_RV_TRUE);
}

static void CreateIntegerObject(bigint_type value, HandleGuard<ObjectHandle, Object_Release>& result) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(value, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Signs a document, replaces one entry of its signature dictionary and verifies it
static void ExpectMalformedWithEntry(const NameObjectHandle* key, ObjectHandle* value) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(nullptr, signed_stream, signed_file, signed_document, digital_signature));

    ASSERT_NO_FATAL_FAILURE(ReplaceSignatureEntry(signed_document, key, value));

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_MalformedSignature);
}

// Signs a document, removes one entry of its signature dictionary and verifies it
static void ExpectMalformedWithoutEntry(const NameObjectHandle* key) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(nullptr, signed_stream, signed_file, signed_document, digital_signature));

    ASSERT_NO_FATAL_FAILURE(RemoveSignatureEntry(signed_document, key));

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_MalformedSignature);
}

TEST(DigitalSignatureVerification, MissingByteRangeIsMalformed) {
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithoutEntry(NameConstant_ByteRange));
}

TEST(DigitalSignatureVerification, MissingContentsIsMalformed) {
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithoutEntry(NameConstant_Contents));
}

TEST(DigitalSignatureVerification, EmptyByteRangeIsMalformed) {
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> byte_range;
    ASSERT_EQ(ArrayObject_Create(byte_range.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> byte_range_object;
    ASSERT_EQ(ArrayObject_ToObject(byte_range, byte_range_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithEntry(NameConstant_ByteRange, byte_range_object));
}

// The /Contents of a signature is a hexadecimal string, a literal string is not read
TEST(DigitalSignatureVerification, ContentsThatAreLiteralStringAreMalformed) {
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string;
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("0", literal_string.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> string_object;
    ASSERT_EQ(LiteralStringObject_ToStringObject(literal_string, string_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> contents;
    ASSERT_EQ(StringObject_ToObject(string_object, contents.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithEntry(NameConstant_Contents, contents));
}

// Overlapping ranges could ask for many times the size of the file, so they
// are reported before anything is read or allocated
TEST(DigitalSignatureVerification, OverlappingByteRangesAreMalformed) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(nullptr, signed_stream, signed_file, signed_document, digital_signature));

    // The second range starts at the start of the file, inside of the first range
    ASSERT_NO_FATAL_FAILURE(SetByteRangeValue(digital_signature, 1, true, 0));

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_MalformedSignature);
}

// The getters of the signature throw on these types. The verification reports
// the signature as malformed instead of failing the call.
TEST(DigitalSignatureVerification, ByteRangeThatIsNoArrayIsMalformed) {
    HandleGuard<ObjectHandle, Object_Release> byte_range;
    ASSERT_NO_FATAL_FAILURE(CreateIntegerObject(0, byte_range));
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithEntry(NameConstant_ByteRange, byte_range));
}

TEST(DigitalSignatureVerification, ByteRangeWithNoIntegerIsMalformed) {
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> byte_range;
    ASSERT_EQ(ArrayObject_Create(byte_range.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> offset;
    ASSERT_NO_FATAL_FAILURE(CreateIntegerObject(0, offset));
    ASSERT_EQ(ArrayObject_Append(byte_range, offset), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> length_name;
    ASSERT_EQ(NameObject_CreateFromDecodedString("Length", length_name.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> length;
    ASSERT_EQ(NameObject_ToObject(length_name, length.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(byte_range, length), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> byte_range_object;
    ASSERT_EQ(ArrayObject_ToObject(byte_range, byte_range_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithEntry(NameConstant_ByteRange, byte_range_object));
}

TEST(DigitalSignatureVerification, ByteRangeWithOddCountIsMalformed) {
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> byte_range;
    ASSERT_EQ(ArrayObject_Create(byte_range.out()), VANILLAPDF_ERROR_SUCCESS);

    const bigint_type values[] = { 0, 10, 20 };
    for (auto value : values) {
        HandleGuard<ObjectHandle, Object_Release> value_object;
        ASSERT_NO_FATAL_FAILURE(CreateIntegerObject(value, value_object));
        ASSERT_EQ(ArrayObject_Append(byte_range, value_object), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<ObjectHandle, Object_Release> byte_range_object;
    ASSERT_EQ(ArrayObject_ToObject(byte_range, byte_range_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithEntry(NameConstant_ByteRange, byte_range_object));
}

TEST(DigitalSignatureVerification, ContentsThatAreNoStringAreMalformed) {
    HandleGuard<ObjectHandle, Object_Release> contents;
    ASSERT_NO_FATAL_FAILURE(CreateIntegerObject(0, contents));
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithEntry(NameConstant_Contents, contents));
}

TEST(DigitalSignatureVerification, SubFilterThatIsNoNameIsMalformed) {
    HandleGuard<ObjectHandle, Object_Release> sub_filter;
    ASSERT_NO_FATAL_FAILURE(CreateIntegerObject(0, sub_filter));
    ASSERT_NO_FATAL_FAILURE(ExpectMalformedWithEntry(NameConstant_SubFilter, sub_filter));
}

// The /SubFilter is optional. Without it the value is checked as a detached CMS.
TEST(DigitalSignatureVerification, SignatureWithoutSubFilterIsVerified) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(nullptr, signed_stream, signed_file, signed_document, digital_signature));

    ASSERT_NO_FATAL_FAILURE(RemoveSignatureEntry(signed_document, NameConstant_SubFilter));

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_Valid);
}

struct UnsupportedSubFilterParam {
    UnsupportedSubFilterParam(const char* name, const char* sub_filter)
        : name(name), sub_filter(sub_filter) {
    }

    const char* name;
    const char* sub_filter;
};

class UnsupportedSubFilter : public ::testing::TestWithParam<UnsupportedSubFilterParam> {
};

// The library writes any declared /SubFilter over its detached CMS, so the
// verification has to decide by the declaration and not by the value
TEST_P(UnsupportedSubFilter, IsReportedAsUnsupported) {
    auto param = GetParam();

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    ASSERT_NO_FATAL_FAILURE(SignAndOpenSignature(param.sub_filter, signed_stream, signed_file, signed_document, digital_signature));

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_NO_FATAL_FAILURE(VerifyWithSignerTrusted(digital_signature, signed_document, &status));
    EXPECT_EQ(status, SignatureStatus_UnsupportedSignatureFormat);
}

INSTANTIATE_TEST_SUITE_P(
    DigitalSignatureVerification,
    UnsupportedSubFilter,
    ::testing::Values(
        UnsupportedSubFilterParam("adbe_pkcs7_sha1", "adbe.pkcs7.sha1"),
        UnsupportedSubFilterParam("adbe_x509_rsa_sha1", "adbe.x509.rsa_sha1"),
        UnsupportedSubFilterParam("ETSI_RFC3161", "ETSI.RFC3161")
    ),
    [](const ::testing::TestParamInfo<UnsupportedSubFilterParam>& info) {
        return std::string(info.param.name);
    }
);

// DigitalSignature ToUnknown/FromUnknown null checks

TEST(DigitalSignature, ToUnknown_NullChecks) {
    IUnknownHandle* unknown = nullptr;

    EXPECT_EQ(DigitalSignature_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(DigitalSignature, FromUnknown_NullChecks) {
    DigitalSignatureHandle* sig = nullptr;

    EXPECT_EQ(DigitalSignature_FromUnknown(nullptr, &sig), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// Field ToUnknown/FromUnknown null checks

TEST(Field, ToUnknown_NullChecks) {
    IUnknownHandle* unknown = nullptr;

    EXPECT_EQ(Field_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(Field, FromUnknown_NullChecks) {
    FieldHandle* field = nullptr;

    EXPECT_EQ(Field_FromUnknown(nullptr, &field), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// OutlineItemColor ToUnknown/FromUnknown null checks

TEST(OutlineItemColor, ToUnknown_NullChecks) {
    IUnknownHandle* unknown = nullptr;

    EXPECT_EQ(OutlineItemColor_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(OutlineItemColor, FromUnknown_NullChecks) {
    OutlineItemColorHandle* color = nullptr;

    EXPECT_EQ(OutlineItemColor_FromUnknown(nullptr, &color), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// OutlineItemFlags ToUnknown/FromUnknown null checks

TEST(OutlineItemFlags, ToUnknown_NullChecks) {
    IUnknownHandle* unknown = nullptr;

    EXPECT_EQ(OutlineItemFlags_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(OutlineItemFlags, FromUnknown_NullChecks) {
    OutlineItemFlagsHandle* flags = nullptr;

    EXPECT_EQ(OutlineItemFlags_FromUnknown(nullptr, &flags), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// EncryptionKey ToUnknown/FromUnknown null checks

TEST(EncryptionKey, ToUnknown_NullChecks) {
    IUnknownHandle* unknown = nullptr;

    EXPECT_EQ(EncryptionKey_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(EncryptionKey, FromUnknown_NullChecks) {
    EncryptionKeyHandle* key = nullptr;

    EXPECT_EQ(EncryptionKey_FromUnknown(nullptr, &key), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// ---- Certification: the permissions dictionary and DocMDP ----

// The in-memory document of a certification test
struct CertificationDocument {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
};

static void CreateCertificationDocument(CertificationDocument& result) {
    ASSERT_EQ(InputOutputStream_CreateFromMemory(result.io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(result.io_stream, "temp", result.file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(result.file, result.document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(result.document, result.catalog.out()), VANILLAPDF_ERROR_SUCCESS);
}

static void InsertEntry(DictionaryObjectHandle* dictionary, const char* key, ObjectHandle* value) {
    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    ASSERT_EQ(NameObject_CreateFromDecodedString(key, key_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(dictionary, key_name, value, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

static void InsertNameEntry(DictionaryObjectHandle* dictionary, const char* key, const char* value) {
    HandleGuard<NameObjectHandle, NameObject_Release> value_name;
    ASSERT_EQ(NameObject_CreateFromDecodedString(value, value_name.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> value_object;
    ASSERT_EQ(NameObject_ToObject(value_name, value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(InsertEntry(dictionary, key, value_object));
}

static void InsertDictionaryEntry(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectHandle* value) {
    HandleGuard<ObjectHandle, Object_Release> value_object;
    ASSERT_EQ(DictionaryObject_ToObject(value, value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(InsertEntry(dictionary, key, value_object));
}

// The P entry of the transform parameters of a signature reference
enum class TransformPermissions {
    Undefined = 0,

    // The reference has no TransformParams
    NoTransformParams,

    // The TransformParams have no P
    NoPermissions,

    // P with the value of the permissions_value parameter
    Value
};

// Finds the catalog dictionary through the /Root entry of the trailer
static void GetCatalogDictionary(FileHandle* file, HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& result) {
    HandleGuard<XrefChainHandle, XrefChain_Release> xref_chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> xref_iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    HandleGuard<NameObjectHandle, NameObject_Release> root_name;
    HandleGuard<ObjectHandle, Object_Release> root_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> root_reference;
    HandleGuard<ObjectHandle, Object_Release> catalog_object;

    ASSERT_EQ(File_XrefChain(file, xref_chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(xref_chain, xref_iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(xref_iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(NameObject_CreateFromDecodedString("Root", root_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(trailer, root_name, root_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(root_object, root_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(root_reference, catalog_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_FromObject(catalog_object, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Adds /Perms << /DocMDP << /Type /Sig /Reference [<< /Type /SigRef /TransformMethod method ... >>] >> >>
// to the catalog
static void CertifyDocument(
    FileHandle* file,
    const char* transform_method,
    TransformPermissions transform_permissions,
    bigint_type permissions_value
) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> reference;
    ASSERT_EQ(DictionaryObject_Create(reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(InsertNameEntry(reference, "Type", "SigRef"));
    ASSERT_NO_FATAL_FAILURE(InsertNameEntry(reference, "TransformMethod", transform_method));

    if (transform_permissions != TransformPermissions::NoTransformParams) {
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> transform_params;
        ASSERT_EQ(DictionaryObject_Create(transform_params.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NO_FATAL_FAILURE(InsertNameEntry(transform_params, "Type", "TransformParams"));
        ASSERT_NO_FATAL_FAILURE(InsertNameEntry(transform_params, "V", "1.2"));

        if (transform_permissions == TransformPermissions::Value) {
            HandleGuard<IntegerObjectHandle, IntegerObject_Release> permissions;
            ASSERT_EQ(IntegerObject_CreateFromIntegerValue(permissions_value, permissions.out()), VANILLAPDF_ERROR_SUCCESS);

            HandleGuard<ObjectHandle, Object_Release> permissions_object;
            ASSERT_EQ(IntegerObject_ToObject(permissions, permissions_object.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_NO_FATAL_FAILURE(InsertEntry(transform_params, "P", permissions_object));
        }

        ASSERT_NO_FATAL_FAILURE(InsertDictionaryEntry(reference, "TransformParams", transform_params));
    }

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> references;
    ASSERT_EQ(ArrayObject_Create(references.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> reference_object;
    ASSERT_EQ(DictionaryObject_ToObject(reference, reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(references, reference_object), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> signature;
    ASSERT_EQ(DictionaryObject_Create(signature.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(InsertNameEntry(signature, "Type", "Sig"));

    HandleGuard<ObjectHandle, Object_Release> references_object;
    ASSERT_EQ(ArrayObject_ToObject(references, references_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(InsertEntry(signature, "Reference", references_object));

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> permissions_dictionary;
    ASSERT_EQ(DictionaryObject_Create(permissions_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(InsertDictionaryEntry(permissions_dictionary, "DocMDP", signature));

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> catalog_dictionary;
    ASSERT_NO_FATAL_FAILURE(GetCatalogDictionary(file, catalog_dictionary));
    ASSERT_NO_FATAL_FAILURE(InsertDictionaryEntry(catalog_dictionary, "Perms", permissions_dictionary));
}

// Reads the access permissions of the certification signature of the document
static error_type ReadCertification(CatalogHandle* catalog, CertificationLevelType* result) {
    DigitalSignatureHandle* signature = nullptr;
    error_type signature_result = Catalog_GetCertificationSignature(catalog, &signature);
    if (signature_result != VANILLAPDF_ERROR_SUCCESS) {
        return signature_result;
    }

    error_type level_result = DigitalSignature_GetCertificationLevel(signature, result);
    DigitalSignature_Release(signature);
    return level_result;
}

TEST(Certification, NotCertified) {
    CertificationDocument certification_document;
    ASSERT_NO_FATAL_FAILURE(CreateCertificationDocument(certification_document));

    DigitalSignatureHandle* signature = nullptr;
    EXPECT_EQ(Catalog_GetCertificationSignature(certification_document.catalog, &signature), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(signature, nullptr);

    // A permissions dictionary without DocMDP
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> permissions_dictionary;
    ASSERT_EQ(DictionaryObject_Create(permissions_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> catalog_dictionary;
    ASSERT_NO_FATAL_FAILURE(GetCatalogDictionary(certification_document.file, catalog_dictionary));
    ASSERT_NO_FATAL_FAILURE(InsertDictionaryEntry(catalog_dictionary, "Perms", permissions_dictionary));

    EXPECT_EQ(Catalog_GetCertificationSignature(certification_document.catalog, &signature), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(signature, nullptr);
}

// Certifies a new document and checks the certification level read back
static void ExpectCertificationLevel(
    TransformPermissions transform_permissions,
    bigint_type permissions_value,
    CertificationLevelType expected_level
) {
    CertificationDocument certification_document;
    ASSERT_NO_FATAL_FAILURE(CreateCertificationDocument(certification_document));
    ASSERT_NO_FATAL_FAILURE(CertifyDocument(certification_document.file, "DocMDP", transform_permissions, permissions_value));

    CertificationLevelType level = CertificationLevel_Undefined;
    ASSERT_EQ(ReadCertification(certification_document.catalog, &level), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(level, expected_level);
}

TEST(Certification, PermissionsGiveTheLevel) {
    ASSERT_NO_FATAL_FAILURE(ExpectCertificationLevel(TransformPermissions::Value, 1, CertificationLevel_NoChanges));
    ASSERT_NO_FATAL_FAILURE(ExpectCertificationLevel(TransformPermissions::Value, 2, CertificationLevel_FormFillingAndSigning));
    ASSERT_NO_FATAL_FAILURE(ExpectCertificationLevel(TransformPermissions::Value, 3, CertificationLevel_FormFillingSigningAndAnnotations));
}

// The default P is 2 (Table 254)
TEST(Certification, MissingPermissionsDefaultToFormFillingAndSigning) {
    ExpectCertificationLevel(TransformPermissions::NoPermissions, 0, CertificationLevel_FormFillingAndSigning);
}

// The default P is 2 (Table 254)
TEST(Certification, MissingTransformParamsDefaultToFormFillingAndSigning) {
    ExpectCertificationLevel(TransformPermissions::NoTransformParams, 0, CertificationLevel_FormFillingAndSigning);
}

TEST(Certification, CertificationSurvivesSave) {
    CertificationDocument certification_document;
    ASSERT_NO_FATAL_FAILURE(CreateCertificationDocument(certification_document));
    ASSERT_NO_FATAL_FAILURE(CertifyDocument(certification_document.file, "DocMDP", TransformPermissions::Value, 1));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(output_stream.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> output_file;
    ASSERT_EQ(File_CreateStream(output_stream, "output", output_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(certification_document.document, output_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reload_file;
    ASSERT_EQ(File_OpenStream(output_stream, "output", reload_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(reload_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DocumentHandle, Document_Release> reload_document;
    ASSERT_EQ(Document_OpenFile(reload_file, reload_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<CatalogHandle, Catalog_Release> reload_catalog;
    ASSERT_EQ(Document_GetCatalog(reload_document, reload_catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    CertificationLevelType level = CertificationLevel_Undefined;
    ASSERT_EQ(ReadCertification(reload_catalog, &level), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(level, CertificationLevel_NoChanges);
}

// A signature with a reference of another transform method is not a
// certification signature
TEST(Certification, OtherTransformMethodIsNotCertification) {
    CertificationDocument certification_document;
    ASSERT_NO_FATAL_FAILURE(CreateCertificationDocument(certification_document));
    ASSERT_NO_FATAL_FAILURE(CertifyDocument(certification_document.file, "FieldMDP", TransformPermissions::Value, 1));

    CertificationLevelType level = CertificationLevel_Undefined;
    EXPECT_EQ(ReadCertification(certification_document.catalog, &level), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(level, CertificationLevel_Undefined);
}

TEST(Certification, UnknownPermissionsAreRejected) {
    CertificationDocument certification_document;
    ASSERT_NO_FATAL_FAILURE(CreateCertificationDocument(certification_document));
    ASSERT_NO_FATAL_FAILURE(CertifyDocument(certification_document.file, "DocMDP", TransformPermissions::Value, 4));

    CertificationLevelType level = CertificationLevel_Undefined;
    EXPECT_EQ(ReadCertification(certification_document.catalog, &level), VANILLAPDF_ERROR_PARSE_EXCEPTION);
    EXPECT_EQ(level, CertificationLevel_Undefined);
}

TEST(Certification, NullChecks) {
    CertificationDocument certification_document;
    ASSERT_NO_FATAL_FAILURE(CreateCertificationDocument(certification_document));

    DigitalSignatureHandle* signature = nullptr;
    CertificationLevelType level = CertificationLevel_Undefined;

    EXPECT_EQ(Catalog_GetCertificationSignature(nullptr, &signature), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Catalog_GetCertificationSignature(certification_document.catalog, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(DigitalSignature_GetCertificationLevel(nullptr, &level), VANILLAPDF_ERROR_PARAMETER_VALUE);

    ASSERT_NO_FATAL_FAILURE(CertifyDocument(certification_document.file, "DocMDP", TransformPermissions::Value, 2));

    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> certification_signature;
    ASSERT_EQ(Catalog_GetCertificationSignature(certification_document.catalog, certification_signature.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(DigitalSignature_GetCertificationLevel(certification_signature, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

} // namespace digital_signature_objects
