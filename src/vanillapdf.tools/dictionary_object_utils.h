#ifndef _VANILLAPDF_TOOLS_DICTIONARY_OBJECT_UTILS_H
#define _VANILLAPDF_TOOLS_DICTIONARY_OBJECT_UTILS_H

#include "object_utils.h"
#include "array_object_utils.h"

#include <string>

// A helper class for the syntax objects. The rules of these classes are in object_utils.h.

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

    // The bytes of a literal or a hexadecimal string, as they are after decoding
    static bool TryFindString(DictionaryObjectHandle* dictionary, const char* key, std::string& result);

    // Finds an array entry, or creates and inserts an empty one
    static ArrayObjectGuard FindOrCreateArray(DictionaryObjectHandle* dictionary, const char* key);

private:
    static NameObjectGuard CreateKey(const char* key);
};

#endif /* _VANILLAPDF_TOOLS_DICTIONARY_OBJECT_UTILS_H */
