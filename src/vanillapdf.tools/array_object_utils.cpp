#include "array_object_utils.h"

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
