#include "object_utils.h"

#include <utility>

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
