#include "precompiled.h"

#include "syntax/files/file.h"
#include "syntax/files/xref_entry.h"

#include "syntax/parsers/parser.h"
#include "syntax/utils/name_constants.h"
#include "syntax/utils/output_pointer.h"
#include "syntax/exceptions/syntax_exceptions.h"

#include "utils/streams/input_position_guard.h"

namespace vanillapdf {
namespace syntax {

XrefEntryBase::XrefEntryBase(types::big_uint obj_number, types::ushort gen_number)
    : _obj_number(obj_number), _gen_number(gen_number) {
}

XrefUsedEntryBase::XrefUsedEntryBase(types::big_uint obj_number, types::ushort gen_number)
    : XrefEntryBase(obj_number, gen_number) {
    m_access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());

    // ObjectPtr default constructs to the NullObject singleton, which is not empty.
    // HasReference tests the empty state, so every entry starts without a reference.
    _reference.reset();
}

XrefFreeEntry::XrefFreeEntry(types::big_uint obj_number, types::ushort gen_number)
    : XrefFreeEntry(obj_number, gen_number, 0) {
}

XrefFreeEntry::XrefFreeEntry(types::big_uint obj_number, types::ushort gen_number, types::big_uint next_free_object)
    : XrefEntryBase(obj_number, gen_number), m_next_free_object(next_free_object) {
}

XrefUsedEntry::XrefUsedEntry(types::big_uint obj_number, types::ushort gen_number)
    : XrefUsedEntry(obj_number, gen_number, constant::BAD_OFFSET) {
}

XrefUsedEntry::XrefUsedEntry(types::big_uint obj_number, types::ushort gen_number, types::stream_offset offset)
    : XrefUsedEntryBase(obj_number, gen_number), _offset(offset) {
}

XrefCompressedEntry::XrefCompressedEntry(types::big_uint obj_number, types::ushort gen_number)
    : XrefCompressedEntry(obj_number, gen_number, 0, 0) {
}

XrefCompressedEntry::XrefCompressedEntry(
    types::big_uint obj_number,
    types::ushort gen_number,
    types::big_uint object_stream_number,
    types::size_type index)
    : XrefUsedEntryBase(obj_number, gen_number),
    _object_stream_number(object_stream_number),
    _index(index) {
}

XrefUsedEntryBase::~XrefUsedEntryBase() {
    ReleaseReference(false);
}

bool XrefEntryBase::operator==(const XrefEntryBase& other) const {
    return (_obj_number == other._obj_number) && (_gen_number == other._gen_number);
}

bool XrefEntryBase::operator!=(const XrefEntryBase& other) const {
    return (_obj_number != other._obj_number) || (_gen_number != other._gen_number);
}

bool XrefEntryBase::operator<(const XrefEntryBase& other) const {
    if (_obj_number != other._obj_number) {
        return _obj_number < other._obj_number;
    }

    return _gen_number < other._gen_number;
}

void XrefUsedEntryBase::SetReference(ObjectPtr ref) {
    ACCESS_LOCK_GUARD(m_access_lock);

    auto weak_ref_xref = ref->GetXrefEntry();

    if (weak_ref_xref.IsActive() && !weak_ref_xref.IsEmpty()) {
        auto ref_xref = weak_ref_xref.GetReference();

        // TODO:
        // This can happen with XRefStm for example, where one object has direct xref table entry
        // and also hybrid reference stream entry, described in section
        // 7.5.8.4 Compatibility with Applications That Do Not Support Compressed Reference Streams.
        // We should probably keep 2 references to xref entry to accommodate this behavior.
        // Since the time is ticking, let's create and issue in the tracker and keep the note here.
        if (ref_xref != this) {
            spdlog::warn("Object {} {} at {} has multiple xref entries",
                ref_xref->GetObjectNumber(),
                ref_xref->GetGenerationNumber(),
                ref->GetOffset());
        }
    }

    ReleaseReference(true);

    _reference = ref;

    _reference->SetXrefEntry(this);

    if (IsInitialized()) {
        SetDirty();
    }
}

ObjectPtr XrefUsedEntryBase::GetReference(void) {
    Initialize();

    if (!HasReference()) {
        return NullObject::GetInstance();
    }

    return _reference;
}

bool XrefUsedEntryBase::HasReference(void) const noexcept {
    return !_reference.empty();
}

void XrefUsedEntryBase::ReleaseReference(bool check_object_xref) {
    // Entries without a materialized reference have nothing to release
    if (!HasReference()) {
        return;
    }

    ACCESS_LOCK_GUARD(m_access_lock);

    if (check_object_xref) {
        auto weak_ref_entry = _reference->GetXrefEntry();
        if (weak_ref_entry.IsActive() && !weak_ref_entry.IsEmpty()) {
            auto ref_entry = weak_ref_entry.GetReference();

            // TODO:
            // This can happen with XRefStm for example, where one object has direct xref table entry
            // and also hybrid reference stream entry, described in section
            // 7.5.8.4 Compatibility with Applications That Do Not Support Compressed Reference Streams.
            // We should probably keep 2 references to xref entry to accommodate this behavior.
            // Since the time is ticking, let's create and issue in the tracker and keep the note here.
            if (ref_entry != this) {
                spdlog::warn("Object {} {} at {} has multiple xref entries",
                    ref_entry->GetObjectNumber(),
                    ref_entry->GetGenerationNumber(),
                    _reference->GetOffset());
            }
        }

        _reference->ClearXrefEntry(false);
    }

    _reference.reset();
}

void XrefUsedEntry::Initialize(void) {
    if (IsInitialized()) {
        return;
    }

    if (!_file.IsActive()) {
        throw FileDisposedException();
    }

    if (_offset == constant::BAD_OFFSET) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Xref entry data offset is not initialized");
    }

    auto locked_file = _file.GetReference();
    auto input = locked_file->GetInputStream();

    // Multiple xref entries needs to be synchronized locking shared property such as input stream.
    // This prevents the cases, where 2 xref entries simultaneously check if the object was loaded,
    // where both of them do not find anything yet and both of them load the indirect object from disk.

    // Lock order: first the input stream lock, then the entry lock.
    //
    // Parsing already uses this order. Example, a stream with /Length 12 0 R:
    //   Initialize(stream entry) -> input stream lock -> parse /Length -> Initialize(entry 12) -> entry lock
    //
    // If this function took the entry lock first, two threads could deadlock:
    //   Thread 1: holds the input stream lock, waits for the lock of entry 12
    //   Thread 2: holds the lock of entry 12, waits for the input stream lock
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/696
    input->ExclusiveInputLock();

    auto unlock_lambda = [&input]() {
        input->ExclusiveInputUnlock();
    };

    SCOPE_GUARD(unlock_lambda);

    ACCESS_LOCK_GUARD(m_access_lock);

    if (IsInitialized()) {
        return;
    }

    spdlog::debug("Initializing xref USED entry {} {} at offset {}", _obj_number, _gen_number, _offset);

    // In case the we have a document with XRefStm, there are multiple entries for the same object.
    // What this means is that we are reading the same object multiple times and not sharing the reference.
    // We should try to search for such cases before actually reading from the disk.

    auto xref_chain = locked_file->GetXrefChain(false);

    for (auto xref : xref_chain) {
        OutputXrefEntryBasePtr xref_entry_result;
        if (!xref->TryFind(_obj_number, xref_entry_result)) {
            continue;
        }

        auto xref_entry = *xref_entry_result;
        if (xref_entry->GetGenerationNumber() != _gen_number) {
            continue;
        }

        if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryPtr>(xref_entry)) {
            continue;
        }

        auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(xref_entry);

        if (!used_entry->IsInitialized()) {
            continue;
        }

        // This could be a regular update in the increment xref section,
        // describing a new object with the same object and generation number.
        // The generation number AFAIK is only incremented when the object is released
        // and then reacquired.
        if (used_entry->GetOffset() != _offset) {
            spdlog::warn("Initializing xref USED entry {} {} from another XRef entry, however the offset is {} instead of {}", _obj_number, _gen_number, used_entry->GetOffset(), _offset);
            continue;
        }

        auto used_entry_reference = used_entry->GetReference();
        
        SetReference(used_entry_reference);
        SetInitialized();
        
        // The object reference was shared from another xref entry
        // which was already initialized, no need to read from disk
        return;
    }

    // The object was not yet loaded, read indirect object from disk

    // Remember the position before moving to the object, and restore it afterwards.
    // Initialize can run inside another parse operation on the same thread:
    //   parse stream A -> resolve /Length 12 0 R of A -> Initialize(entry 12)
    // The parser of stream A continues from the restored position.
    InputPositionGuard position_guard(input);

    Parser parser(_file, input);

    types::big_uint obj_number = 0;
    types::ushort gen_number = 0;
    auto object = parser.ReadIndirectObject(_offset, obj_number, gen_number);

    position_guard.Restore();

    if (_obj_number != obj_number) {
        spdlog::warn("Object number in the XREF {} does not match the actual object {} at offset {}. Taking preference on the object", _obj_number, obj_number, _offset);
        _obj_number = obj_number;
    }

    if (_gen_number != gen_number) {
        spdlog::warn("Generation number in the XREF {} does not match the actual object {} at offset {}. Taking preference on the object", _gen_number, gen_number, _offset);
        _gen_number = gen_number;
    }

    SetReference(object);
    SetInitialized();
}

void XrefCompressedEntry::Initialize(void) {
    if (IsInitialized()) {
        return;
    }

    if (!_file.IsActive()) {
        throw FileDisposedException();
    }

    spdlog::debug("Initializing xref COMPRESSED entry {} {} inside object stream {}", _obj_number, _gen_number, _object_stream_number);

    auto locked_file = _file.GetReference();
    locked_file->InitializeObjectStream(_object_stream_number);

    // As far as I understand this logic, we do not need to lock the access
    // since the object stream initialization was moved to File and the File
    // does handle and prevent duplicit initialization.

    // There have been some deadlocks observed from the file PDF32000_2008.pdf,
    // when the objects were not initialized upfront and multiple xref entries
    // were referencing the same object stream, it has been parsed multiple times.
    // Please do check this file before tweaking this logic.

    if (!m_initialized) {
        spdlog::warn("Compressed entry number {} {} was supposed to be found in object stream number {}, but was not found. Treating as NULL reference", _obj_number, _gen_number, _object_stream_number);
    }
}

} // syntax
} // vanillapdf

namespace std {

size_t hash<vanillapdf::syntax::XrefEntryBasePtr>::operator()(const vanillapdf::syntax::XrefEntryBasePtr& entry) const {
    auto object_number = entry->GetObjectNumber();
    auto generation_number = entry->GetGenerationNumber();

    size_t hash = vanillapdf::constant::FNV1A_OFFSET_BASIS;
    hash ^= static_cast<size_t>(object_number);
    hash *= vanillapdf::constant::FNV1A_PRIME;
    hash ^= static_cast<size_t>(generation_number);
    hash *= vanillapdf::constant::FNV1A_PRIME;
    return hash;
}

} // std
