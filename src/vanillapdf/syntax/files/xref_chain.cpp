#include "precompiled.h"

#include "syntax/files/xref_chain.h"

#include "syntax/utils/output_pointer.h"
#include "syntax/exceptions/syntax_exceptions.h"

namespace vanillapdf {
namespace syntax {

XrefEntryBasePtr XrefChain::GetXrefEntry(types::big_uint obj_number, types::ushort gen_number) const {
    for (auto it = _list.begin(); it != _list.end(); it++) {
        auto xref = (*it);

        OutputXrefEntryBasePtr found;
        if (!xref->TryFind(obj_number, found)) {
            continue;
        }

        if (found->GetGenerationNumber() != gen_number) {
            continue;
        }

        // 2026-12-02: Disabled until the xref repair is redesigned,
        // see https://github.com/vanillapdf/vanillapdf/issues/677
        // Damaged files can have entries pointing to the wrong object.
        // When such an entry is loaded, it takes the number of the object it points to,
        // but the table still finds it under the old number until it is repaired.
        //assert(found->GetObjectNumber() == obj_number && found->GetGenerationNumber() == gen_number);
        return *found;
    }

    spdlog::error("Xref entry {} {} was not found in the list", obj_number, gen_number);
    throw ObjectMissingException(obj_number, gen_number);
}

bool XrefChain::Contains(types::big_uint obj_number, types::ushort gen_number) const {
    for (auto it = _list.begin(); it != _list.end(); it++) {
        auto xref = (*it);

        OutputXrefEntryBasePtr found;
        if (!xref->TryFind(obj_number, found)) {
            continue;
        }

        if (found->GetGenerationNumber() != gen_number) {
            continue;
        }

        // 2026-12-02: Disabled until the xref repair is redesigned, see GetXrefEntry
        // and https://github.com/vanillapdf/vanillapdf/issues/677
        //assert(found->GetObjectNumber() == obj_number && found->GetGenerationNumber() == gen_number);
        return true;
    }

    return false;
}

bool XrefChain::TryGetCurrentEntry(types::big_uint obj_number, OutputXrefEntryBasePtr& result) const {

    // The sections are ordered from the newest. A hybrid section looks in its
    // table first and then in its cross-reference stream (7.5.8.4).
    for (auto& xref : _list) {
        if (xref->TryFind(obj_number, result)) {
            return true;
        }
    }

    return false;
}

bool XrefChain::IsCurrentEntry(XrefEntryBasePtr entry) const {
    auto object_number = entry->GetObjectNumber();

    OutputXrefEntryBasePtr current_entry;
    bool has_current_entry = TryGetCurrentEntry(object_number, current_entry);
    if (!has_current_entry) {
        return false;
    }

    auto current_entry_value = *current_entry;
    return current_entry_value.Identity(entry);
}

bool XrefChain::ReleaseEntry(XrefUsedEntryBasePtr entry) {

    for (auto& xref : _list) {
        auto object_number = entry->GetObjectNumber();

        OutputXrefEntryBasePtr found;
        if (!xref->TryFind(object_number, found)) {
            continue;
        }

        if (found->GetGenerationNumber() != entry->GetGenerationNumber()) {
            continue;
        }

        bool removed = xref->Remove(object_number);
        assert(removed && "Could not remove the xref entry");

        if (removed) {
            // Adobe acrobat has problems with gaps inside xref streams
            // I wasn't able to find out why, so lets be nice and insert
            // a fresh free entry as a placeholder for the item that is missing

            // TODO maybe set next free object number?
            XrefFreeEntryPtr freed_entry = make_deferred<XrefFreeEntry>(entry->GetObjectNumber(), static_cast<types::ushort>(0));
            xref->Add(freed_entry);
        }

        return removed;
    }

    return false;
}

} // syntax
} // vanillapdf
