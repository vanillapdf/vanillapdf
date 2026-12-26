#include "tools.h"
#include "tools_utils.h"
#include "object_utils.h"
#include "array_object_utils.h"
#include "dictionary_object_utils.h"
#include "file_utils.h"
#include "signing_operation.h"

#include <set>
#include <string>
#include <utility>

// Signs, and optionally certifies, a document without Document_Sign. This is the low-level
// route through the syntax API and a file writer observer. It shows that the C API is
// enough to build any signature, and lets the CI check the result with pdfsig and pyHanko.
// An application signs with Document_Sign instead; for a key the library cannot load, it
// passes a custom signing key, as sign_custom.cpp does.
//
// 1. The command builds the signature dictionary, the signature field and widget, and for
//    a certification the DocMDP reference and /Perms, with the syntax API.
// 2. It writes the file through a file writer observer:
//    - OnAfterObjectWrite keeps the written copy of the signature dictionary;
//    - OnBeforeOutputFlush computes /ByteRange, signs the byte ranges and writes /Contents.
//
// The command writes the whole file again, so it refuses a document that is already signed.

namespace {

struct SignObserverOptions {
    std::string source_file;
    std::string destination_file;
    std::string key_file;
    std::string key_password;
    int certification_level = 0;
    std::string license_file;
};

// Size of the /ByteRange placeholder
const size_type BYTE_RANGE_PLACEHOLDER_SIZE = 100;

// Size reserved for the signature value, in bytes
const size_type RESERVED_SIGNATURE_SIZE = 16384;

// Size of the /Contents placeholder: two hexadecimal characters per byte and the delimiters
const size_type CONTENTS_PLACEHOLDER_SIZE = RESERVED_SIGNATURE_SIZE + RESERVED_SIGNATURE_SIZE + 2;

// Signature flags of the interactive form (Table 225)
const bigint_type SIGNATURES_EXIST_FLAG = 1;
const bigint_type APPEND_ONLY_FLAG = 2;

// Annotation flags of the widget (Table 165)
const bigint_type PRINT_ANNOTATION_FLAG = 4;
const bigint_type LOCKED_ANNOTATION_FLAG = 128;

// ---- Building the objects ----

// Makes the writer write a placeholder of the given size in place of the object
void add_placeholder(ObjectHandle* object, size_type size) {
    std::string placeholder(size, ' ');

    SerializationOverrideObjectAttributeGuard override_attribute;
    BaseObjectAttributeGuard base_attribute;
    ObjectAttributeListGuard attributes;
    THROW_IF_NOT_SUCCESS(SerializationOverrideObjectAttribute_CreateFromData(placeholder.data(), size, override_attribute.out()));
    THROW_IF_NOT_SUCCESS(SerializationOverrideObjectAttribute_ToBaseAttribute(override_attribute, base_attribute.out()));
    THROW_IF_NOT_SUCCESS(Object_GetAttributeList(object, attributes.out()));
    THROW_IF_NOT_SUCCESS(ObjectAttributeList_Add(attributes, base_attribute, VANILLAPDF_RV_FALSE));
}

DictionaryObjectGuard create_signature_dictionary(int certification_level) {
    DictionaryObjectGuard signature = DictionaryObjectUtils::Create();
    DictionaryObjectUtils::InsertName(signature, "Type", "Sig");
    DictionaryObjectUtils::InsertName(signature, "Filter", "Adobe.PPKLite");
    DictionaryObjectUtils::InsertName(signature, "SubFilter", "adbe.pkcs7.detached");

    // The placeholders that the observer fills
    ArrayObjectGuard byte_range = ArrayObjectUtils::Create();
    ObjectGuard byte_range_object = ObjectUtils::ToObject(byte_range);
    add_placeholder(byte_range_object, BYTE_RANGE_PLACEHOLDER_SIZE);
    DictionaryObjectUtils::Insert(signature, "ByteRange", byte_range_object);

    ObjectGuard contents = ObjectUtils::CreateHexadecimalString();
    add_placeholder(contents, CONTENTS_PLACEHOLDER_SIZE);
    DictionaryObjectUtils::Insert(signature, "Contents", contents);

    if (certification_level == 0) {
        return signature;
    }

    // The DocMDP transform method with the access permissions (Table 257)
    DictionaryObjectGuard transform_params = DictionaryObjectUtils::Create();
    DictionaryObjectUtils::InsertName(transform_params, "Type", "TransformParams");
    DictionaryObjectUtils::InsertInteger(transform_params, "P", certification_level);
    DictionaryObjectUtils::InsertName(transform_params, "V", "1.2");

    DictionaryObjectGuard signature_reference = DictionaryObjectUtils::Create();
    DictionaryObjectUtils::InsertName(signature_reference, "Type", "SigRef");
    DictionaryObjectUtils::InsertName(signature_reference, "TransformMethod", "DocMDP");
    DictionaryObjectUtils::InsertDictionary(signature_reference, "TransformParams", transform_params);

    ArrayObjectGuard references = ArrayObjectUtils::Create();
    ObjectGuard signature_reference_object = ObjectUtils::ToObject(signature_reference);
    ArrayObjectUtils::Append(references, signature_reference_object);
    DictionaryObjectUtils::InsertArray(signature, "Reference", references);

    return signature;
}

// Whether the document is signed. /Perms holds the certification (DocMDP) and the usage
// rights (UR3) signatures, and the SignaturesExist flag marks the other signatures.
// A signed document that does not set the flag is not detected.
bool is_document_signed(DictionaryObjectHandle* catalog) {
    ObjectGuard permissions;
    if (DictionaryObjectUtils::TryFind(catalog, "Perms", permissions)) {
        return true;
    }

    DictionaryObjectGuard acro_form;
    bigint_type signature_flags = 0;
    if (!DictionaryObjectUtils::TryFindDictionary(catalog, "AcroForm", acro_form)) {
        return false;
    }

    if (!DictionaryObjectUtils::TryFindInteger(acro_form, "SigFlags", signature_flags)) {
        return false;
    }

    return (signature_flags & SIGNATURES_EXIST_FLAG) != 0;
}

// The first name Signature1, Signature2, ... that no top-level field has. The new field is
// a top-level field, so its fully qualified name is its partial name.
std::string get_unused_field_name(ArrayObjectHandle* fields) {
    std::set<std::string> used_names;

    size_type field_count = ArrayObjectUtils::GetSize(fields);
    for (size_type index = 0; index < field_count; index += 1) {
        ObjectGuard field_object = ArrayObjectUtils::GetValue(fields, index);
        ObjectUtils::ResolveReference(field_object);

        DictionaryObjectGuard field;
        THROW_IF_NOT_SUCCESS(DictionaryObject_FromObject(field_object, field.out()));

        std::string field_name;
        if (DictionaryObjectUtils::TryFindString(field, "T", field_name)) {
            used_names.insert(field_name);
        }
    }

    // There are at most field_count used names, so one of the first field_count + 1 names is free
    for (size_type number = 1; number <= field_count + 1; number += 1) {
        std::string result = "Signature" + std::to_string(number);
        if (used_names.count(result) == 0) {
            return result;
        }
    }

    throw ToolsException(VANILLAPDF_ERROR_GENERAL, "Could not find an unused field name");
}

// Builds the signature objects in the source file
void prepare_signature(FileHandle* file, int certification_level) {
    DictionaryObjectGuard catalog = FileUtils::GetCatalog(file);
    DictionaryObjectGuard first_page = FileUtils::GetFirstPage(catalog);

    // The command writes the whole file again (FileWriter_Write), so the signatures of
    // the source would no longer match their bytes. A signed document is refused. This
    // also keeps a certification the first signature of the document, as it has to be.
    // An incremental update (FileWriter_WriteIncremental) would keep the earlier
    // signatures, but this command does not use it.
    if (is_document_signed(catalog)) {
        throw ToolsException("The document is already signed. The command writes the whole file again, which would break the existing signatures");
    }

    DictionaryObjectGuard signature = create_signature_dictionary(certification_level);
    FileUtils::RegisterIndirectObject(file, signature);

    // The interactive form, existing or new
    DictionaryObjectGuard acro_form;
    if (!DictionaryObjectUtils::TryFindDictionary(catalog, "AcroForm", acro_form)) {
        acro_form = DictionaryObjectUtils::Create();
        DictionaryObjectUtils::InsertDictionary(catalog, "AcroForm", acro_form);
    }

    ArrayObjectGuard fields = DictionaryObjectUtils::FindOrCreateArray(acro_form, "Fields");
    DictionaryObjectUtils::InsertInteger(acro_form, "SigFlags", SIGNATURES_EXIST_FLAG | APPEND_ONLY_FLAG);

    // The field name. An application makes sure that the fully qualified name is unique.
    std::string field_name_text = get_unused_field_name(fields);
    ObjectGuard field_name = ObjectUtils::CreateLiteralString(field_name_text.c_str());

    // An invisible widget of the signature field on the first page
    ArrayObjectGuard rectangle = ArrayObjectUtils::Create();
    for (int index = 0; index < 4; index += 1) {
        ArrayObjectUtils::AppendInteger(rectangle, 0);
    }

    DictionaryObjectGuard widget = DictionaryObjectUtils::Create();
    DictionaryObjectUtils::InsertName(widget, "Type", "Annot");
    DictionaryObjectUtils::InsertName(widget, "Subtype", "Widget");
    DictionaryObjectUtils::InsertName(widget, "FT", "Sig");
    DictionaryObjectUtils::Insert(widget, "T", field_name);
    DictionaryObjectUtils::InsertArray(widget, "Rect", rectangle);
    DictionaryObjectUtils::InsertInteger(widget, "F", PRINT_ANNOTATION_FLAG | LOCKED_ANNOTATION_FLAG);
    DictionaryObjectUtils::InsertReference(widget, "P", first_page);
    DictionaryObjectUtils::InsertReference(widget, "V", signature);
    FileUtils::RegisterIndirectObject(file, widget);

    ArrayObjectUtils::AppendReference(fields, widget);

    ArrayObjectGuard annotations = DictionaryObjectUtils::FindOrCreateArray(first_page, "Annots");
    ArrayObjectUtils::AppendReference(annotations, widget);

    // The document is not signed, so it has no /Perms yet
    if (certification_level != 0) {
        DictionaryObjectGuard permissions = DictionaryObjectUtils::Create();
        DictionaryObjectUtils::InsertDictionary(catalog, "Perms", permissions);
        DictionaryObjectUtils::InsertReference(permissions, "DocMDP", signature);
    }
}

// ---- The observer ----

struct SigningState {
    SigningKeyHandle* signing_key = nullptr;

    // The written copy of the signature dictionary
    DictionaryObjectGuard written_signature;
};

// The signature dictionary of this command is the only one whose /Contents carries
// a serialization override: the writer copies the attributes to the written object.
bool is_prepared_signature(DictionaryObjectHandle* dictionary) {
    ObjectGuard contents;
    if (!DictionaryObjectUtils::TryFind(dictionary, "Contents", contents)) {
        return false;
    }

    ObjectAttributeListGuard attributes;
    boolean_type has_override = VANILLAPDF_RV_FALSE;
    THROW_IF_NOT_SUCCESS(Object_GetAttributeList(contents, attributes.out()));
    THROW_IF_NOT_SUCCESS(ObjectAttributeList_Contains(attributes, ObjectAttributeType_SerializationOverride, &has_override));
    return (has_override == VANILLAPDF_RV_TRUE);
}

error_type on_after_object_write(void* user_data, ObjectHandle* object) {
    return ToolsUtils::GuardCallback([user_data, object]() {
        SigningState* state = static_cast<SigningState*>(user_data);

        ObjectType object_type = ObjectUtils::GetObjectType(object);
        if (object_type != ObjectType_Dictionary) {
            return;
        }

        DictionaryObjectGuard dictionary;
        THROW_IF_NOT_SUCCESS(DictionaryObject_FromObject(object, dictionary.out()));
        if (!is_prepared_signature(dictionary)) {
            return;
        }

        // The objects of the written copy carry their offsets in the output
        state->written_signature = std::move(dictionary);
    });
}

offset_type get_entry_offset(DictionaryObjectHandle* dictionary, const char* key) {
    ObjectGuard value = DictionaryObjectUtils::Find(dictionary, key);

    offset_type result = 0;
    THROW_IF_NOT_SUCCESS(Object_GetOffset(value, &result));
    return result;
}

// Reads a part of the output that is already written
BufferGuard read_output(InputOutputStreamHandle* output, offset_type offset, offset_type length) {
    BufferGuard result;
    THROW_IF_NOT_SUCCESS(InputOutputStream_SetInputPosition(output, offset));
    THROW_IF_NOT_SUCCESS(InputOutputStream_ReadBuffer(output, length, result.out()));
    return result;
}

error_type on_before_output_flush(void* user_data, InputOutputStreamHandle* output) {
    return ToolsUtils::GuardCallback([user_data, output]() {
        SigningState* state = static_cast<SigningState*>(user_data);

        if (!state->written_signature) {
            throw ToolsException(VANILLAPDF_ERROR_OBJECT_MISSING, "The signature dictionary was not written");
        }

        // Everything is written at this point, so the output position is the size of the file
        offset_type output_size = 0;
        THROW_IF_NOT_SUCCESS(InputOutputStream_GetOutputPosition(output, &output_size));

        offset_type byte_range_offset = get_entry_offset(state->written_signature, "ByteRange");
        offset_type contents_offset = get_entry_offset(state->written_signature, "Contents");

        // The byte ranges cover the file except the signature value
        offset_type after_contents_offset = contents_offset + CONTENTS_PLACEHOLDER_SIZE;
        offset_type after_contents_length = output_size - after_contents_offset;

        std::string contents_offset_text = std::to_string(contents_offset);
        std::string after_contents_offset_text = std::to_string(after_contents_offset);
        std::string after_contents_length_text = std::to_string(after_contents_length);
        std::string byte_range_text = "[0 " + contents_offset_text + " " + after_contents_offset_text + " " + after_contents_length_text + "]";

        // A longer text would overwrite the bytes after the placeholder
        if (BYTE_RANGE_PLACEHOLDER_SIZE < byte_range_text.size()) {
            throw ToolsException(VANILLAPDF_ERROR_INSUFFICIENT_SPACE, "The byte ranges do not fit in the reserved size");
        }

        THROW_IF_NOT_SUCCESS(InputOutputStream_SetOutputPosition(output, byte_range_offset));
        THROW_IF_NOT_SUCCESS(InputOutputStream_WriteString(output, byte_range_text.c_str()));

        // Sign the two byte ranges, one at a time, so that only one is in memory
        SigningOperation signing_operation(state->signing_key, MessageDigestAlgorithmType_SHA256);

        BufferGuard before_contents = read_output(output, 0, contents_offset);
        signing_operation.Update(before_contents);
        before_contents.reset();

        BufferGuard after_contents = read_output(output, after_contents_offset, after_contents_length);
        signing_operation.Update(after_contents);
        after_contents.reset();

        BufferGuard signature_value = signing_operation.Final();

        string_type signature_data = nullptr;
        size_type signature_size = 0;
        THROW_IF_NOT_SUCCESS(Buffer_GetData(signature_value, &signature_data, &signature_size));

        // The signature value as a hexadecimal string, padded with zeros to fill the placeholder
        std::string signature_hexadecimal = ToolsUtils::ToHexadecimal(signature_data, signature_size);
        std::string contents_text = "<" + signature_hexadecimal;

        if (CONTENTS_PLACEHOLDER_SIZE < contents_text.size() + 1) {
            throw ToolsException(VANILLAPDF_ERROR_INSUFFICIENT_SPACE, "The signature value does not fit in the reserved size");
        }

        size_type padding_length = CONTENTS_PLACEHOLDER_SIZE - static_cast<size_type>(contents_text.size()) - 1;
        contents_text.append(padding_length, '0');
        contents_text.push_back('>');

        THROW_IF_NOT_SUCCESS(InputOutputStream_SetOutputPosition(output, contents_offset));
        THROW_IF_NOT_SUCCESS(InputOutputStream_WriteString(output, contents_text.c_str()));
    });
}

// ---- The command ----

void sign_observer(const SignObserverOptions& options) {
    if (!options.license_file.empty()) {
        THROW_IF_NOT_SUCCESS(LicenseInfo_SetLicenseFile(options.license_file.c_str()));
    }

    PKCS12KeyGuard pkcs12_key;
    SigningKeyGuard signing_key;
    string_type key_password = options.key_password.empty() ? nullptr : options.key_password.c_str();
    THROW_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(options.key_file.c_str(), key_password, pkcs12_key.out()));
    THROW_IF_NOT_SUCCESS(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()));

    // The signature objects in the source file
    FileGuard source_file;
    THROW_IF_NOT_SUCCESS(File_Open(options.source_file.c_str(), source_file.out()));
    THROW_IF_NOT_SUCCESS(File_Initialize(source_file));
    prepare_signature(source_file, options.certification_level);

    // Write the destination with the observer, which signs it
    SigningState state;
    state.signing_key = signing_key;

    FileWriterObserverGuard observer;
    THROW_IF_NOT_SUCCESS(FileWriterObserver_CreateCustom(nullptr, nullptr, nullptr, &on_after_object_write, nullptr, nullptr, nullptr, nullptr, &on_before_output_flush, nullptr, &state, observer.out()));

    FileGuard destination_file;
    FileWriterGuard file_writer;
    THROW_IF_NOT_SUCCESS(File_Create(options.destination_file.c_str(), destination_file.out()));
    THROW_IF_NOT_SUCCESS(FileWriter_Create(file_writer.out()));
    THROW_IF_NOT_SUCCESS(FileWriter_Subscribe(file_writer, observer));
    THROW_IF_NOT_SUCCESS(FileWriter_Write(file_writer, source_file, destination_file));
}

} // namespace

void register_sign_observer(CLI::App& app, int& exit_code) {
    auto options = std::make_shared<SignObserverOptions>();
    auto* command = app.add_subcommand("sign_observer", "Sign or certify a PDF document through a file writer observer, without Document_Sign");

    command->add_option("-s,--source", options->source_file, "Source file")->required();
    command->add_option("-d,--destination", options->destination_file, "Destination (signed) file")->required();
    command->add_option("-k,--key", options->key_file, "PKCS#12 key file containing certificate and private key")->required();
    command->add_option("-p,--password", options->key_password, "Password for the key file");
    command->add_option("-c,--certify", options->certification_level, "Certify with the DocMDP access permissions: 1 no changes, 2 form filling and signing, 3 also annotations")
        ->check(CLI::Range(1, 3));
    command->add_option("-l,--license", options->license_file, "License file");

    command->callback([options, &exit_code]() {
        exit_code = ToolsUtils::RunCommand([&options]() {
            sign_observer(*options);
        });
    });
}
