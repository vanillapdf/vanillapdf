#ifndef _VANILLAPDF_TOOLS_ARRAY_OBJECT_UTILS_H
#define _VANILLAPDF_TOOLS_ARRAY_OBJECT_UTILS_H

#include "object_utils.h"

// A helper class for the syntax objects. The rules of these classes are in object_utils.h.

class ArrayObjectUtils {
public:
    static ArrayObjectGuard Create(void);

    static void Append(ArrayObjectHandle* array, ObjectHandle* value);
    static void AppendInteger(ArrayObjectHandle* array, bigint_type value);
    static void AppendReference(ArrayObjectHandle* array, DictionaryObjectHandle* target);

    static size_type GetSize(ArrayObjectHandle* array);

    // The item as it is stored, without resolving an indirect reference
    static ObjectGuard GetValue(ArrayObjectHandle* array, size_type index);
};

#endif /* _VANILLAPDF_TOOLS_ARRAY_OBJECT_UTILS_H */
