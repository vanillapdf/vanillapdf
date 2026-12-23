#include "dictionary_object_utils.h"

#include <string>

DictionaryObjectGuard DictionaryObjectUtils::Create(void) {
    DictionaryObjectGuard result;
    THROW_IF_NOT_SUCCESS(DictionaryObject_Create(result.out()));
    return result;
}

NameObjectGuard DictionaryObjectUtils::CreateKey(const char* key) {
    NameObjectGuard result;
    THROW_IF_NOT_SUCCESS(NameObject_CreateFromDecodedString(key, result.out()));
    return result;
}

void DictionaryObjectUtils::Insert(DictionaryObjectHandle* dictionary, const char* key, ObjectHandle* value) {
    NameObjectGuard key_name = CreateKey(key);
    THROW_IF_NOT_SUCCESS(DictionaryObject_Insert(dictionary, key_name, value, VANILLAPDF_RV_TRUE));
}

void DictionaryObjectUtils::InsertName(DictionaryObjectHandle* dictionary, const char* key, const char* value) {
    ObjectGuard name = ObjectUtils::CreateName(value);
    Insert(dictionary, key, name);
}

void DictionaryObjectUtils::InsertInteger(DictionaryObjectHandle* dictionary, const char* key, bigint_type value) {
    ObjectGuard integer = ObjectUtils::CreateInteger(value);
    Insert(dictionary, key, integer);
}

void DictionaryObjectUtils::InsertDictionary(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectHandle* value) {
    ObjectGuard value_object = ObjectUtils::ToObject(value);
    Insert(dictionary, key, value_object);
}

void DictionaryObjectUtils::InsertArray(DictionaryObjectHandle* dictionary, const char* key, ArrayObjectHandle* value) {
    ObjectGuard value_object = ObjectUtils::ToObject(value);
    Insert(dictionary, key, value_object);
}

void DictionaryObjectUtils::InsertReference(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectHandle* target) {
    ObjectGuard target_object = ObjectUtils::ToObject(target);
    ObjectGuard reference = ObjectUtils::CreateReference(target_object);
    Insert(dictionary, key, reference);
}

ObjectGuard DictionaryObjectUtils::Find(DictionaryObjectHandle* dictionary, const char* key) {
    ObjectGuard result;
    if (!TryFind(dictionary, key, result)) {
        std::string message = std::string("The dictionary has no /") + key;
        throw ToolsException(VANILLAPDF_ERROR_OBJECT_MISSING, message);
    }

    return result;
}

bool DictionaryObjectUtils::TryFind(DictionaryObjectHandle* dictionary, const char* key, ObjectGuard& result) {
    NameObjectGuard key_name = CreateKey(key);
    boolean_type contains = VANILLAPDF_RV_FALSE;
    THROW_IF_NOT_SUCCESS(DictionaryObject_TryFind(dictionary, key_name, &contains, result.out()));
    return (contains == VANILLAPDF_RV_TRUE);
}

DictionaryObjectGuard DictionaryObjectUtils::FindDictionary(DictionaryObjectHandle* dictionary, const char* key) {
    DictionaryObjectGuard result;
    if (!TryFindDictionary(dictionary, key, result)) {
        std::string message = std::string("The dictionary has no /") + key;
        throw ToolsException(VANILLAPDF_ERROR_OBJECT_MISSING, message);
    }

    return result;
}

bool DictionaryObjectUtils::TryFindDictionary(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectGuard& result) {
    ObjectGuard value;
    if (!TryFind(dictionary, key, value)) {
        return false;
    }

    ObjectUtils::ResolveReference(value);
    THROW_IF_NOT_SUCCESS(DictionaryObject_FromObject(value, result.out()));
    return true;
}

bool DictionaryObjectUtils::TryFindArray(DictionaryObjectHandle* dictionary, const char* key, ArrayObjectGuard& result) {
    ObjectGuard value;
    if (!TryFind(dictionary, key, value)) {
        return false;
    }

    ObjectUtils::ResolveReference(value);
    THROW_IF_NOT_SUCCESS(ArrayObject_FromObject(value, result.out()));
    return true;
}

bool DictionaryObjectUtils::TryFindInteger(DictionaryObjectHandle* dictionary, const char* key, bigint_type& result) {
    ObjectGuard value;
    if (!TryFind(dictionary, key, value)) {
        return false;
    }

    ObjectUtils::ResolveReference(value);

    IntegerObjectGuard integer;
    THROW_IF_NOT_SUCCESS(IntegerObject_FromObject(value, integer.out()));
    THROW_IF_NOT_SUCCESS(IntegerObject_GetIntegerValue(integer, &result));
    return true;
}

bool DictionaryObjectUtils::TryFindString(DictionaryObjectHandle* dictionary, const char* key, std::string& result) {
    ObjectGuard value;
    if (!TryFind(dictionary, key, value)) {
        return false;
    }

    ObjectUtils::ResolveReference(value);

    StringObjectGuard string_object;
    BufferGuard string_value;
    THROW_IF_NOT_SUCCESS(StringObject_FromObject(value, string_object.out()));
    THROW_IF_NOT_SUCCESS(StringObject_GetValue(string_object, string_value.out()));

    string_type string_data = nullptr;
    size_type string_size = 0;
    THROW_IF_NOT_SUCCESS(Buffer_GetData(string_value, &string_data, &string_size));

    result.assign(string_data, string_size);
    return true;
}

ArrayObjectGuard DictionaryObjectUtils::FindOrCreateArray(DictionaryObjectHandle* dictionary, const char* key) {
    ArrayObjectGuard result;
    if (TryFindArray(dictionary, key, result)) {
        return result;
    }

    result = ArrayObjectUtils::Create();
    InsertArray(dictionary, key, result);
    return result;
}
