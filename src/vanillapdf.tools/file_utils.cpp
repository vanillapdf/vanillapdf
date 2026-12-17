#include "file_utils.h"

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
