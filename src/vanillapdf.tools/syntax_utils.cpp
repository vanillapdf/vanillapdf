#include "syntax_utils.h"

#include <utility>

// ---- ObjectUtils ----

ObjectGuard ObjectUtils::CreateName(const char* value) {
    NameObjectGuard name;
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(NameObject_CreateFromDecodedString(value, name.out()));
    THROW_IF_NOT_SUCCESS(NameObject_ToObject(name, result.out()));
    return result;
}

ObjectGuard ObjectUtils::CreateInteger(bigint_type value) {
    IntegerObjectGuard integer;
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(IntegerObject_CreateFromIntegerValue(value, integer.out()));
    THROW_IF_NOT_SUCCESS(IntegerObject_ToObject(integer, result.out()));
    return result;
}

ObjectGuard ObjectUtils::CreateLiteralString(const char* value) {
    LiteralStringObjectGuard literal_string;
    StringObjectGuard string;
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(LiteralStringObject_CreateFromDecodedString(value, literal_string.out()));
    THROW_IF_NOT_SUCCESS(LiteralStringObject_ToStringObject(literal_string, string.out()));
    THROW_IF_NOT_SUCCESS(StringObject_ToObject(string, result.out()));
    return result;
}

ObjectGuard ObjectUtils::CreateHexadecimalString(void) {
    HexadecimalStringObjectGuard hexadecimal_string;
    StringObjectGuard string;
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(HexadecimalStringObject_Create(hexadecimal_string.out()));
    THROW_IF_NOT_SUCCESS(HexadecimalStringObject_ToStringObject(hexadecimal_string, string.out()));
    THROW_IF_NOT_SUCCESS(StringObject_ToObject(string, result.out()));
    return result;
}

ObjectGuard ObjectUtils::CreateReference(ObjectHandle* target) {
    IndirectReferenceObjectGuard reference;
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(IndirectReferenceObject_Create(reference.out()));
    THROW_IF_NOT_SUCCESS(IndirectReferenceObject_SetReferencedObject(reference, target));
    THROW_IF_NOT_SUCCESS(IndirectReferenceObject_ToObject(reference, result.out()));
    return result;
}

ObjectGuard ObjectUtils::ToObject(DictionaryObjectHandle* value) {
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(DictionaryObject_ToObject(value, result.out()));
    return result;
}

ObjectGuard ObjectUtils::ToObject(ArrayObjectHandle* value) {
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(ArrayObject_ToObject(value, result.out()));
    return result;
}

ObjectType ObjectUtils::GetObjectType(ObjectHandle* object) {
    ObjectType result = ObjectType_Undefined;
    THROW_IF_NOT_SUCCESS(Object_GetObjectType(object, &result));
    return result;
}

void ObjectUtils::ResolveReference(ObjectGuard& object) {
    ObjectType object_type = GetObjectType(object);
    if (object_type != ObjectType_IndirectReference) {
        return;
    }

    IndirectReferenceObjectGuard reference;
    ObjectGuard referenced_object;
    THROW_IF_NOT_SUCCESS(IndirectReferenceObject_FromObject(object, reference.out()));
    THROW_IF_NOT_SUCCESS(IndirectReferenceObject_GetReferencedObject(reference, referenced_object.out()));
    object = std::move(referenced_object);
}

// ---- DictionaryObjectUtils ----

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

ArrayObjectGuard DictionaryObjectUtils::FindOrCreateArray(DictionaryObjectHandle* dictionary, const char* key) {
    ArrayObjectGuard result;
    if (TryFindArray(dictionary, key, result)) {
        return result;
    }

    result = ArrayObjectUtils::Create();
    InsertArray(dictionary, key, result);
    return result;
}

// ---- ArrayObjectUtils ----

ArrayObjectGuard ArrayObjectUtils::Create(void) {
    ArrayObjectGuard result;
    THROW_IF_NOT_SUCCESS(ArrayObject_Create(result.out()));
    return result;
}

void ArrayObjectUtils::Append(ArrayObjectHandle* array, ObjectHandle* value) {
    THROW_IF_NOT_SUCCESS(ArrayObject_Append(array, value));
}

void ArrayObjectUtils::AppendInteger(ArrayObjectHandle* array, bigint_type value) {
    ObjectGuard integer = ObjectUtils::CreateInteger(value);
    Append(array, integer);
}

void ArrayObjectUtils::AppendReference(ArrayObjectHandle* array, DictionaryObjectHandle* target) {
    ObjectGuard target_object = ObjectUtils::ToObject(target);
    ObjectGuard reference = ObjectUtils::CreateReference(target_object);
    Append(array, reference);
}

size_type ArrayObjectUtils::GetSize(ArrayObjectHandle* array) {
    size_type result = 0;
    THROW_IF_NOT_SUCCESS(ArrayObject_GetSize(array, &result));
    return result;
}

ObjectGuard ArrayObjectUtils::GetValue(ArrayObjectHandle* array, size_type index) {
    ObjectGuard result;
    THROW_IF_NOT_SUCCESS(ArrayObject_GetValue(array, index, result.out()));
    return result;
}

// ---- FileUtils ----

void FileUtils::RegisterIndirectObject(FileHandle* file, DictionaryObjectHandle* dictionary) {
    ObjectGuard dictionary_object = ObjectUtils::ToObject(dictionary);
    XrefUsedEntryGuard entry;
    THROW_IF_NOT_SUCCESS(File_AllocateNewEntry(file, entry.out()));
    THROW_IF_NOT_SUCCESS(XrefUsedEntry_SetReference(entry, dictionary_object));
}

DictionaryObjectGuard FileUtils::GetCatalog(FileHandle* file) {
    XrefChainGuard xref_chain;
    XrefChainIteratorGuard xref_iterator;
    XrefGuard xref;
    DictionaryObjectGuard trailer;
    THROW_IF_NOT_SUCCESS(File_XrefChain(file, xref_chain.out()));
    THROW_IF_NOT_SUCCESS(XrefChain_GetIterator(xref_chain, xref_iterator.out()));
    THROW_IF_NOT_SUCCESS(XrefChainIterator_GetValue(xref_iterator, xref.out()));
    THROW_IF_NOT_SUCCESS(Xref_GetTrailerDictionary(xref, trailer.out()));
    return DictionaryObjectUtils::FindDictionary(trailer, "Root");
}

DictionaryObjectGuard FileUtils::GetFirstPage(DictionaryObjectHandle* catalog) {
    DictionaryObjectGuard result = DictionaryObjectUtils::FindDictionary(catalog, "Pages");

    while (true) {
        ArrayObjectGuard kids;
        if (!DictionaryObjectUtils::TryFindArray(result, "Kids", kids)) {
            return result;
        }

        size_type kid_count = ArrayObjectUtils::GetSize(kids);
        if (kid_count == 0) {
            throw ToolsException(VANILLAPDF_ERROR_OBJECT_MISSING, "The document has no pages");
        }

        ObjectGuard first_kid = ArrayObjectUtils::GetValue(kids, 0);
        ObjectUtils::ResolveReference(first_kid);
        THROW_IF_NOT_SUCCESS(DictionaryObject_FromObject(first_kid, result.out()));
    }
}
