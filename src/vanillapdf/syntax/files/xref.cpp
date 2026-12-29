#include "precompiled.h"

#include "syntax/files/xref.h"
#include "syntax/utils/name_constants.h"
#include "syntax/utils/output_pointer.h"
#include "syntax/exceptions/syntax_exceptions.h"

#include "utils/math_utils.h"
#include "utils/streams/stream_utils.h"

#include <bitset>
#include <climits>

namespace vanillapdf {
namespace syntax {

void XrefStream::RecalculateContent() {

    // Always recalculate. The writer calls this after it gave the entries their
    // offsets in the written file, so the stored data is out of date whether or
    // not the stream records a change. A clone of the stream, which the writer
    // builds without recording its changes, kept the data of the source:
    //   Clone (not initialized) -> new offsets, new /W -> IsDirty false -> old data with the new /W
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/840

    auto header = _stream->GetHeader();
    if (!header->Contains(constant::Name::W)) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Stream header does not contain width");
    }

    auto fields = header->FindAs<ArrayObjectPtr<IntegerObjectPtr>>(constant::Name::W);

    if (fields->GetSize() != 3) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Xref stream /W shall contain three integers, but contains {}", fields->GetSize());
    }

    auto field1_size = fields->GetValue(0);
    auto field2_size = fields->GetValue(1);
    auto field3_size = fields->GetValue(2);

    auto sorted_entries = Entries();
    std::sort(sorted_entries.begin(), sorted_entries.end());

    // Check and update field sizes according to maximum value
    IntegerObjectPtr field2_max;
    IntegerObjectPtr field3_max;

    for (auto entry : sorted_entries) {
        if (entry->GetUsage() == XrefEntryBase::Usage::Free) {
            auto free_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefFreeEntryPtr>(entry);

            types::big_uint field2_bytes = (MostSignificantBit(free_entry->GetNextFreeObjectNumber()) / 8) + 1;
            types::big_uint field3_bytes = (MostSignificantBit(free_entry->GetGenerationNumber()) / 8) + 1;

            if (field2_bytes > field2_max->GetUnsignedIntegerValue()) {
                *field2_max = field2_bytes;
            }

            if (field3_bytes > field3_max->GetUnsignedIntegerValue()) {
                *field3_max = field3_bytes;
            }
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Used) {
            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);

            types::big_uint field2_bytes = (MostSignificantBit(used_entry->GetOffset()) / 8) + 1;
            types::big_uint field3_bytes = (MostSignificantBit(used_entry->GetGenerationNumber()) / 8) + 1;

            if (field2_bytes > field2_max->GetUnsignedIntegerValue()) {
                *field2_max = field2_bytes;
            }

            if (field3_bytes > field3_max->GetUnsignedIntegerValue()) {
                *field3_max = field3_bytes;
            }
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Compressed) {
            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);

            types::big_uint field2_bytes = (MostSignificantBit(compressed_entry->GetObjectStreamNumber()) / 8) + 1;
            types::big_uint field3_bytes = (MostSignificantBit(compressed_entry->GetIndex()) / 8) + 1;

            if (field2_bytes > field2_max->GetUnsignedIntegerValue()) {
                *field2_max = field2_bytes;
            }

            if (field3_bytes > field3_max->GetUnsignedIntegerValue()) {
                *field3_max = field3_bytes;
            }
        }
    }

    if (field2_max->GetUnsignedIntegerValue() > field2_size->GetUnsignedIntegerValue()) {
        *field2_size = field2_max->GetUnsignedIntegerValue();
    }

    if (field3_max->GetUnsignedIntegerValue() > field3_size->GetUnsignedIntegerValue()) {
        *field3_size = field3_max->GetUnsignedIntegerValue();
    }

    ArrayObjectPtr<IntegerObjectPtr> subsections;
    types::big_uint section_index = 0;
    types::big_uint section_size = 0;
    types::big_uint prev_number = 0;

    auto stream = StreamUtils::InputOutputStreamFromMemory();
    for (auto entry : sorted_entries) {
        types::big_uint current_number = entry->GetObjectNumber();

        if (section_size != 0) {
            auto continuous_number = SafeAddition<types::big_uint>(prev_number, 1);
            if (current_number != continuous_number) {
                IntegerObjectPtr section_index_obj = make_deferred<IntegerObject>(section_index);
                IntegerObjectPtr section_length_obj = make_deferred<IntegerObject>(section_size);
                subsections->Append(section_index_obj);
                subsections->Append(section_length_obj);

                section_index = current_number;
                section_size = 0;
            }
        }

        // Store number of previous object
        prev_number = current_number;
        section_size++;

        if (entry->GetUsage() == XrefEntryBase::Usage::Free) {
            auto free_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefFreeEntryPtr>(entry);

            WriteValue(*stream, 0, *field1_size);
            WriteValue(*stream, free_entry->GetNextFreeObjectNumber(), *field2_size);
            WriteValue(*stream, free_entry->GetGenerationNumber(), *field3_size);
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Used) {
            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);

            WriteValue(*stream, 1, *field1_size);
            WriteValue(*stream, used_entry->GetOffset(), *field2_size);
            WriteValue(*stream, used_entry->GetGenerationNumber(), *field3_size);
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Compressed) {
            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);

            WriteValue(*stream, 2, *field1_size);
            WriteValue(*stream, compressed_entry->GetObjectStreamNumber(), *field2_size);
            WriteValue(*stream, compressed_entry->GetIndex(), *field3_size);
            continue;
        }

        assert(false && "Incorrect entry type");
    }

    // Insert last remaining section
    IntegerObjectPtr section_index_obj = make_deferred<IntegerObject>(section_index);
    IntegerObjectPtr section_length_obj = make_deferred<IntegerObject>(section_size);
    subsections->Append(section_index_obj);
    subsections->Append(section_length_obj);

    if (header->Contains(constant::Name::Index)) {
        bool removed = header->Remove(constant::Name::Index);
        assert(removed); UNUSED(removed);
    }

    // Insert subsection info
    header->Insert(constant::Name::Index, subsections->Data());

    // TODO:
    // The DecodeParms encoding is currently not implemented
    // We have to either terminate the generation or remove the obstacle
    if (header->Contains(constant::Name::DecodeParms)) {
        bool removed = header->Remove(constant::Name::DecodeParms);
        assert(removed && "Could not remove item from dictionary"); UNUSED(removed);
    }

    auto new_data_string = stream->ToString();
    BufferPtr new_data = make_deferred_container<Buffer>(new_data_string.begin(), new_data_string.end());
    _stream->SetBody(new_data);
}

void XrefStream::WriteValue(IOutputStream& dest, types::big_uint value, int64_t width) {

    // Check if the value fits inside width
    //auto shifted_value = value >> (width * 8);

    auto width_bits = SafeMultiply<size_t, int64_t>(width, 8);

    // The statement 9 >> (8 * 8) actually results in value 9.
    // C++ for some reason does ROR bits instead of SHR
    // Let's handle this using bitset, which does work properly
    std::bitset<sizeof(value) * CHAR_BIT> value_bitstet(value);
    auto shifted_value_bitset = value_bitstet >> width_bits;
    auto shifted_value = shifted_value_bitset.to_ullong();

    // This means, that the operation would overflow
    assert(shifted_value == 0 && "Xref stream value overflow");
    if (shifted_value != 0) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Xref stream field width of {} byte(s) is too small for value {}", width, value);
    }

    // Writes <value> as a sequence of <width> bytes into <dest>
    // starting with most significant byte
    for (decltype(width) i = width - 1; i >= 0; --i) {
        unsigned char raw_byte = (value >> (i * 8)) & 0xFF;
        dest.Write(raw_byte);
    }
}

void XrefTable::Add(XrefEntryBasePtr entry) {
    bool is_free = ConvertUtils<XrefEntryBasePtr>::IsType<XrefFreeEntryPtr>(entry);
    bool is_used = ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryPtr>(entry);

    // Xref table can only stored free and used entries
    assert((is_free || is_used) && "Adding unsupported entry type into the xref table");
    if (!is_free && !is_used) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Adding unsupported entry type into the xref table");
    }

    // Perform the addition
    XrefBase::Add(entry);
}

void XrefBase::Add(XrefEntryBasePtr entry) {

    // insert_or_assign overwrites on conflict, matching previous behavior
    _entries.insert_or_assign(entry->GetObjectNumber(), entry);

    IncrementVersion();
}

bool XrefBase::Remove(types::big_uint obj_number) {
    bool removed = _entries.erase(obj_number) > 0;

    if (removed) {
        IncrementVersion();
    }

    return removed;
}

types::size_type XrefBase::GetSize(void) const noexcept {
    return _entries.size();
}

XrefEntryBasePtr XrefBase::Find(types::big_uint obj_number) const {
    auto found = _entries.find(obj_number);
    if (found == _entries.end()) {
        spdlog::error("Xref entry {} was not found in the list", obj_number);
        throw ObjectMissingException(obj_number);
    }

    return found->second;
}

bool XrefBase::TryFind(types::big_uint obj_number, OutputXrefEntryBasePtr& result) const {
    auto found = _entries.find(obj_number);
    if (found == _entries.end()) {
        return false;
    }

    result = found->second;
    return true;
}

bool XrefBase::Contains(types::big_uint obj_number) const {
    return _entries.find(obj_number) != _entries.end();
}

std::vector<XrefEntryBasePtr> XrefBase::Entries(void) const {
    std::vector<XrefEntryBasePtr> result;
    result.reserve(_entries.size());
    for (auto& [obj_num, entry] : _entries) {
        result.push_back(entry);
    }

    // Since we use unordered map, sort is required
    std::sort(
        result.begin(),
        result.end(),
        [](const XrefEntryBasePtr& left, const XrefEntryBasePtr& right) {
        return left->GetObjectNumber() < right->GetObjectNumber();
    });

    return result;
}

void XrefBase::Clear(void) noexcept {
    _entries.clear();
}

bool XrefBase::RebuildIndex(void) {

    // The map key is the object number from the cross-reference section.
    // Parsing the object can change the object number of the entry.
    // Such an entry can no longer be found under its key.
    //
    // Re-key only these entries, without Clear, so that iterators of the caller stay valid:
    // extract the stale nodes -> correct their keys -> insert the nodes back.
    //
    // Extract invalidates only the iterators to the extracted node.
    // Insert does not rehash, because the size does not grow above the original size.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/737
    std::vector<map_type::node_type> stale_nodes;

    // Extract all of the stale nodes first.
    // The corrected key of one entry can be the stale key of another entry.
    for (auto it = _entries.begin(); it != _entries.end();) {
        auto current = it;
        ++it;

        auto object_number = current->second->GetObjectNumber();
        if (object_number == current->first) {
            continue;
        }

        auto node = _entries.extract(current);
        stale_nodes.push_back(std::move(node));
    }

    if (stale_nodes.empty()) {
        return false;
    }

    for (auto& node : stale_nodes) {
        auto entry = node.mapped();
        auto object_number = entry->GetObjectNumber();

        // The key of an extracted node can be changed through key()
        node.key() = object_number;

        auto inserted = _entries.insert(std::move(node));
        if (inserted.inserted) {
            continue;
        }

        // Another entry already has this object number.
        // A free or null entry has no object behind it, so the re-keyed entry replaces it.
        // This is the case of a section that starts one number too high:
        // the free entry 0 is listed as 1, and the used entry for object 1 is listed as 2.
        auto existing_entry = inserted.position->second;
        auto existing_usage = existing_entry->GetUsage();
        if (existing_usage == XrefEntryBase::Usage::Free || existing_usage == XrefEntryBase::Usage::Null) {
            inserted.position->second = entry;
            continue;
        }

        // Two objects with the same object number.
        // Keep the existing entry, its object number in the section and in the object header match.
        // The re-keyed entry is dropped, and its object can no longer be found in this section.
        spdlog::warn("Cross-reference section contains two objects with number {}, the misnumbered entry is dropped", object_number);
    }

    IncrementVersion();

    return true;
}

XrefBase::iterator XrefBase::begin() {
    return _entries.begin();
}

XrefBase::const_iterator XrefBase::begin() const {
    return _entries.begin();
}

XrefBase::iterator XrefBase::end() {
    return _entries.end();
}

XrefBase::const_iterator XrefBase::end() const {
    return _entries.end();
}

XrefBase::iterator XrefBase::erase(const_iterator pos) {
    return _entries.erase(pos);
}

XrefEntryBasePtr XrefTable::Find(types::big_uint obj_number) const {
    OutputXrefEntryBasePtr found;
    if (!XrefBase::TryFind(obj_number, found) && HasHybridStream()) {
        return m_xref_stm->Find(obj_number);
    }

    if (found.empty()) {
        spdlog::error("Xref entry {} was not found in the list", obj_number);
        throw ObjectMissingException(obj_number);
    }

    return *found;
}

bool XrefTable::TryFind(types::big_uint obj_number, OutputXrefEntryBasePtr& result) const {
    if (XrefBase::TryFind(obj_number, result)) {
        return true;
    }

    if (HasHybridStream()) {
        return m_xref_stm->TryFind(obj_number, result);
    }

    return false;
}

bool XrefTable::Contains(types::big_uint obj_number) const {
    bool contains = XrefBase::Contains(obj_number);
    if (!contains && HasHybridStream()) {
        return m_xref_stm->Contains(obj_number);
    }

    return contains;
}

DictionaryObjectPtr XrefTable::GetTrailerDictionary(void) const {
    return m_trailer_dictionary;
}

void XrefTable::SetTrailerDictionary(DictionaryObjectPtr dictionary) {
    m_trailer_dictionary = dictionary;
}

bool XrefTable::HasHybridStream(void) const {
    return !m_xref_stm.empty();
}

XrefStreamPtr XrefTable::GetHybridStream(void) const {
    bool has_stream = HasHybridStream();

    assert(has_stream && "Trying to access hybrid stream, that was not set");

    if (!has_stream) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Trying to access hybrid stream, that was not set");
    }

    return m_xref_stm;
}

void XrefTable::SetHybridStream(XrefStreamPtr stream) {
    m_xref_stm = stream;
}

void XrefStream::SetFile(WeakReference<File> file) noexcept {
    auto stream = GetStreamObject();
    return stream->SetFile(file);
}

WeakReference<File> XrefStream::GetFile() const noexcept {
    auto stream = GetStreamObject();
    return stream->GetFile();
}

types::stream_offset XrefStream::GetOffset() const {
    auto stream = GetStreamObject();
    return stream->GetOffset();
}

void XrefStream::SetOffset(types::stream_offset offset) {
    auto stream = GetStreamObject();
    stream->SetOffset(offset);
}

bool XrefStream::IsDirty(void) const {
    auto stream = GetStreamObject();
    return stream->IsDirty();
}

void XrefStream::SetDirty(bool dirty) noexcept {
    auto stream = GetStreamObject();
    return stream->SetDirty(dirty);
}

DictionaryObjectPtr XrefStream::GetTrailerDictionary(void) const {
    auto stream = GetStreamObject();
    return stream->GetHeader();
}

void XrefStream::SetTrailerDictionary(DictionaryObjectPtr dictionary) {
    auto stream = GetStreamObject();
    stream->SetHeader(dictionary);
}

StreamObjectPtr XrefStream::GetStreamObject(void) const {
    bool has_stream = !_stream.empty();

    assert(has_stream && "Trying to access stream object, that was not set");

    if (!has_stream) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Trying to access stream object, that was not set");
    }

    return _stream;
}

void XrefStream::SetStreamObject(StreamObjectPtr stream) {
    _stream = stream;
    IncrementVersion();
}

} // syntax
} // vanillapdf
