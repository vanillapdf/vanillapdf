#ifndef _VANILLAPDF_TOOLS_SYNTAX_UTILS_H
#define _VANILLAPDF_TOOLS_SYNTAX_UTILS_H

#include "tools_utils.h"

// Helpers for the syntax objects of the C API, grouped by the object they work on. The class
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

class DictionaryObjectUtils {
public:
    static DictionaryObjectGuard Create(void);

    // Insert replaces an existing entry
    static void Insert(DictionaryObjectHandle* dictionary, const char* key, ObjectHandle* value);
    static void InsertName(DictionaryObjectHandle* dictionary, const char* key, const char* value);
    static void InsertInteger(DictionaryObjectHandle* dictionary, const char* key, bigint_type value);
    static void InsertDictionary(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectHandle* value);
    static void InsertArray(DictionaryObjectHandle* dictionary, const char* key, ArrayObjectHandle* value);
    static void InsertReference(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectHandle* target);

    // The entry as it is stored, without resolving an indirect reference
    static ObjectGuard Find(DictionaryObjectHandle* dictionary, const char* key);
    static bool TryFind(DictionaryObjectHandle* dictionary, const char* key, ObjectGuard& result);

    // The entry with an indirect reference resolved. An entry of another type throws.
    static DictionaryObjectGuard FindDictionary(DictionaryObjectHandle* dictionary, const char* key);
    static bool TryFindDictionary(DictionaryObjectHandle* dictionary, const char* key, DictionaryObjectGuard& result);
    static bool TryFindArray(DictionaryObjectHandle* dictionary, const char* key, ArrayObjectGuard& result);
    static bool TryFindInteger(DictionaryObjectHandle* dictionary, const char* key, bigint_type& result);

    // Finds an array entry, or creates and inserts an empty one
    static ArrayObjectGuard FindOrCreateArray(DictionaryObjectHandle* dictionary, const char* key);

private:
    static NameObjectGuard CreateKey(const char* key);
};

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

class FileUtils {
public:
    // Makes the dictionary a new indirect object of the file
    static void RegisterIndirectObject(FileHandle* file, DictionaryObjectHandle* dictionary);

    // The document catalog (/Root of the last trailer)
    static DictionaryObjectGuard GetCatalog(FileHandle* file);

    // Follows the first kid of each page tree node down to the first page
    static DictionaryObjectGuard GetFirstPage(DictionaryObjectHandle* catalog);
};

#endif /* _VANILLAPDF_TOOLS_SYNTAX_UTILS_H */
