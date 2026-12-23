#include "file_utils.h"

#include <set>
#include <string>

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

    // The object numbers of the nodes on the way down. A malformed page tree
    // can lead back to one of them, and the walk would never end.
    std::set<biguint_type> visited_nodes;

    while (true) {

        // A direct node has no object number. It cannot be reached twice,
        // because only a reference can lead back to a node.
        boolean_type is_indirect = VANILLAPDF_RV_FALSE;
        ObjectGuard result_object = ObjectUtils::ToObject(result);
        THROW_IF_NOT_SUCCESS(Object_IsIndirect(result_object, &is_indirect));

        if (is_indirect == VANILLAPDF_RV_TRUE) {
            biguint_type object_number = 0;
            THROW_IF_NOT_SUCCESS(Object_GetObjectNumber(result_object, &object_number));

            auto inserted = visited_nodes.insert(object_number);
            if (!inserted.second) {
                throw ToolsException(VANILLAPDF_ERROR_PARSE_EXCEPTION, "The page tree reaches the node " + std::to_string(object_number) + " more than once");
            }
        }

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
