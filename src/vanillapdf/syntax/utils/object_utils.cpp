#include "precompiled.h"

#include "syntax/utils/object_utils.h"
#include "syntax/objects/dictionary_object.h"
#include "syntax/objects/stream_object.h"
#include "syntax/exceptions/syntax_exceptions.h"

#include <vector>

namespace vanillapdf {
namespace syntax {

ContainableObjectPtr ObjectUtils::RemoveIndirection(ContainableObjectPtr value) {
    std::map<IndirectReferenceId, bool> visited;
    return RemoveIndirection(value, visited);
}

ContainableObjectPtr ObjectUtils::RemoveIndirection(ContainableObjectPtr value, std::map<IndirectReferenceId, bool>& visited) {

    bool is_reference = IsType<IndirectReferenceObjectPtr>(value);
    if (is_reference) {
        auto reference = ConvertTo<IndirectReferenceObjectPtr>(value);
        auto referenced_object = reference->GetReferencedObject();

        // A stream is always an indirect object, the reference stays
        bool is_stream = IsType<StreamObjectPtr>(referenced_object);
        if (is_stream) {
            return value;
        }

        auto object_number = reference->GetReferencedObjectNumber();
        auto generation_number = reference->GetReferencedGenerationNumber();
        IndirectReferenceId reference_id(object_number, generation_number);

        bool is_visited = visited[reference_id];
        if (is_visited) {
            LOG_ERROR_AND_THROW(ParseException, "Cyclic reference was found for {} {} R", object_number, generation_number);
        }

        // The referenced object belongs to the document. Inserting it into the
        // value would make the value its owner, so a copy is inserted instead.
        auto referenced_value = ConvertTo<ContainableObjectPtr>(referenced_object);
        auto referenced_copy = Clone<ContainableObjectPtr>(referenced_value);

        // Only the references on the current path are a cycle, the same object
        // can be reached from two places
        visited[reference_id] = true;
        auto direct_value = RemoveIndirection(referenced_copy, visited);
        visited[reference_id] = false;

        return direct_value;
    }

    bool is_array = IsType<MixedArrayObjectPtr>(value);
    if (is_array) {
        auto array = ConvertTo<MixedArrayObjectPtr>(value);

        auto array_size = array->GetSize();
        for (decltype(array_size) i = 0; i < array_size; ++i) {
            auto item = array->GetValue(i);
            auto direct_item = RemoveIndirection(item, visited);

            // A nested array or dictionary was changed in place, only a reference is replaced
            bool is_item_reference = IsType<IndirectReferenceObjectPtr>(item);
            if (is_item_reference) {
                array->SetValue(i, direct_item);
            }
        }

        return value;
    }

    bool is_dictionary = IsType<DictionaryObjectPtr>(value);
    if (is_dictionary) {
        auto dictionary = ConvertTo<DictionaryObjectPtr>(value);

        // Replacing an entry while the dictionary is iterated would invalidate
        // the iterator, so the references are replaced after the loop
        std::vector<NameObjectPtr> reference_keys;
        for (auto& item : *dictionary) {
            bool is_item_reference = IsType<IndirectReferenceObjectPtr>(item.second);
            if (is_item_reference) {
                reference_keys.push_back(item.first);
                continue;
            }

            RemoveIndirection(item.second, visited);
        }

        for (auto& reference_key : reference_keys) {
            auto item = dictionary->Find(reference_key);
            auto direct_item = RemoveIndirection(item, visited);
            dictionary->Insert(reference_key, direct_item, true);
        }

        return value;
    }

    return value;
}

} // syntax
} // vanillapdf
