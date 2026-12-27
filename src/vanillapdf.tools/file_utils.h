#ifndef _VANILLAPDF_TOOLS_FILE_UTILS_H
#define _VANILLAPDF_TOOLS_FILE_UTILS_H

#include "dictionary_object_utils.h"
#include "array_object_utils.h"
#include "object_utils.h"

// A helper class for the syntax objects. The rules of these classes are in object_utils.h.

class FileUtils {
public:
    // Makes the dictionary a new indirect object of the file
    static void RegisterIndirectObject(FileHandle* file, DictionaryObjectHandle* dictionary);

    // The document catalog (/Root of the last trailer)
    static DictionaryObjectGuard GetCatalog(FileHandle* file);

    // Follows the first kid of each page tree node down to the first page
    static DictionaryObjectGuard GetFirstPage(DictionaryObjectHandle* catalog);
};

#endif /* _VANILLAPDF_TOOLS_FILE_UTILS_H */
