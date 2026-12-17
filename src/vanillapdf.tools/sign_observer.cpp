#include "tools.h"
#include "tools_utils.h"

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

// Return the error code from a callback, which has to return an error_type
#define RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(fn) \
do { \
    error_type __result__ = (fn); \
    if (VANILLAPDF_ERROR_SUCCESS != __result__) \
    { \
        printf("Function call \"%s\" has failed with result %u { %s:%d }\n", \
        #fn, __result__, __FILE__, __LINE__); \
        return __result__; \
    } \
} while(0)

// Return from a command step that has already reported its failure
#define RETURN_IF_STEP_FAILED(fn) \
do { \
    int __result__ = (fn); \
    if (VANILLAPDF_TOOLS_ERROR_SUCCESS != __result__) \
    { \
        return __result__; \
    } \
} while(0)

// ---- Building the objects ----

int insert_entry(DictionaryObjectHandle* dictionary, const char* key, ObjectHandle* value) {
    NameObjectGuard key_name;
    RETURN_ERROR_IF_NOT_SUCCESS(NameObject_CreateFromDecodedString(key, key_name.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Insert(dictionary, key_name, value, VANILLAPDF_RV_TRUE));
    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

int insert_name(DictionaryObjectHandle* dictionary, const char* key, const char* value) {
    NameObjectGuard value_name;
    ObjectGuard value_object;
    RETURN_ERROR_IF_NOT_SUCCESS(NameObject_CreateFromDecodedString(value, value_name.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(NameObject_ToObject(value_name, value_object.out()));
    return insert_entry(dictionary, key, value_object);
}

int insert_integer(DictionaryObjectHandle* dictionary, const char* key, bigint_type value) {
    IntegerObjectGuard value_integer;
    ObjectGuard value_object;
    RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_CreateFromIntegerValue(value, value_integer.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_ToObject(value_integer, value_object.out()));
    return insert_entry(dictionary, key, value_object);
}

int insert_dictionary(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectHandle* value) {
    ObjectGuard value_object;
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_ToObject(value, value_object.out()));
    return insert_entry(dictionary, key, value_object);
}

int insert_array(DictionaryObjectHandle* dictionary, const char* key, ArrayObjectHandle* value) {
    ObjectGuard value_object;
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_ToObject(value, value_object.out()));
    return insert_entry(dictionary, key, value_object);
}

int create_reference(DictionaryObjectHandle* target, ObjectGuard& result) {
    ObjectGuard target_object;
    IndirectReferenceObjectGuard reference;
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_ToObject(target, target_object.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(IndirectReferenceObject_Create(reference.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(IndirectReferenceObject_SetReferencedObject(reference, target_object));
    RETURN_ERROR_IF_NOT_SUCCESS(IndirectReferenceObject_ToObject(reference, result.out()));
    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

int insert_reference(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectHandle* target) {
    ObjectGuard reference;
    RETURN_IF_STEP_FAILED(create_reference(target, reference));
    return insert_entry(dictionary, key, reference);
}

int append_reference(ArrayObjectHandle* array, DictionaryObjectHandle* target) {
    ObjectGuard reference;
    RETURN_IF_STEP_FAILED(create_reference(target, reference));
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Append(array, reference));
    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Makes the dictionary a new indirect object of the file
int register_indirect_object(FileHandle* file, DictionaryObjectHandle* dictionary) {
    ObjectGuard dictionary_object;
    XrefUsedEntryGuard entry;
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_ToObject(dictionary, dictionary_object.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(File_AllocateNewEntry(file, entry.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(XrefUsedEntry_SetReference(entry, dictionary_object));
    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Makes the writer write a placeholder of the given size in place of the object
int add_placeholder(ObjectHandle* object, size_type size) {
    std::string placeholder(size, ' ');

    SerializationOverrideObjectAttributeGuard override_attribute;
    BaseObjectAttributeGuard base_attribute;
    ObjectAttributeListGuard attributes;
    RETURN_ERROR_IF_NOT_SUCCESS(SerializationOverrideObjectAttribute_CreateFromData(placeholder.data(), size, override_attribute.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(SerializationOverrideObjectAttribute_ToBaseAttribute(override_attribute, base_attribute.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(Object_GetAttributeList(object, attributes.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(ObjectAttributeList_Add(attributes, base_attribute, VANILLAPDF_RV_FALSE));
    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Replaces an indirect reference with the object it points to.
// A direct object stays as it is.
int resolve(ObjectGuard& object) {
    ObjectType object_type = ObjectType_Undefined;
    RETURN_ERROR_IF_NOT_SUCCESS(Object_GetObjectType(object, &object_type));
    if (object_type != ObjectType_IndirectReference) {
        return VANILLAPDF_TOOLS_ERROR_SUCCESS;
    }

    IndirectReferenceObjectGuard reference;
    ObjectGuard referenced_object;
    RETURN_ERROR_IF_NOT_SUCCESS(IndirectReferenceObject_FromObject(object, reference.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(IndirectReferenceObject_GetReferencedObject(reference, referenced_object.out()));
    object = std::move(referenced_object);
    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Finds an entry and resolves it. The entry may be missing: found tells.
int find_entry(DictionaryObjectHandle* dictionary, const char* key, bool& found, ObjectGuard& result) {
    NameObjectGuard key_name;
    boolean_type contains = VANILLAPDF_RV_FALSE;
    RETURN_ERROR_IF_NOT_SUCCESS(NameObject_CreateFromDecodedString(key, key_name.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_TryFind(dictionary, key_name, &contains, result.out()));

    found = (contains == VANILLAPDF_RV_TRUE);
    if (!found) {
        return VANILLAPDF_TOOLS_ERROR_SUCCESS;
    }

    return resolve(result);
}

int find_dictionary(DictionaryObjectHandle* dictionary, const char* key, bool& found, DictionaryObjectGuard& result) {
    ObjectGuard value;
    RETURN_IF_STEP_FAILED(find_entry(dictionary, key, found, value));
    if (found) {
        RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_FromObject(value, result.out()));
    }

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

int find_array(DictionaryObjectHandle* dictionary, const char* key, bool& found, ArrayObjectGuard& result) {
    ObjectGuard value;
    RETURN_IF_STEP_FAILED(find_entry(dictionary, key, found, value));
    if (found) {
        RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_FromObject(value, result.out()));
    }

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Finds an array entry, or creates and inserts an empty one
int find_or_create_array(DictionaryObjectHandle* dictionary, const char* key, ArrayObjectGuard& result) {
    bool found = false;
    RETURN_IF_STEP_FAILED(find_array(dictionary, key, found, result));
    if (found) {
        return VANILLAPDF_TOOLS_ERROR_SUCCESS;
    }

    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Create(result.out()));
    return insert_array(dictionary, key, result);
}

int get_catalog(FileHandle* file, DictionaryObjectGuard& result) {
    XrefChainGuard xref_chain;
    XrefChainIteratorGuard xref_iterator;
    XrefGuard xref;
    DictionaryObjectGuard trailer;
    RETURN_ERROR_IF_NOT_SUCCESS(File_XrefChain(file, xref_chain.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(XrefChain_GetIterator(xref_chain, xref_iterator.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(XrefChainIterator_GetValue(xref_iterator, xref.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(Xref_GetTrailerDictionary(xref, trailer.out()));

    bool found = false;
    RETURN_IF_STEP_FAILED(find_dictionary(trailer, "Root", found, result));
    if (!found) {
        printf("Error: The trailer has no /Root\n");
        return VANILLAPDF_TOOLS_ERROR_FAILURE;
    }

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Follows the first kid of each page tree node down to the first page
int get_first_page(DictionaryObjectHandle* catalog, DictionaryObjectGuard& result) {
    bool found = false;
    RETURN_IF_STEP_FAILED(find_dictionary(catalog, "Pages", found, result));
    if (!found) {
        printf("Error: The catalog has no /Pages\n");
        return VANILLAPDF_TOOLS_ERROR_FAILURE;
    }

    while (true) {
        ArrayObjectGuard kids;
        bool has_kids = false;
        RETURN_IF_STEP_FAILED(find_array(result, "Kids", has_kids, kids));
        if (!has_kids) {
            return VANILLAPDF_TOOLS_ERROR_SUCCESS;
        }

        size_type kid_count = 0;
        RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_GetSize(kids, &kid_count));
        if (kid_count == 0) {
            printf("Error: The document has no pages\n");
            return VANILLAPDF_TOOLS_ERROR_FAILURE;
        }

        ObjectGuard first_kid;
        RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_GetValue(kids, 0, first_kid.out()));
        RETURN_IF_STEP_FAILED(resolve(first_kid));
        RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_FromObject(first_kid, result.out()));
    }
}

int create_signature_dictionary(int certification_level, DictionaryObjectGuard& signature) {
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Create(signature.out()));
    RETURN_IF_STEP_FAILED(insert_name(signature, "Type", "Sig"));
    RETURN_IF_STEP_FAILED(insert_name(signature, "Filter", "Adobe.PPKLite"));
    RETURN_IF_STEP_FAILED(insert_name(signature, "SubFilter", "adbe.pkcs7.detached"));

    // The placeholders that the observer fills
    ArrayObjectGuard byte_range;
    ObjectGuard byte_range_object;
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Create(byte_range.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_ToObject(byte_range, byte_range_object.out()));
    RETURN_IF_STEP_FAILED(add_placeholder(byte_range_object, BYTE_RANGE_PLACEHOLDER_SIZE));
    RETURN_IF_STEP_FAILED(insert_entry(signature, "ByteRange", byte_range_object));

    HexadecimalStringObjectGuard contents;
    StringObjectGuard contents_string;
    ObjectGuard contents_object;
    RETURN_ERROR_IF_NOT_SUCCESS(HexadecimalStringObject_Create(contents.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(HexadecimalStringObject_ToStringObject(contents, contents_string.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(StringObject_ToObject(contents_string, contents_object.out()));
    RETURN_IF_STEP_FAILED(add_placeholder(contents_object, CONTENTS_PLACEHOLDER_SIZE));
    RETURN_IF_STEP_FAILED(insert_entry(signature, "Contents", contents_object));

    if (certification_level == 0) {
        return VANILLAPDF_TOOLS_ERROR_SUCCESS;
    }

    // The DocMDP transform method with the access permissions (Table 257)
    DictionaryObjectGuard transform_params;
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Create(transform_params.out()));
    RETURN_IF_STEP_FAILED(insert_name(transform_params, "Type", "TransformParams"));
    RETURN_IF_STEP_FAILED(insert_integer(transform_params, "P", certification_level));
    RETURN_IF_STEP_FAILED(insert_name(transform_params, "V", "1.2"));

    DictionaryObjectGuard signature_reference;
    ObjectGuard signature_reference_object;
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Create(signature_reference.out()));
    RETURN_IF_STEP_FAILED(insert_name(signature_reference, "Type", "SigRef"));
    RETURN_IF_STEP_FAILED(insert_name(signature_reference, "TransformMethod", "DocMDP"));
    RETURN_IF_STEP_FAILED(insert_dictionary(signature_reference, "TransformParams", transform_params));
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_ToObject(signature_reference, signature_reference_object.out()));

    ArrayObjectGuard references;
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Create(references.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Append(references, signature_reference_object));
    RETURN_IF_STEP_FAILED(insert_array(signature, "Reference", references));

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Builds the signature objects in the source file
int prepare_signature(FileHandle* file, int certification_level) {
    DictionaryObjectGuard catalog;
    DictionaryObjectGuard first_page;
    RETURN_IF_STEP_FAILED(get_catalog(file, catalog));
    RETURN_IF_STEP_FAILED(get_first_page(catalog, first_page));

    // A document has one certification signature at most. /Perms can also hold
    // the usage rights (UR3), which the certification keeps.
    DictionaryObjectGuard permissions;
    bool has_permissions = false;
    if (certification_level != 0) {
        RETURN_IF_STEP_FAILED(find_dictionary(catalog, "Perms", has_permissions, permissions));
    }

    if (has_permissions) {
        ObjectGuard existing_certification;
        bool has_certification = false;
        RETURN_IF_STEP_FAILED(find_entry(permissions, "DocMDP", has_certification, existing_certification));
        if (has_certification) {
            printf("Error: The document is already certified\n");
            return VANILLAPDF_TOOLS_ERROR_FAILURE;
        }
    }

    DictionaryObjectGuard signature;
    RETURN_IF_STEP_FAILED(create_signature_dictionary(certification_level, signature));
    RETURN_IF_STEP_FAILED(register_indirect_object(file, signature));

    // The interactive form, existing or new
    DictionaryObjectGuard acro_form;
    bool has_acro_form = false;
    RETURN_IF_STEP_FAILED(find_dictionary(catalog, "AcroForm", has_acro_form, acro_form));
    if (!has_acro_form) {
        RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Create(acro_form.out()));
        RETURN_IF_STEP_FAILED(insert_dictionary(catalog, "AcroForm", acro_form));
    }

    ArrayObjectGuard fields;
    RETURN_IF_STEP_FAILED(find_or_create_array(acro_form, "Fields", fields));

    // SignaturesExist and AppendOnly
    RETURN_IF_STEP_FAILED(insert_integer(acro_form, "SigFlags", 3));

    // The field name. An application makes sure that the fully qualified name is unique.
    size_type field_count = 0;
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_GetSize(fields, &field_count));
    std::string field_name_text = "Signature" + std::to_string(field_count + 1);

    LiteralStringObjectGuard field_name;
    StringObjectGuard field_name_string;
    ObjectGuard field_name_object;
    RETURN_ERROR_IF_NOT_SUCCESS(LiteralStringObject_CreateFromDecodedString(field_name_text.c_str(), field_name.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(LiteralStringObject_ToStringObject(field_name, field_name_string.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(StringObject_ToObject(field_name_string, field_name_object.out()));

    // An invisible widget of the signature field on the first page
    ArrayObjectGuard rectangle;
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Create(rectangle.out()));
    for (int index = 0; index < 4; index += 1) {
        IntegerObjectGuard zero;
        ObjectGuard zero_object;
        RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_CreateFromIntegerValue(0, zero.out()));
        RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_ToObject(zero, zero_object.out()));
        RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Append(rectangle, zero_object));
    }

    DictionaryObjectGuard widget;
    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Create(widget.out()));
    RETURN_IF_STEP_FAILED(insert_name(widget, "Type", "Annot"));
    RETURN_IF_STEP_FAILED(insert_name(widget, "Subtype", "Widget"));
    RETURN_IF_STEP_FAILED(insert_name(widget, "FT", "Sig"));
    RETURN_IF_STEP_FAILED(insert_entry(widget, "T", field_name_object));
    RETURN_IF_STEP_FAILED(insert_array(widget, "Rect", rectangle));
    RETURN_IF_STEP_FAILED(insert_integer(widget, "F", 132));
    RETURN_IF_STEP_FAILED(insert_reference(widget, "P", first_page));
    RETURN_IF_STEP_FAILED(insert_reference(widget, "V", signature));
    RETURN_IF_STEP_FAILED(register_indirect_object(file, widget));

    RETURN_IF_STEP_FAILED(append_reference(fields, widget));

    ArrayObjectGuard annotations;
    RETURN_IF_STEP_FAILED(find_or_create_array(first_page, "Annots", annotations));
    RETURN_IF_STEP_FAILED(append_reference(annotations, widget));

    if (certification_level != 0) {
        if (!has_permissions) {
            RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Create(permissions.out()));
            RETURN_IF_STEP_FAILED(insert_dictionary(catalog, "Perms", permissions));
        }

        RETURN_IF_STEP_FAILED(insert_reference(permissions, "DocMDP", signature));
    }

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// ---- The observer ----

struct SigningState {
    SigningKeyHandle* signing_key = nullptr;

    // The written copy of the signature dictionary
    DictionaryObjectHandle* written_signature = nullptr;

    ~SigningState() {
        if (written_signature != nullptr) {
            DictionaryObject_Release(written_signature);
        }
    }
};

// The signature dictionary of this command is the only one whose /Contents carries
// a serialization override: the writer copies the attributes to the written object.
error_type is_prepared_signature(DictionaryObjectHandle* dictionary, bool& result) {
    result = false;

    NameObjectGuard contents_name;
    ObjectGuard contents;
    boolean_type has_contents = VANILLAPDF_RV_FALSE;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(NameObject_CreateFromDecodedString("Contents", contents_name.out()));
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(DictionaryObject_TryFind(dictionary, contents_name, &has_contents, contents.out()));
    if (has_contents != VANILLAPDF_RV_TRUE) {
        return VANILLAPDF_ERROR_SUCCESS;
    }

    ObjectAttributeListGuard attributes;
    boolean_type has_override = VANILLAPDF_RV_FALSE;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(Object_GetAttributeList(contents, attributes.out()));
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(ObjectAttributeList_Contains(attributes, ObjectAttributeType_SerializationOverride, &has_override));

    result = (has_override == VANILLAPDF_RV_TRUE);
    return VANILLAPDF_ERROR_SUCCESS;
}

error_type on_after_object_write(void* user_data, ObjectHandle* object) {
    SigningState* state = static_cast<SigningState*>(user_data);

    ObjectType object_type = ObjectType_Undefined;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(Object_GetObjectType(object, &object_type));
    if (object_type != ObjectType_Dictionary) {
        return VANILLAPDF_ERROR_SUCCESS;
    }

    DictionaryObjectGuard dictionary;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(DictionaryObject_FromObject(object, dictionary.out()));

    bool is_signature = false;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(is_prepared_signature(dictionary, is_signature));
    if (!is_signature) {
        return VANILLAPDF_ERROR_SUCCESS;
    }

    // The objects of the written copy carry their offsets in the output
    if (state->written_signature != nullptr) {
        DictionaryObject_Release(state->written_signature);
    }

    DictionaryObjectHandle* written_signature = nullptr;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(DictionaryObject_FromObject(object, &written_signature));
    state->written_signature = written_signature;

    return VANILLAPDF_ERROR_SUCCESS;
}

error_type get_entry_offset(DictionaryObjectHandle* dictionary, const char* key, offset_type* result) {
    NameObjectGuard key_name;
    ObjectGuard value;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(NameObject_CreateFromDecodedString(key, key_name.out()));
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(DictionaryObject_Find(dictionary, key_name, value.out()));
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(Object_GetOffset(value, result));
    return VANILLAPDF_ERROR_SUCCESS;
}

// Feeds the byte ranges to the signing key and returns the signature value
error_type sign_byte_ranges_with_key(SigningKeyHandle* signing_key, InputOutputStreamHandle* output, const offset_type range_offsets[2], const offset_type range_lengths[2], BufferHandle** result) {
    for (int index = 0; index < 2; index += 1) {
        BufferGuard range_data;
        RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(InputOutputStream_SetInputPosition(output, range_offsets[index]));
        RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(InputOutputStream_ReadBuffer(output, range_lengths[index], range_data.out()));
        RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(SigningKey_SignUpdate(signing_key, range_data));
    }

    // SigningKey_SignFinal gives the caller its own reference, so the value stays valid after the cleanup
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(SigningKey_SignFinal(signing_key, result));
    return VANILLAPDF_ERROR_SUCCESS;
}

// Signs the byte ranges, and cleans up the signing key whatever the result
error_type sign_byte_ranges(SigningKeyHandle* signing_key, InputOutputStreamHandle* output, const offset_type range_offsets[2], const offset_type range_lengths[2], BufferHandle** result) {
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256));

    error_type sign_result = sign_byte_ranges_with_key(signing_key, output, range_offsets, range_lengths, result);
    error_type cleanup_result = SigningKey_SignCleanup(signing_key);
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(sign_result);
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(cleanup_result);
    return VANILLAPDF_ERROR_SUCCESS;
}

error_type on_before_output_flush(void* user_data, InputOutputStreamHandle* output) {
    SigningState* state = static_cast<SigningState*>(user_data);

    if (state->written_signature == nullptr) {
        printf("Error: The signature dictionary was not written\n");
        return VANILLAPDF_ERROR_OBJECT_MISSING;
    }

    // Everything is written at this point, so the output position is the size of the file
    offset_type output_size = 0;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(InputOutputStream_GetOutputPosition(output, &output_size));

    offset_type byte_range_offset = 0;
    offset_type contents_offset = 0;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(get_entry_offset(state->written_signature, "ByteRange", &byte_range_offset));
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(get_entry_offset(state->written_signature, "Contents", &contents_offset));

    // The byte ranges cover the file except the signature value
    offset_type after_contents_offset = contents_offset + CONTENTS_PLACEHOLDER_SIZE;
    offset_type after_contents_length = output_size - after_contents_offset;

    std::string contents_offset_text = std::to_string(contents_offset);
    std::string after_contents_offset_text = std::to_string(after_contents_offset);
    std::string after_contents_length_text = std::to_string(after_contents_length);
    std::string byte_range_text = "[0 " + contents_offset_text + " " + after_contents_offset_text + " " + after_contents_length_text + "]";

    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(InputOutputStream_SetOutputPosition(output, byte_range_offset));
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(InputOutputStream_WriteString(output, byte_range_text.c_str()));

    const offset_type range_offsets[2] = { 0, after_contents_offset };
    const offset_type range_lengths[2] = { contents_offset, after_contents_length };

    BufferGuard signature_value;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(sign_byte_ranges(state->signing_key, output, range_offsets, range_lengths, signature_value.out()));

    string_type signature_data = nullptr;
    size_type signature_size = 0;
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(Buffer_GetData(signature_value, &signature_data, &signature_size));

    // The signature value as a hexadecimal string, padded with zeros to fill the placeholder
    std::string signature_hexadecimal = ToolsUtils::ToHexadecimal(signature_data, signature_size);
    std::string contents_text = "<" + signature_hexadecimal;

    if (CONTENTS_PLACEHOLDER_SIZE < contents_text.size() + 1) {
        printf("Error: The signature value does not fit in the reserved size\n");
        return VANILLAPDF_ERROR_INSUFFICIENT_SPACE;
    }

    size_type padding_length = CONTENTS_PLACEHOLDER_SIZE - static_cast<size_type>(contents_text.size()) - 1;
    contents_text.append(padding_length, '0');
    contents_text.push_back('>');

    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(InputOutputStream_SetOutputPosition(output, contents_offset));
    RETURN_CALLBACK_ERROR_IF_NOT_SUCCESS(InputOutputStream_WriteString(output, contents_text.c_str()));

    return VANILLAPDF_ERROR_SUCCESS;
}

// ---- The command ----

int process_sign_observer(const SignObserverOptions& options) {
    if (!options.license_file.empty()) {
        RETURN_ERROR_IF_NOT_SUCCESS(LicenseInfo_SetLicenseFile(options.license_file.c_str()));
    }

    PKCS12KeyGuard pkcs12_key;
    SigningKeyGuard signing_key;
    string_type key_password = options.key_password.empty() ? nullptr : options.key_password.c_str();
    RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(options.key_file.c_str(), key_password, pkcs12_key.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()));

    // The signature objects in the source file
    FileGuard source_file;
    RETURN_ERROR_IF_NOT_SUCCESS(File_Open(options.source_file.c_str(), source_file.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(source_file));
    RETURN_IF_STEP_FAILED(prepare_signature(source_file, options.certification_level));

    // Write the destination with the observer, which signs it
    SigningState state;
    state.signing_key = signing_key;

    FileWriterObserverGuard observer;
    RETURN_ERROR_IF_NOT_SUCCESS(FileWriterObserver_CreateCustom(nullptr, nullptr, nullptr, &on_after_object_write, nullptr, nullptr, nullptr, nullptr, &on_before_output_flush, nullptr, &state, observer.out()));

    FileGuard destination_file;
    FileWriterGuard file_writer;
    RETURN_ERROR_IF_NOT_SUCCESS(File_Create(options.destination_file.c_str(), destination_file.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(FileWriter_Create(file_writer.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(FileWriter_Subscribe(file_writer, observer));
    RETURN_ERROR_IF_NOT_SUCCESS(FileWriter_Write(file_writer, source_file, destination_file));

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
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
        exit_code = process_sign_observer(*options);
    });
}
