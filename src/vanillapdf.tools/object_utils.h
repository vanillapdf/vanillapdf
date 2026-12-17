#ifndef _VANILLAPDF_TOOLS_OBJECT_UTILS_H
#define _VANILLAPDF_TOOLS_OBJECT_UTILS_H

#include "tools_utils.h"

// Helpers for the syntax objects of the C API, one class for each object they work on:
// ObjectUtils, ArrayObjectUtils, DictionaryObjectUtils and FileUtils. The class
// names mirror the C API prefixes: DictionaryObject_Insert is DictionaryObjectUtils::Insert.
//
// - A method that creates or returns an object hands it back in a guard.
// - Insert<Type> and Append<Type> name the type of the value, not of the container.
// - TryFind returns false when the entry is missing; Find throws.
// - Every helper throws ToolsException when a C API call fails.

class ObjectUtils {
public:
    static ObjectGuard CreateName(const char* value);
    static ObjectGuard CreateInteger(bigint_type value);
    static ObjectGuard CreateLiteralString(const char* value);
    static ObjectGuard CreateHexadecimalString(void);

    // An indirect reference to the object. The object becomes indirect once it is
    // registered with FileUtils::RegisterIndirectObject.
    static ObjectGuard CreateReference(ObjectHandle* target);

    static ObjectGuard ToObject(DictionaryObjectHandle* value);
    static ObjectGuard ToObject(ArrayObjectHandle* value);

    static ObjectType GetObjectType(ObjectHandle* object);

    // Replaces an indirect reference with the object it points to. A direct object stays as it is.
    static void ResolveReference(ObjectGuard& object);
};

#endif /* _VANILLAPDF_TOOLS_OBJECT_UTILS_H */
