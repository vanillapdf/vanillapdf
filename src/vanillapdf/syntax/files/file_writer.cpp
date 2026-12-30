#include "precompiled.h"

#include "utils/resource.h"
#include "utils/character.h"
#include "utils/misc_utils.h"
#include "utils/math_utils.h"
#include "utils/license_info.h"
#include "utils/library_info.h"

#include "syntax/files/file_writer.h"
#include "syntax/files/file.h"
#include "syntax/files/xref.h"

#include "syntax/utils/output_pointer.h"
#include "syntax/utils/name_constants.h"

#include "syntax/exceptions/syntax_exceptions.h"

#include "contents/content_stream_parser.h"
#include "contents/content_stream_operations.h"
#include "contents/content_stream_objects.h"

#include "utils/streams/stream_utils.h"

#include <cmath>
#include <fstream>
#include <unordered_set>

#include <fmt/core.h>

namespace vanillapdf {
namespace syntax {

IFileWriterObserver::~IFileWriterObserver() {}
IFileWriterObservable::~IFileWriterObservable() {}

void FileWriter::Write(FilePtr source, FilePtr destination) {

    // Terminate if the source file was not initialized
    if (!source->IsInitialized()) {
        throw FileNotInitializedException(source->GetFilenameString());
    }

    if (!destination->IsInitialized()) {
        throw FileNotInitializedException(destination->GetFilenameString());
    }

    // TODO: https://github.com/vanillapdf/vanillapdf/issues/156
    // Detect and handle when source and destination are the same file
    // Currently causes infinite loop if both parameters point to the same file/data model

    std::string reason;

    // Verify that configuration flags are valid
    bool valid_configuration = ValidateConfiguration(source, reason);
    if (!valid_configuration) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "{}", reason);
    }

    // Get destination output stream
    auto output = destination->GetInputOutputStream();

    // Notify observers
    Initializing(output);

    // Write the file header
    auto new_header = CloneHeader(source, destination);
    WriteHeader(output, new_header);

    // Deep copy of all contents from the original source document
    auto new_chain = CloneXrefChain(source, destination);

    // Compress and optimize here
    CompressAndOptimize(destination);

    // Apply watermark
    ApplyWatermark(destination);

    // Dump whole cloned contents to the output
    WriteXrefChain(output, new_chain);

    // The written bytes are the first revision of the destination
    InitializeWrittenObjects(new_chain);

    // Notify observers
    BeforeOutputFlush(output);

    // Cleanup
    output->Flush();

    // Notify observers
    AfterOutputFlush(output);

    // Notify observers
    Finalizing(output);
}

void FileWriter::WriteIncremental(FilePtr source, FilePtr destination) {

    // Incremental update is a licensed feature
    if (!LicenseInfo::IsValid()) {
        LOG_ERROR_AND_THROW(LicenseRequiredException, "Incremental update is a licensed feature");
    }

    // Terminate if the source file was not initialized
    if (!source->IsInitialized()) {
        throw FileNotInitializedException(source->GetFilenameString());
    }

    if (!destination->IsInitialized()) {
        throw FileNotInitializedException(destination->GetFilenameString());
    }

    // A recovered file has no cross-reference section the update could refer
    // to with /Prev (7.5.6)
    if (source->IsRecovered()) {
        LOG_ERROR_AND_THROW(NotSupportedException, "Incremental update of a recovered file is not supported");
    }

    // A new file has its section only in memory, without an offset in the file.
    // There are no original bytes, and /Prev would have no section to refer to.
    // The state of the file does not allow the operation: write the file in
    // full first, and open the written file for an update.
    auto source_chain = source->GetXrefChain();
    if (source_chain->Empty()) {
        LOG_ERROR_AND_THROW(InvalidOperationException, "Incremental update of a file without a cross-reference section is not possible");
    }

    auto newest_xref = source_chain->Begin()->Value();
    auto newest_offset = newest_xref->GetOffset();
    if (newest_offset == constant::BAD_OFFSET) {
        LOG_ERROR_AND_THROW(InvalidOperationException, "Incremental update of a new file is not possible: the file has no original bytes");
    }

    // The original bytes stay encrypted the way they were, so an update
    // cannot change the encryption of the document
    if (source->IsEncryptionDirty()) {
        LOG_ERROR_AND_THROW(NotSupportedException, "Incremental update of a file with changed encryption is not supported");
    }

    // The update is encrypted the same way as the original bytes
    SetIncrementalEncryptionData(source, destination);

    auto input = source->GetInputStream();
    auto output = destination->GetInputOutputStream();

    // Notify observers
    Initializing(output);

    // Write original data
    CopyStreamContent(input, output);

    // The new section of the destination, holding copies of all changed entries
    OutputPointer<XrefBasePtr> incremental_xref;
    bool has_changes = TryCreateIncrementalXref(source, destination, incremental_xref);

    // Without changes, the original bytes are the whole update
    if (has_changes) {
        auto new_xref = *incremental_xref;

        // TODO check the there is newline at the end

        // Make an extra newline before starting new xref section
        output->WriteLine();

        // Insert the new section to destination xref chain
        // NOTE: This is required, so that indirect references are accessible
        auto dest_chain = destination->GetXrefChain();
        dest_chain->Append(new_xref);

        // Stream length to be adjusted according to calculated size
        RecalculateStreamsLength(new_xref);

        // The size covers the whole file, not only the new section
        RecalculateIncrementalXrefSize(source_chain, new_xref);

        // Write all body objects
        WriteXrefObjects(output, new_xref);

        // Write xref itself to output
        WriteXref(output, new_xref);
    }

    // Notify observers
    BeforeOutputFlush(output);

    // Cleanup
    output->Flush();

    // Notify observers
    AfterOutputFlush(output);

    // Notify observers
    Finalizing(output);
}

bool FileWriter::ValidateConfiguration(FilePtr source, std::string& reason) const {
    auto source_xref_chain = source->GetXrefChain();

    // Removing freed objects creates gaps in 
    if (m_remove_freed && !m_squash_table_space) {
        for (auto& xref : source_xref_chain) {
            if (ConvertUtils<XrefBasePtr>::IsType<XrefStreamPtr>(xref)) {

                reason = "Flag squash table space is disabled, while the source file contains cross-reference streams.\n"
                         "Either also disable remove freed objects flag, or enable squashing table space.";
                return false;
            }
        }
    }

    return true;
}

void FileWriter::RecalculateObjectStreamContent(XrefChainPtr chain, XrefBasePtr source) {

    // Disabled by the control flag
    if (!m_recalculate_object_stream_content) {
        return;
    }

    // Only matters for xref streams
    if (!ConvertUtils<XrefBasePtr>::IsType<XrefStreamPtr>(source)) {
        return;
    }

    // Convert to stream
    auto xref_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(source);

    // Store array of objects for every object stream
    std::unordered_map<types::big_uint, std::vector<XrefCompressedEntryPtr>> object_stream_map;

    for (auto& [obj_num, entry] : xref_stream) {

        // Ignore non-compressed entries
        if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefCompressedEntryPtr>(entry)) {
            continue;
        }

        // Convert to compressed entry
        auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);

        // Obtain required informations
        auto object_stream_number = compressed_entry->GetObjectStreamNumber();

        // Insert compressed object into map
        object_stream_map[object_stream_number].push_back(compressed_entry);
    }

    // After all entries have been acquired we begin with the recalculation
    for (auto pair : object_stream_map) {
        auto object_stream_number = pair.first;
        auto entries = pair.second;

        // 7.5.7 Object Streams: "The generation number of an object stream and of any compressed object shall be zero."
        bool object_stream_found = chain->Contains(object_stream_number, 0);

        if (!object_stream_found) {
            LOG_ERROR_AND_THROW(ParseException, "Object stream was not found");
        }

        auto object_stream_entry = chain->GetXrefEntry(object_stream_number, 0);
        bool object_stream_entry_used = ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryPtr>(object_stream_entry);

        if (!object_stream_entry_used) {
            LOG_ERROR_AND_THROW(ParseException, "Object stream is not in use");
        }

        auto object_stream_used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(object_stream_entry);
        auto object_stream_object = object_stream_used_entry->GetReference();

        // This can be caused by invalid source file or programming error as well
        // Let me know, if you find a document with this condition
        bool is_stream = ObjectUtils::IsType<StreamObjectPtr>(object_stream_object);

        if (!is_stream) {
            LOG_ERROR_AND_THROW(ParseException, "Object stream shall be a Stream, but is {}", Object::TypeName(object_stream_object->GetObjectType()));
        }

        auto object_stream = ObjectUtils::ConvertTo<StreamObjectPtr>(object_stream_object);

        // Sort compressed entries by index
        auto sorting_predicate = [](const XrefCompressedEntryPtr& left, const XrefCompressedEntryPtr& right) {
            return (left->GetIndex() < right->GetIndex());
        };

        std::sort(entries.begin(), entries.end(), sorting_predicate);

        // Verify there are no gaps
        types::size_type current_verify_index = 0;
        for (auto it = entries.begin(); it != entries.end(); ++it, ++current_verify_index) {
            auto entry = *it;

            // How to fix this?
            auto entry_index = entry->GetIndex();

            // TODO: if FixObjectStreamEntryIndex

            if (current_verify_index != entry_index) {
                spdlog::warn("Object stream entry index {} does not match expected {}", entry_index, current_verify_index);
            }
        }

        // Initialize output streams
        auto header_stream = StreamUtils::InputOutputStreamFromMemory();
        auto data_stream = StreamUtils::InputOutputStreamFromMemory();

        // Reset counting indexes
        types::stream_offset current_offset = 0;

        // Store flag only for first entries
        bool first = true;

        for (auto it = entries.begin(); it != entries.end(); ++it) {
            auto entry = *it;

            auto entry_object = entry->GetReference();
            auto entry_object_string = entry_object->ToPdf();

            // Write index with offset into header stream
            if (!first) {
                header_stream->Write(WhiteSpace::SPACE);
            }

            header_stream->Write(std::to_string(entry_object->GetObjectNumber()));
            header_stream->Write(WhiteSpace::SPACE);
            header_stream->Write(std::to_string(current_offset));

            // Write whole object into data stream
            if (!first) {
                data_stream->Write(WhiteSpace::SPACE);
            }

            data_stream->Write(entry_object_string);

            // Advance counters
            current_offset += entry_object_string.size() + 1;

            first = false;
        }

        auto header_string = header_stream->ToString();
        auto data_string = data_stream->ToString();

        // Merge header with data
        BufferPtr new_body;
        new_body->reserve(header_string.size() + data_string.size() + 1);
        new_body->insert(new_body.end(), header_string.begin(), header_string.end());
        new_body->insert(new_body.end(), ' ');
        new_body->insert(new_body.end(), data_string.begin(), data_string.end());

        // Store recalculated data
        object_stream->SetBody(new_body);

        // Update stream metadata
        auto header = object_stream->GetHeader();

        IntegerObjectPtr new_count = make_deferred<IntegerObject>(entries.size());
        header->Remove(constant::Name::N);
        header->Insert(constant::Name::N, new_count);

        IntegerObjectPtr new_offset = make_deferred<IntegerObject>(header_string.size() + 1);
        header->Remove(constant::Name::First);
        header->Insert(constant::Name::First, new_offset);
    }
}

void FileWriter::CloneHybridStreams(FilePtr source, FilePtr destination) {

    auto source_chain = source->GetXrefChain();
    auto destination_chain = destination->GetXrefChain();

    auto source_iterator = source_chain->begin();
    auto dest_iterator = destination_chain->begin();

    // Following for loop would crash if this is not true
    assert(source_chain->GetSize() == destination_chain->GetSize() && "Error in xref cloning");

    if (source_chain->GetSize() != destination_chain->GetSize()) {
        LOG_ERROR_AND_THROW(ParseException, "Cloned xref chain has {} xrefs, but the source has {}", destination_chain->GetSize(), source_chain->GetSize());
    }

    for (; dest_iterator != destination_chain->end(); ++dest_iterator, ++source_iterator) {
        auto original_xref = *source_iterator;
        auto new_xref = *dest_iterator;

        assert(new_xref->GetType() == original_xref->GetType() && "Cloning error");
        if (new_xref->GetType() != original_xref->GetType()) {
            LOG_ERROR_AND_THROW(ParseException, "Error in cloning xref");
        }

        if (original_xref->GetType() != XrefBase::Type::Table) {
            continue;
        }

        auto source_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(original_xref);
        auto dest_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(new_xref);

        if (!source_table->HasHybridStream()) {
            continue;
        }

        auto source_hybrid_stream = source_table->GetHybridStream();
        auto source_hybrid_stream_object = source_hybrid_stream->GetStreamObject();
        auto source_hybrid_stream_object_number = source_hybrid_stream_object->GetObjectNumber();
        auto source_hybrid_stream_generation_number = source_hybrid_stream_object->GetGenerationNumber();

        auto destination_hybrid_entry = destination_chain->GetXrefEntry(source_hybrid_stream_object_number, source_hybrid_stream_generation_number);
        if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(destination_hybrid_entry)) {
            LOG_ERROR_AND_THROW(ParseException, "Destination xref is not in use");
        }

        auto destination_hybrid_used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(destination_hybrid_entry);
        auto destination_hybrid_object = destination_hybrid_used_entry->GetReference();
        if (!ConvertUtils<ObjectPtr>::IsType<StreamObjectPtr>(destination_hybrid_object)) {
            LOG_ERROR_AND_THROW(ParseException, "Cloned hybrid xref is not a stream");
        }

        auto cloned_hybrid_xref = CloneXref(destination, source_hybrid_stream);
        auto cloned_hybrid_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(cloned_hybrid_xref);

        auto destination_hybrid_stream = ConvertUtils<ObjectPtr>::ConvertTo<StreamObjectPtr>(destination_hybrid_object);
        cloned_hybrid_stream->SetStreamObject(destination_hybrid_stream);

        dest_table->SetHybridStream(cloned_hybrid_stream);
    }
}

void FileWriter::FixStreamReferences(XrefChainPtr source, XrefChainPtr destination) {

    auto source_iterator = source->begin();
    auto dest_iterator = destination->begin();

    // Following for loop would crash if this is not true
    assert(source->GetSize() == destination->GetSize() && "Error in xref cloning");

    if (source->GetSize() != destination->GetSize()) {
        LOG_ERROR_AND_THROW(ParseException, "Cloned xref chain has {} xrefs, but the source has {}", destination->GetSize(), source->GetSize());
    }

    for (; dest_iterator != destination->end(); ++dest_iterator, ++source_iterator) {
        auto original_xref = *source_iterator;
        auto new_xref = *dest_iterator;

        assert(new_xref->GetType() == original_xref->GetType() && "Cloning error");
        if (new_xref->GetType() != original_xref->GetType()) {
            LOG_ERROR_AND_THROW(ParseException, "Error in cloning xref");
        }

        bool is_original_stream = ConvertUtils<XrefBasePtr>::IsType<XrefStreamPtr>(original_xref);
        bool is_new_stream = ConvertUtils<XrefBasePtr>::IsType<XrefStreamPtr>(new_xref);

        // Xref streams content needs to be recalculated
        if (!is_original_stream || !is_new_stream) {
            continue;
        }

        auto source_xref_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(original_xref);
        auto dest_xref_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(new_xref);

        auto stream_obj = source_xref_stream->GetStreamObject();
        auto stream_object_number = stream_obj->GetObjectNumber();
        auto stream_generation_number = stream_obj->GetGenerationNumber();

        assert(destination->Contains(stream_object_number, stream_generation_number)
            && "Xref stream reference was not found in cloned xref");

        // Get cloned stream based on same object and generation number from cloned xref
        auto new_stream_entry = destination->GetXrefEntry(stream_object_number, stream_generation_number);
        auto new_stream_used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(new_stream_entry);
        auto new_stream_obj = new_stream_used_entry->GetReference();
        auto new_stream = ObjectUtils::ConvertTo<StreamObjectPtr>(new_stream_obj);

        // Fix stream object reference
        dest_xref_stream->SetStreamObject(new_stream);
    }
}

void FileWriter::SetEncryptionData(FilePtr source, FilePtr destination) {

    bool source_encryption_dirty = source->IsEncryptionDirty();

    if (source_encryption_dirty) {
        destination->SetEncryptionDirty();
    }

    // Terminate for unencrypted files
    if (!source->IsEncrypted()) {
        return;
    }

    auto source_encryption_dictionary = source->GetEncryptionDictionary();

    ObjectPtr destination_encryption_object;
    if (source_encryption_dictionary->IsIndirect()) {
        auto source_object_number = source_encryption_dictionary->GetRootObjectNumber();
        auto source_generation_number = source_encryption_dictionary->GetRootGenerationNumber();

        destination_encryption_object = destination->GetIndirectObject(source_object_number, source_generation_number);
    }
    else {
        auto chain = destination->GetXrefChain();
        auto chain_iterator = chain->Begin();
        auto chain_value = chain_iterator->Value();
        auto trailer_dictionary = chain_value->GetTrailerDictionary();

        if (!trailer_dictionary->Contains(constant::Name::Encrypt)) {
            LOG_ERROR_AND_THROW(ParseException, "Destination trailer dictionary does not contain encryption entry");
        }

        // TODO Compare the source and destination dictionaries?

        destination_encryption_object = trailer_dictionary->FindAs<DictionaryObjectPtr>(constant::Name::Encrypt);
    }

    if (!ObjectUtils::IsType<DictionaryObjectPtr>(destination_encryption_object)) {
        LOG_ERROR_AND_THROW(ParseException, "Destination encryption object is not a dictionary");
    }

    auto dictionary_obj = ObjectUtils::ConvertTo<DictionaryObjectPtr>(destination_encryption_object);

    // We are calling SetEncryptionDictionaryInternal to not override dirty flag on the encryption.
    // In case the file was already encrypted before our changes, the IsEncryptionDirty should not be set.
    destination->SetEncryptionDictionaryInternal(dictionary_obj);

    // Copy the encryption key from the source file
    // If the source encryption key is set, the user does have the password
    // Possessing the password to the original file means that the user is authorized to save the file
    // Although it seems to be safe I am not going to expose the functionality on the DLL border
    //
    // Cloning usually decrypts something in the source, which derives its key, but a
    // document opened with the default empty password does not have to be decrypted at all.
    source->EnsureEncryptionKey();

    auto source_encryption_key = source->GetEncryptionKey();
    auto source_access_type = source->GetEncryptionAccess();
    auto source_recipient_permissions = source->GetRecipientPermissions();
    destination->SetRecipientPermissions(source_recipient_permissions);
    destination->SetEncryptionKey(source_encryption_key, source_access_type);

    // Encryption dictionary needs to be exempted from the encryption explicitly
    destination_encryption_object->SetEncryptionExempted();
}

void FileWriter::SetIncrementalEncryptionData(FilePtr source, FilePtr destination) {

    // Terminate for unencrypted files
    if (!source->IsEncrypted()) {
        return;
    }

    // The destination holds only the new section, which does not contain the
    // encryption dictionary, as it is never rewritten. The dictionary of the
    // source describes the encryption of the whole file, the update included.
    auto source_encryption_dictionary = source->GetEncryptionDictionary();

    // Not SetEncryptionDictionary, which would mark the encryption as changed
    destination->SetEncryptionDictionaryInternal(source_encryption_dictionary);

    // A document opened with the default empty password derives its key only
    // when it decrypts something for the first time:
    //
    //   open -> change an object -> save before anything was decrypted
    //   -> the source has no key yet
    //   -> the destination would derive its own, from a chain that holds only the new section
    //
    // The key is derived in the source, from the trailer the original bytes were encrypted with.
    source->EnsureEncryptionKey();

    // Possessing the key of the source means that the user is authorized to save the file.
    // The access and the permissions of a recipient describe what unlocked the source,
    // the same as in a full save.
    auto source_encryption_key = source->GetEncryptionKey();
    auto source_access_type = source->GetEncryptionAccess();
    auto source_recipient_permissions = source->GetRecipientPermissions();
    destination->SetRecipientPermissions(source_recipient_permissions);
    destination->SetEncryptionKey(source_encryption_key, source_access_type);
}

void FileWriter::RecalculateXrefPrevOffset(XrefBasePtr source, XrefBasePtr prev) {

    // Disabled by control flag
    if (!m_recalculate_offset) {
        return;
    }

    auto prev_xref_offset = prev->GetOffset();

    // Offset should be set and positive
    assert(prev_xref_offset >= 0 && "Invalid xref offset");

    auto trailer_dictionary = source->GetTrailerDictionary();
    if (!trailer_dictionary->Contains(constant::Name::Prev)) {
        IntegerObjectPtr xref_offset = make_deferred<IntegerObject>(prev_xref_offset);
        trailer_dictionary->Insert(constant::Name::Prev, xref_offset);
    }

    // Fix prev entry for all following trailers
    auto prev_entry = trailer_dictionary->FindAs<IntegerObjectPtr>(constant::Name::Prev);
    prev_entry->SetValue(prev_xref_offset);
}

void FileWriter::RecalculateXrefHybridOffset(XrefTablePtr source) {

    // Disabled by control flag
    if (!m_recalculate_offset) {
        return;
    }

    // Nothing to update
    if (!source->HasHybridStream()) {
        return;
    }

    auto xref_stm = source->GetHybridStream();
    auto xref_stm_offset = xref_stm->GetOffset();

    // Offset should be set and positive
    assert(xref_stm_offset >= 0 && "Invalid xref offset");

    auto trailer_dictionary = source->GetTrailerDictionary();
    if (!trailer_dictionary->Contains(constant::Name::XRefStm)) {
        IntegerObjectPtr xref_offset = make_deferred<IntegerObject>(xref_stm_offset);
        trailer_dictionary->Insert(constant::Name::Prev, xref_offset);
    }

    // Fix prev entry for all following trailers
    auto xref_stm_entry = trailer_dictionary->FindAs<IntegerObjectPtr>(constant::Name::XRefStm);
    xref_stm_entry->SetValue(xref_stm_offset);
}

void FileWriter::RecalculateXrefStreamWidth(XrefStreamPtr source) {

    // Disabled by the control flag
    if (!m_recalculate_xref_stream_width) {
        return;
    }

    types::big_uint field1_max = 0;
    types::big_uint field2_max = 0;
    types::big_uint field3_max = 0;

    auto sorted_entries = source->Entries();
    for (auto entry : sorted_entries) {
        if (entry->GetUsage() == XrefEntryBase::Usage::Free) {
            auto free_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefFreeEntryPtr>(entry);

            field1_max = std::max<decltype(field1_max)>(field1_max, 1);
            field2_max = std::max<decltype(field2_max)>(field2_max, free_entry->GetNextFreeObjectNumber());
            field3_max = std::max<decltype(field3_max)>(field3_max, free_entry->GetGenerationNumber());
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Used) {
            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);

            field1_max = std::max<decltype(field1_max)>(field1_max, 1);
            field2_max = std::max<decltype(field2_max)>(field2_max, used_entry->GetOffset());
            field3_max = std::max<decltype(field3_max)>(field3_max, used_entry->GetGenerationNumber());
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Compressed) {
            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);

            field1_max = std::max<decltype(field1_max)>(field1_max, 1);
            field2_max = std::max<decltype(field2_max)>(field2_max, compressed_entry->GetObjectStreamNumber());
            field3_max = std::max<decltype(field3_max)>(field3_max, compressed_entry->GetIndex());
            continue;
        }

        assert(false && "Incorrect entry type");
    }

    types::big_uint field1_msb = MostSignificantBit(field1_max);
    types::big_uint field2_msb = MostSignificantBit(field2_max);
    types::big_uint field3_msb = MostSignificantBit(field3_max);

    types::big_uint field1_size = (field1_msb % 8 == 0) ? (field1_msb / 8) : ((field1_msb / 8) + 1);
    types::big_uint field2_size = (field2_msb % 8 == 0) ? (field2_msb / 8) : ((field2_msb / 8) + 1);
    types::big_uint field3_size = (field3_msb % 8 == 0) ? (field3_msb / 8) : ((field3_msb / 8) + 1);

    IntegerObjectPtr field1 = make_deferred<IntegerObject>(field1_size);
    IntegerObjectPtr field2 = make_deferred<IntegerObject>(field2_size);
    IntegerObjectPtr field3 = make_deferred<IntegerObject>(field3_size);

    ArrayObjectPtr<IntegerObjectPtr> new_width;
    new_width->Append(field1);
    new_width->Append(field2);
    new_width->Append(field3);

    auto stream_obj = source->GetStreamObject();
    auto stream_header = stream_obj->GetHeader();
    if (stream_header->Contains(constant::Name::W)) {
        bool removed = stream_header->Remove(constant::Name::W);
        assert(removed); UNUSED(removed);
    }

    // Insert new width array
    stream_header->Insert(constant::Name::W, new_width);
}

void FileWriter::RecalculateXrefSize(XrefChainPtr chain, XrefBasePtr source) {

    // Disabled by the control flag
    if (!m_recalculate_xref_size) {
        return;
    }

    // Special case for hybrid-reference streams
    // 7.5.8.4 Compatibility with Applications That Do Not Support Compressed Reference Streams
    // The Size entry of the trailer shall be large enough to include all objects,
    // including those defined in the cross-reference stream referenced by the XRefStm entry.

    // Recalculate hybrid xref size as well
    types::size_type new_size = source->GetSize();
    if (ConvertUtils<XrefBasePtr>::IsType<XrefTablePtr>(source)) {
        auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(source);

        if (xref_table->HasHybridStream()) {
            auto hybrid_stream = xref_table->GetHybridStream();
            auto prev_xref = FindPreviousXref(chain, source);

            // This is ambiguous "large enough to include all objects"
            auto new_hybrid_size = prev_xref->GetSize();

            auto hybrid_stream_trailer = hybrid_stream->GetTrailerDictionary();
            if (!hybrid_stream_trailer->Contains(constant::Name::Size)) {
                IntegerObjectPtr new_hybrid_size_obj = make_deferred<IntegerObject>(new_hybrid_size);
                hybrid_stream_trailer->Insert(constant::Name::Size, new_hybrid_size_obj);
            }

            auto hybrid_size = hybrid_stream_trailer->FindAs<IntegerObjectPtr>(constant::Name::Size);
            hybrid_size->SetValue(new_hybrid_size);

            // I do not understand why this works, but all sample documents have this condition
            // Not a word is mentioned in the PDF specification and none of the other open-source
            // frameworks support writing hybrid xref sections.
            new_size += new_hybrid_size;
        }
    }

    auto trailer_dictionary = source->GetTrailerDictionary();
    if (!trailer_dictionary->Contains(constant::Name::Size)) {
        IntegerObjectPtr xref_size_obj = make_deferred<IntegerObject>(new_size);
        trailer_dictionary->Insert(constant::Name::Size, xref_size_obj);
    }

    auto size = trailer_dictionary->FindAs<IntegerObjectPtr>(constant::Name::Size);
    size->SetValue(new_size);
}

void FileWriter::RecalculateIncrementalXrefSize(XrefChainPtr source_chain, XrefBasePtr incremental_xref) {

    // Disabled by the control flag
    if (!m_recalculate_xref_size) {
        return;
    }

    // 7.5.5 File Trailer: "The total number of entries in the file's cross-reference table,
    // as defined by the combination of the original section and all update sections.
    // Equivalently, this value shall be 1 greater than the highest object number defined in the file."

    // New objects are allocated into the first section of the source chain, which is never
    // a virtual table, so the chain covers every object number
    types::big_uint new_size = 0;
    for (auto it = source_chain->begin(); it != source_chain->end(); ++it) {
        auto xref = *it;

        // Virtual tables are not stored in the file, they do not define any object
        if (xref->GetType() == XrefBase::Type::Virtual) {
            continue;
        }

        for (auto& [obj_num, entry] : xref) {
            new_size = std::max<types::big_uint>(new_size, obj_num + 1);
        }

        // The previous trailer may cover objects, that are not listed in our entries,
        // such as the hybrid cross-reference stream. Never go below its size.
        auto trailer_dictionary = xref->GetTrailerDictionary();

        OutputContainableObjectPtr previous_size_object;
        bool has_previous_size = trailer_dictionary->TryFind(constant::Name::Size, previous_size_object);
        if (!has_previous_size) {
            continue;
        }

        // A malformed /Size of the source is skipped, the entries still cover the objects
        bool is_integer = ObjectUtils::IsType<IntegerObjectPtr>(*previous_size_object);
        if (!is_integer) {
            auto previous_size_text = previous_size_object->ToString();
            spdlog::warn("Skipping the trailer /Size, which is not an integer: {}", previous_size_text);
            continue;
        }

        auto previous_size = ObjectUtils::ConvertTo<IntegerObjectPtr>(*previous_size_object);
        auto previous_size_value = previous_size->GetIntegerValue();
        if (previous_size_value < 0) {
            spdlog::warn("Skipping the negative trailer /Size: {}", previous_size_value);
            continue;
        }

        auto previous_size_converted = ValueConvertUtils::SafeConvert<types::big_uint>(previous_size_value);
        new_size = std::max<types::big_uint>(new_size, previous_size_converted);
    }

    IntegerObjectPtr new_size_obj = make_deferred<IntegerObject>(new_size);

    auto trailer_dictionary = incremental_xref->GetTrailerDictionary();
    trailer_dictionary->Insert(constant::Name::Size, new_size_obj, true);
}

void FileWriter::RecalculateStreamLength(StreamObjectPtr obj) {

    // Disabled by the control flag
    if (!m_recalculate_stream_size) {
        return;
    }

    auto stream_data = obj->GetBodySerialized();
    auto stream_header = obj->GetHeader();

    // Replace /Length with a direct integer holding the size of the encoded body.
    // The existing value is not read, an indirect /Length becomes direct as well.
    //
    // An indirect /Length cannot be read in an incremental update:
    //   clone the changed stream -> /Length 4 0 R keeps only the object number
    //   -> the clone resolves 4 0 R through the destination
    //   -> the destination holds only the new section, object 4 is missing -> null
    // And object 4 stays in the original bytes, holding the length of the original body.
    //
    // Stamp /Length without dirtying: it is derived from the bytes being written,
    // and is not a change of the stream.
    //
    // TODO(2.4.0): encode the body once and derive /Length from that buffer at write time.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/460
    IntegerObjectPtr new_length = make_deferred<IntegerObject>(stream_data->size());
    stream_header->ReplaceSerializationEntry(constant::Name::Length, new_length);
}

void FileWriter::RecalculateStreamsLength(XrefBasePtr source) {

    // Disabled by the control flag
    if (!m_recalculate_stream_size) {
        return;
    }

    // Iteration may be unordered, but I don't really care
    for (auto& [obj_num, entry] : source) {
        if (entry->GetUsage() == XrefEntryBase::Usage::Free) {
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Used) {
            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);
            auto new_obj = used_entry->GetReference();

            if (ObjectUtils::IsType<StreamObjectPtr>(new_obj)) {
                auto stream_obj = ObjectUtils::ConvertTo<StreamObjectPtr>(new_obj);
                RecalculateStreamLength(stream_obj);
            }

            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Compressed) {
            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);
            auto new_obj = compressed_entry->GetReference();

            // 7.5.7 The following objects shall not be stored in an object stream: Stream objects

            if (ObjectUtils::IsType<StreamObjectPtr>(new_obj)) {
                LOG_ERROR_AND_THROW(ParseException, "Stream object should not be inside object stream");
            }

            continue;
        }

        assert(false && "Uncrecognized entry type");
    }
}

XrefBasePtr FileWriter::FindPreviousXref(XrefChainPtr chain, XrefBasePtr source) {

    bool first_xref = true;
    auto prev_xref_iterator = chain->begin();
    for (auto it = chain->begin(); it != chain->end(); ++it) {
        auto current_xref = *it;

        if (Identity(current_xref, source)) {
            if (first_xref) {
                LOG_ERROR_AND_THROW(InvalidParameterException, "First xref does not have a previous entry");
            }

            return *prev_xref_iterator;
        }

        if (!first_xref) {

            // Keep track of the previous entry
            prev_xref_iterator++;
        }

        first_xref = false;
    }

    LOG_ERROR_AND_THROW(InvalidParameterException, "Could not find previous xref");
}

HeaderPtr FileWriter::CloneHeader(FilePtr source, FilePtr destination) {

    auto source_header = source->GetHeader();
    auto source_header_version = source_header->GetVersion();

    auto destination_header = make_deferred<Header>();
    destination_header->SetVersion(source_header_version);
    destination->SetHeader(destination_header);

    return destination_header;
}

XrefChainPtr FileWriter::CloneXrefChain(FilePtr source, FilePtr destination) {

    auto source_chain = source->GetXrefChain();
    auto dest_chain = destination->GetXrefChain();

    for (auto it = source_chain->begin(); it != source_chain->end(); ++it) {
        auto original_xref = *it;

        // Deep clone of original xref
        auto new_xref = CloneXref(destination, original_xref);

        // Insert cloned table to destination xref chain
        // NOTE: This is required, so that indirect references are accessible
        dest_chain->Append(new_xref);
    }

    // Stream object references needs to be fixed separately
    CloneHybridStreams(source, destination);

    // Stream object references needs to be fixed separately
    FixStreamReferences(source_chain, dest_chain);

    // Update encryption dictionary info in the new file
    SetEncryptionData(source, destination);

    // All xref entries are stored in reversed order than it is written to file
    dest_chain->Reverse();

    return dest_chain;
}

XrefBasePtr FileWriter::CloneXref(FilePtr destination, XrefBasePtr source) {

    // Create cloned xref table
    // Xref base has no default constructor, therefore it is initialized with table
    XrefBasePtr result = XrefTablePtr();

    if (source->GetType() == XrefBase::Type::Stream) {

        // We are reusing the original stream object

        XrefStreamPtr new_stream;

        // 21.9.2021
        // Reusing the original stream object causes issues in the original file.
        // After save the original stream object has invalid handle to the file property.
        // We are going to skip this step and fix the stream object association in the FixStreamReferences.
        //new_stream->SetStreamObject(source_stream_obj);

        result = new_stream;
    }

    if (source->GetType() == XrefBase::Type::Virtual) {
        result = XrefVirtualTablePtr();
    }

    auto table_size = source->GetSize();
    auto table_items = source->Entries();

    for (decltype(table_size) i = 0; i < table_size; ++i) {
        auto entry = table_items[i];

        auto new_obj_number = entry->GetObjectNumber();
        auto new_gen_number = entry->GetGenerationNumber();

        if (entry->GetUsage() == XrefEntryBase::Usage::Free) {
            XrefFreeEntryPtr new_entry = make_deferred<XrefFreeEntry>(
                new_obj_number,
                new_gen_number);

            new_entry->SetFile(destination);
            result->Add(new_entry);
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Used) {
            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);
            auto original_obj = used_entry->GetReference();

            // Deep clone existing object
            auto new_obj = ObjectUtils::Clone<ObjectPtr>(original_obj);

            // Set the destination file on the new object
            new_obj->SetFile(destination);

            // Create new entry in our cloned table
            XrefUsedEntryPtr new_entry = make_deferred<XrefUsedEntry>(
                new_obj_number,
                new_gen_number,
                used_entry->GetOffset());

            new_entry->SetFile(destination);
            new_entry->SetReference(new_obj);
            new_entry->SetInitialized();
            result->Add(new_entry);
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Compressed) {
            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);
            auto original_obj = compressed_entry->GetReference();

            // Deep clone existing object
            auto new_obj = ObjectUtils::Clone<ObjectPtr>(original_obj);

            // Set the destination file on the new object
            new_obj->SetFile(destination);

            auto new_obj_stream_number = compressed_entry->GetObjectStreamNumber();
            auto new_index = compressed_entry->GetIndex();

            // Create new entry in our cloned table
            XrefCompressedEntryPtr new_entry = make_deferred<XrefCompressedEntry>(
                new_obj_number,
                new_gen_number,
                new_obj_stream_number,
                new_index);

            new_entry->SetFile(destination);
            new_entry->SetReference(new_obj);
            new_entry->SetInitialized();
            result->Add(new_entry);
            continue;
        }

        assert(false && "Uncrecognized entry type");
    }

    // Set trailer dictionary
    // This is redundant for Xref streams, that are cloned as objects
    if (source->GetType() == XrefBase::Type::Table) {
        auto new_trailer = CloneTrailerDictionary(destination, source);
        result->SetTrailerDictionary(new_trailer);

        result->SetOffset(source->GetOffset());

        // A clone has no change of its own, the same as a cloned object,
        // see Object::CloneBaseProperties
        //
        // See also: https://github.com/vanillapdf/vanillapdf/issues/840
        result->SetDirty(false);

        result->SetFile(destination);
    }

    if (source->GetType() == XrefBase::Type::Virtual) {
        result->SetFile(destination);
    }

    // TODO mayble also recalculate?
    result->SetLastXrefOffset(source->GetLastXrefOffset());
    result->SetInitialized();
    return result;
}

void FileWriter::WriteXrefObjects(IOutputStreamPtr output, XrefBasePtr source) {
    auto table_size = source->GetSize();
    auto table_items = source->Entries();

    for (decltype(table_size) i = 0; i < table_size; ++i) {
        auto entry = table_items[i];

        if (source->GetType() == XrefBase::Type::Table) {
            auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(source);

            if (xref_table->HasHybridStream()) {
                auto hybrid_stream = xref_table->GetHybridStream();
                auto hybrid_stream_object = hybrid_stream->GetStreamObject();

                // Skip xref stream object in this serialization
                // Xref stream object itself must be written after all objects have
                // been serialized, so that it's contents can be recalculated
                // with correct offsets to each object
                if (hybrid_stream_object->GetObjectNumber() == entry->GetObjectNumber()
                    && hybrid_stream_object->GetGenerationNumber() == entry->GetGenerationNumber()) {
                    continue;
                }
            }
        }

        if (source->GetType() == XrefBase::Type::Stream) {
            auto xref_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(source);
            auto stream_obj = xref_stream->GetStreamObject();

            // Skip xref stream object in this serialization
            // Xref stream object itself must be written after all objects have
            // been serialized, so that it's contents can be recalculated
            // with correct offsets to each object
            if (stream_obj->GetObjectNumber() == entry->GetObjectNumber()
                && stream_obj->GetGenerationNumber() == entry->GetGenerationNumber()) {
                continue;
            }
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Free) {
            continue;
        }

        // An object of an object stream is written inside its object stream
        // (RecalculateObjectStreamContent), where its entry points. Written
        // here, it would be a second copy that no entry points to.
        //
        // See also: https://github.com/vanillapdf/vanillapdf/issues/828
        if (entry->GetUsage() == XrefEntryBase::Usage::Compressed) {
            continue;
        }

        auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(entry);

        // Some used entries can be released, but they were not compacted
        if (!used_entry->HasReference()) {
            continue;
        }

        WriteEntry(output, used_entry);
        continue;
    }
}

DictionaryObjectPtr FileWriter::CloneTrailerDictionary(FilePtr source, XrefBasePtr xref) {

    // Construct new trailer for latest xref table
    DictionaryObjectPtr new_trailer;

    // Set size of new entries
    IntegerObjectPtr new_size = make_deferred<IntegerObject>(xref->GetSize());
    new_trailer->Insert(constant::Name::Size, new_size);

    auto source_trailer = xref->GetTrailerDictionary();

    // Set document ID
    if (source_trailer->Contains(constant::Name::ID)) {
        ContainableObjectPtr id = source_trailer->Find(constant::Name::ID);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(id);

        // The document ID cannot be encrypted as it is used for calculating the keys
        cloned->SetEncryptionExempted();

        new_trailer->Insert(constant::Name::ID, cloned);
    }

    // Set document Info
    if (source_trailer->Contains(constant::Name::Info)) {
        ContainableObjectPtr info = source_trailer->Find(constant::Name::Info);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(info);
        new_trailer->Insert(constant::Name::Info, cloned);
    }

    // Set document Root
    if (source_trailer->Contains(constant::Name::Root)) {
        ContainableObjectPtr root = source_trailer->Find(constant::Name::Root);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(root);
        new_trailer->Insert(constant::Name::Root, cloned);
    }

    // Set reference to hybrid stream
    if (source_trailer->Contains(constant::Name::XRefStm)) {
        ContainableObjectPtr xref_stm = source_trailer->Find(constant::Name::XRefStm);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(xref_stm);
        new_trailer->Insert(constant::Name::XRefStm, cloned);
    }

    // Set reference to previous xref entry
    if (source_trailer->Contains(constant::Name::Prev)) {
        ContainableObjectPtr prev = source_trailer->Find(constant::Name::Prev);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(prev);
        new_trailer->Insert(constant::Name::Prev, cloned);
    }

    // Xref stream properties

    // Set the type of object - usually XRef
    if (source_trailer->Contains(constant::Name::Type)) {
        ContainableObjectPtr type = source_trailer->Find(constant::Name::Type);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(type);
        new_trailer->Insert(constant::Name::Type, cloned);
    }

    // Set index of objects contained within
    if (source_trailer->Contains(constant::Name::Index)) {
        ContainableObjectPtr index = source_trailer->Find(constant::Name::Index);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(index);
        new_trailer->Insert(constant::Name::Index, cloned);
    }

    // Set byte width of the fields within compressed stream
    if (source_trailer->Contains(constant::Name::W)) {
        ContainableObjectPtr width = source_trailer->Find(constant::Name::W);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(width);
        new_trailer->Insert(constant::Name::W, cloned);
    }

    // Set stream length
    if (source_trailer->Contains(constant::Name::Length)) {
        ContainableObjectPtr length = source_trailer->Find(constant::Name::Length);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(length);
        new_trailer->Insert(constant::Name::Length, cloned);
    }

    // Set compression filter
    if (source_trailer->Contains(constant::Name::Filter)) {
        ContainableObjectPtr filter = source_trailer->Find(constant::Name::Filter);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(filter);
        new_trailer->Insert(constant::Name::Filter, cloned);
    }

    // Set compression parameters
    if (source_trailer->Contains(constant::Name::DecodeParms)) {
        ContainableObjectPtr parms = source_trailer->Find(constant::Name::DecodeParms);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(parms);
        new_trailer->Insert(constant::Name::DecodeParms, cloned);
    }

    // Set encryption dictionary
    if (source_trailer->Contains(constant::Name::Encrypt)) {
        ContainableObjectPtr encryption_dictionary = source_trailer->Find(constant::Name::Encrypt);
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(encryption_dictionary);
        new_trailer->Insert(constant::Name::Encrypt, cloned);
    }

    // Set encryption exemption
    if (source_trailer->IsEncryptionExempted()) {
        new_trailer->SetEncryptionExempted();
    }

    new_trailer->SetFile(source);
    return new_trailer;
}

bool FileWriter::TryFindIncrementalDocumentKey(XrefChainPtr source_chain, const NameObject& name, OutputContainableObjectPtr& result) {

    // An update trailer does not have to repeat the document keys of an older one:
    //
    //   newest trailer: /Size 20 /Prev 900            (no /ID, no /Root)
    //   older trailer:  /Size 18 /ID [<A> <B>] /Root 1 0 R
    //
    // The newest trailer that has the key describes the document.
    auto end = source_chain->End();
    for (auto it = source_chain->Begin(); *it != *end; ++(*it)) {
        auto xref = it->Value();
        auto trailer = xref->GetTrailerDictionary();

        bool found = trailer->TryFind(name, result);
        if (found) {
            return true;
        }
    }

    return false;
}

DictionaryObjectPtr FileWriter::CreateIncrementalTrailerDictionary(FilePtr destination, XrefChainPtr source_chain) {

    // The new section is always a cross-reference table. Only the document level
    // keys are carried over: the stream keys of a cross-reference stream describe
    // that stream, and /XRefStm belongs to the hybrid section it was written for.
    DictionaryObjectPtr new_trailer;

    auto source_xref = source_chain->Begin()->Value();

    // Recalculated over the whole file, once the section is complete
    auto source_size = source_xref->GetSize();
    IntegerObjectPtr new_size = make_deferred<IntegerObject>(source_size);
    new_trailer->Insert(constant::Name::Size, new_size);

    // The update refers to the newest section of the source (7.5.6)
    auto source_offset = source_xref->GetOffset();
    IntegerObjectPtr new_prev = make_deferred<IntegerObject>(source_offset);
    new_trailer->Insert(constant::Name::Prev, new_prev);

    // Set document ID
    OutputPointer<MixedArrayObjectPtr> new_id;
    bool has_new_id = TryCreateIncrementalDocumentId(source_chain, new_id);
    if (has_new_id) {
        new_trailer->Insert(constant::Name::ID, *new_id);
    }

    // Set document Info
    OutputContainableObjectPtr info;
    bool has_info = TryFindIncrementalDocumentKey(source_chain, constant::Name::Info, info);
    if (has_info) {
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(*info);
        new_trailer->Insert(constant::Name::Info, cloned);
    }

    // Set document Root
    OutputContainableObjectPtr root;
    bool has_root = TryFindIncrementalDocumentKey(source_chain, constant::Name::Root, root);
    if (has_root) {
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(*root);
        new_trailer->Insert(constant::Name::Root, cloned);
    }

    // Set encryption dictionary
    OutputContainableObjectPtr encryption_dictionary;
    bool has_encryption_dictionary = TryFindIncrementalDocumentKey(source_chain, constant::Name::Encrypt, encryption_dictionary);
    if (has_encryption_dictionary) {
        ContainableObjectPtr cloned = ObjectUtils::Clone<ContainableObjectPtr>(*encryption_dictionary);
        new_trailer->Insert(constant::Name::Encrypt, cloned);
    }

    // Set encryption exemption
    auto source_trailer = source_xref->GetTrailerDictionary();
    if (source_trailer->IsEncryptionExempted()) {
        new_trailer->SetEncryptionExempted();
    }

    new_trailer->SetFile(destination);
    return new_trailer;
}

bool FileWriter::TryCreateIncrementalDocumentId(XrefChainPtr source_chain, OutputPointer<MixedArrayObjectPtr>& result) {

    // The first element identifies the document and stays, the second one
    // changes with every update (14.4)
    MixedArrayObjectPtr new_id;

    // Keep the first element of the source, if it has one
    bool has_source_id = false;
    OutputContainableObjectPtr source_id;
    bool found_source_id = TryFindIncrementalDocumentKey(source_chain, constant::Name::ID, source_id);
    if (found_source_id) {
        bool is_array = ObjectUtils::IsType<MixedArrayObjectPtr>(*source_id);
        if (is_array) {
            auto source_id_array = ObjectUtils::ConvertTo<MixedArrayObjectPtr>(*source_id);
            auto source_id_size = source_id_array->GetSize();
            if (source_id_size > 0) {
                auto source_permanent_id = source_id_array->GetValue(0);
                auto permanent_id = ObjectUtils::Clone<ContainableObjectPtr>(source_permanent_id);
                new_id->Append(permanent_id);
                has_source_id = true;
            }
        }
    }

    // The keys of an encrypted file are computed from the first element, which
    // the original bytes do not have, so the update cannot add one
    OutputContainableObjectPtr encryption_dictionary;
    bool is_encrypted = TryFindIncrementalDocumentKey(source_chain, constant::Name::Encrypt, encryption_dictionary);
    if (!has_source_id && is_encrypted) {
        return false;
    }

    // The document ID only has to be unique, it is not a secret (14.4)
    auto changing_id_value = MiscUtils::GenerateUniqueData(16);

    // A document without an ID gets a new one, PDF 2.0 requires it. Both
    // elements are the same then, as in a newly created document.
    if (!has_source_id) {
        auto permanent_id = HexadecimalStringObject::CreateFromDecoded(changing_id_value);
        new_id->Append(permanent_id);
    }

    auto changing_id = HexadecimalStringObject::CreateFromDecoded(changing_id_value);
    new_id->Append(changing_id);

    // The document ID cannot be encrypted as it is used for calculating the keys
    new_id->SetEncryptionExempted();

    result = new_id;
    return true;
}

bool FileWriter::AddDirtyIncrementalEntries(
    XrefChainPtr source_chain,
    XrefBasePtr source_xref,
    FilePtr destination,
    XrefTablePtr new_table) {

    bool new_entries = false;

    auto table_size = source_xref->GetSize();
    auto table_items = source_xref->Entries();
    for (decltype(table_size) i = 0; i < table_size; ++i) {
        auto entry = table_items[i];

        if (!entry->IsDirty()) {
            continue;
        }

        // Only the current revision of an object can be written into the update.
        //
        // A file that was updated before has one section per revision, and the
        // same object number can be listed in several of them:
        //
        //   newest section: 12 0 -> offset 5000 (current revision)
        //   older section:  12 0 -> offset 800  (previous revision)
        //
        // The entry of the newest section that lists the number describes the
        // object (7.5.6). The older entry can still be loaded, for example by
        // iterating the older section through the C API, and it gets its own
        // object. A change of that object makes the older entry dirty:
        //
        //   iterate the older section -> load 12 0 (previous revision) -> change it
        //   -> writing the older entry would make the previous revision current
        //
        // The chain tells which entry is current. Any other entry is a previous
        // revision and is skipped, and the caller is told that its change is not saved.
        bool is_current_entry = source_chain->IsCurrentEntry(entry);
        if (!is_current_entry) {
            auto previous_object_number = entry->GetObjectNumber();
            auto previous_generation_number = entry->GetGenerationNumber();
            spdlog::warn("Object {} {} was changed in a previous revision, the change is not written into the incremental update",
                previous_object_number,
                previous_generation_number);

            continue;
        }

        // At least one dirty entry was found
        // meaning that a new xref section will
        // be created
        new_entries = true;

        auto new_obj_number = entry->GetObjectNumber();
        auto new_gen_number = entry->GetGenerationNumber();

        if (entry->GetUsage() == XrefEntryBase::Usage::Used) {
            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);

            // Entry was released
            if (!used_entry->HasReference()) {
                continue;
            }

            // Deep clone existing object, so the source document keeps its own
            auto source_obj = used_entry->GetReference();
            auto obj = ObjectUtils::Clone<ObjectPtr>(source_obj);

            // Set the destination file on the new object
            obj->SetFile(destination);

            // The body of a changed stream is encoded again with its filters
            bool is_stream = ObjectUtils::IsType<StreamObjectPtr>(obj);
            if (is_stream) {
                auto source_stream = ObjectUtils::ConvertTo<StreamObjectPtr>(source_obj);
                auto new_stream = ObjectUtils::ConvertTo<StreamObjectPtr>(obj);
                CopyIncrementalStreamFilters(source_stream, new_stream, destination);
            }

            auto new_offset = used_entry->GetOffset();

            XrefUsedEntryPtr new_entry = make_deferred<XrefUsedEntry>(
                new_obj_number,
                new_gen_number,
                new_offset);

            new_entry->SetFile(destination);
            new_entry->SetReference(obj);
            new_entry->SetInitialized();
            new_table->Add(new_entry);
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Compressed) {
            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);

            // Deep clone existing object, so the source document keeps its own
            auto source_obj = compressed_entry->GetReference();
            auto obj = ObjectUtils::Clone<ObjectPtr>(source_obj);

            // Set the destination file on the new object
            obj->SetFile(destination);

            // The parser exempts objects in an object stream from the encryption,
            // because the stream is encrypted as a whole. As a regular object it
            // is encrypted on its own. Exemptions of its children are kept.
            obj->SetEncryptionExempted(false);

            // The new section is a table, which cannot refer into an object stream,
            // and the object stream itself is never rewritten. The object is written
            // as a regular object instead, its offset is set when it is written.
            XrefUsedEntryPtr new_entry = make_deferred<XrefUsedEntry>(
                new_obj_number,
                new_gen_number,
                0);

            new_entry->SetFile(destination);
            new_entry->SetReference(obj);
            new_entry->SetInitialized();
            new_table->Add(new_entry);
            continue;
        }

        if (entry->GetUsage() == XrefEntryBase::Usage::Free) {
            auto free_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefFreeEntryPtr>(entry);

            XrefFreeEntryPtr new_entry = make_deferred<XrefFreeEntry>(
                new_obj_number,
                new_gen_number);

            new_entry->SetFile(destination);
            new_entry->SetInitialized();
            new_table->Add(new_entry);
            continue;
        }

        assert(false && "Uncrecognized entry type");
    }

    return new_entries;
}

void FileWriter::CopyIncrementalStreamFilters(StreamObjectPtr source, StreamObjectPtr destination, FilePtr destination_file) {

    // The writer reads /Filter and /DecodeParms to encode the body of a changed stream.
    // The clone resolves its references through the destination, which holds only the new section:
    //
    //   /Filter 4 0 R -> resolved through the destination -> object 4 is missing -> null
    //   -> the body is written unencoded, while the header still names the filter
    //
    //   /Filter [4 0 R] -> the array element resolves to null -> the save fails
    //
    // The values resolved in the source are stored into the clone as direct objects,
    // down to the elements of an array and the values of a dictionary.
    // Object 4 stays in the original bytes, unchanged.
    auto source_header = source->GetHeader();
    auto destination_header = destination->GetHeader();

    CopyIncrementalStreamEntry(source_header, destination_header, constant::Name::Filter, destination_file);
    CopyIncrementalStreamEntry(source_header, destination_header, constant::Name::DecodeParms, destination_file);
}

void FileWriter::CopyIncrementalStreamEntry(
    DictionaryObjectPtr source_header,
    DictionaryObjectPtr destination_header,
    const NameObject& name,
    FilePtr destination_file) {

    OutputContainableObjectPtr source_value;
    bool found = source_header->TryFind(name, source_value);
    if (!found) {
        return;
    }

    // The copy belongs to the source file until SetFile, so its references
    // still resolve in the source
    auto source_copy = ObjectUtils::Clone<ContainableObjectPtr>(*source_value);
    auto direct_value = ObjectUtils::RemoveIndirection(source_copy);

    // A clone has no cross-reference entry, so it is written as a direct object
    direct_value->SetFile(destination_file);

    destination_header->Insert(name, direct_value, true);
}

bool FileWriter::TryCreateIncrementalXref(FilePtr source, FilePtr destination, OutputPointer<XrefBasePtr>& result) {
    XrefFreeEntryPtr free_list_head_entry = make_deferred<XrefFreeEntry>(0, constant::MAX_GENERATION_NUMBER);
    free_list_head_entry->SetFile(destination);

    XrefTablePtr new_table;
    new_table->Add(free_list_head_entry);

    bool new_entries = false;
    auto chain = source->GetXrefChain();
    auto end = chain->End();
    for (auto it = chain->Begin(); *it != *end; ++(*it)) {
        auto xref = it->Value();

        if (AddDirtyIncrementalEntries(chain, xref, destination, new_table)) {
            new_entries = true;
        }

        if (xref->GetType() != XrefBase::Type::Table) {
            continue;
        }

        // A hybrid section resolves the objects missing in its table through the
        // cross-reference stream from /XRefStm (7.5.8.4)
        auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(xref);
        if (!xref_table->HasHybridStream()) {
            continue;
        }

        auto hybrid_stream = xref_table->GetHybridStream();
        if (AddDirtyIncrementalEntries(chain, hybrid_stream, destination, new_table)) {
            new_entries = true;
        }
    }

    // No dirty entries, no section to write
    if (!new_entries) {
        return false;
    }

    // Set trailer
    auto new_trailer = CreateIncrementalTrailerDictionary(destination, chain);

    new_table->SetTrailerDictionary(new_trailer);
    new_table->SetFile(destination);
    new_table->SetInitialized();

    result = new_table;
    return true;
}

void FileWriter::WriteEntry(IOutputStreamPtr output, XrefUsedEntryBasePtr entry) {
    auto obj = entry->GetReference();

    if (m_recalculate_offset) {
        if (ConvertUtils<XrefUsedEntryBasePtr>::IsType<XrefUsedEntryPtr>(entry)) {
            auto used_entry = ConvertUtils<XrefUsedEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);

            BeforeEntryOffsetRecalculation(entry);

            auto new_offset = output->GetOutputPosition();
            used_entry->SetOffset(new_offset);

            AfterEntryOffsetRecalculation(entry);
        }
    }

    WriteObject(output, obj);
}

void FileWriter::WriteObject(IOutputStreamPtr output, ObjectPtr obj) {
    if (m_recalculate_offset) {
        BeforeObjectOffsetRecalculation(obj);

        auto new_offset = output->GetOutputPosition();
        obj->SetOffset(new_offset);

        AfterObjectOffsetRecalculation(obj);
    }

    BeforeObjectWrite(obj);

    output->Write(obj->GetObjectNumber());
    output->Write(WhiteSpace::SPACE);
    output->Write(obj->GetGenerationNumber());
    output->Write(WhiteSpace::SPACE);
    output->WriteLine("obj");

    bool is_indirect = obj->IsIndirect();
    assert(is_indirect && "Written object is not indirect"); UNUSED(is_indirect);

    obj->ToPdfStreamUpdateOffset(output);

    output->WriteLine();
    output->WriteLine("endobj");

    AfterObjectWrite(obj);
}

void FileWriter::WriteXrefOffset(IOutputStreamPtr output, types::stream_offset offset) {

    assert(offset >= 0 && "Attempting to write negative offset");

    output->WriteLine("startxref");
    output->Write(offset);
    output->WriteLine();
    output->WriteLine("%%EOF");
}

void FileWriter::WriteHeader(IOutputStreamPtr output, HeaderPtr header) {

    auto version = header->GetVersion();

    output->Write("%PDF-");

    switch (version) {
    case Version::PDF10:
        output->Write("1.0"); break;
    case Version::PDF11:
        output->Write("1.1"); break;
    case Version::PDF12:
        output->Write("1.2"); break;
    case Version::PDF13:
        output->Write("1.3"); break;
    case Version::PDF14:
        output->Write("1.4"); break;
    case Version::PDF15:
        output->Write("1.5"); break;
    case Version::PDF16:
        output->Write("1.6"); break;
    case Version::PDF17:
        output->Write("1.7"); break;
    case Version::PDF20:
        output->Write("2.0"); break;
    default:
        LOG_ERROR_AND_THROW(InvalidParameterException, "Unknown PDF version: {}", static_cast<int32_t>(version));
    }

    output->WriteLine();

    // Quote from 7.5.2 File Header
    //
    // If a PDF file contains binary data, as most do (see 7.2, "Lexical Conventions"),
    // the header line shall be immediately followed by a comment line containing at least four binary characters that is,
    // characters whose codes are 128 or greater.
    // This ensures proper behaviour of file transfer applications that inspect data near the beginning of a file
    // to determine whether to treat the file's contents as text or as binary.

    // TODO: Fix object offset bug when binary header is enabled
    // Enabling this binary header causes object offset issues in the xref table
    // See: https://github.com/vanillapdf/vanillapdf/issues/155

    // Update 07.11.2025
    // All the tests pass even after uncommenting this, so it could have been just a very specific problem.
    // Either case we should include a test, that verifies the actual offsets of the objects.
    // I have seen the file that was saved to disk, that have incorrect offsets in the XREF table.

    output->Write('%');
    output->Write((unsigned char)0xDE);
    output->Write((unsigned char)0xAD);
    output->Write((unsigned char)0xC0);
    output->Write((unsigned char)0xDE);
    output->WriteLine();
}

void FileWriter::WriteXrefChain(IOutputStreamPtr output, XrefChainPtr chain) {

    bool first_xref = true;
    auto prev_xref_iterator = chain->begin();
    for (auto it = chain->begin(); it != chain->end(); ++it) {
        auto new_xref = *it;

        if (!first_xref) {

            // Update offset to the previous xref section
            RecalculateXrefPrevOffset(new_xref, *prev_xref_iterator);

            // Move the iterator to the next element
            prev_xref_iterator++;
        }

        // Object stream contents has to be adjusted separately
        RecalculateObjectStreamContent(chain, new_xref);

        // Stream length to be adjusted according to calculated size
        RecalculateStreamsLength(new_xref);

        // Xref contains the value that indicates number of entries contained
        RecalculateXrefSize(chain, new_xref);

        // Write all body objects
        WriteXrefObjects(output, new_xref);

        // Write xref to output
        WriteXref(output, new_xref);

        // This flag is used to skip the first iteration
        first_xref = false;
    }
}

void FileWriter::WriteXref(IOutputStreamPtr output, XrefBasePtr xref) {

    if (xref->GetType() == XrefBase::Type::Table) {

        // Convert to xref table
        auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(xref);

        if (xref_table->HasHybridStream()) {
            auto hybrid_stream = xref_table->GetHybridStream();
            auto hybrid_stream_object = hybrid_stream->GetStreamObject();

            // After all other objects have been written, we need
            // to recalculate contents of xref stream
            hybrid_stream->RecalculateContent();

            // Stream has its length specified in the dictionary
            RecalculateStreamLength(hybrid_stream_object);

            // Write the stream object itself
            WriteObject(output, hybrid_stream_object);

            // Xref contains the value that indicates number of entries contained
            // Hybrid offset has to be recalculated after all objects have been written
            RecalculateXrefHybridOffset(xref_table);
        }

        // Seperate table from content
        output << WhiteSpace::LINE_FEED;

        // Write the table
        WriteXrefTable(output, xref_table);
        WriteXrefOffset(output, xref_table->GetLastXrefOffset());
    }

    if (xref->GetType() == XrefBase::Type::Stream) {
        auto xref_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(xref);
        auto stream_obj = xref_stream->GetStreamObject();


        // Find new minimal width to fit offsets
        RecalculateXrefStreamWidth(xref_stream);

        // After all other objects have been written, we need
        // to recalculate contents of xref stream
        xref_stream->RecalculateContent();

        // Stream has its length specified in the dictionary
        RecalculateStreamLength(stream_obj);

        // Write the stream object itself
        WriteObject(output, stream_obj);

        if (m_recalculate_offset) {
            auto stream_offset = stream_obj->GetOffset();
            xref_stream->SetLastXrefOffset(stream_offset);
        }

        WriteXrefOffset(output, xref_stream->GetLastXrefOffset());
    }

    if (xref->GetType() == XrefBase::Type::Virtual) {
        spdlog::info("Serializing virtual xref table as empty data");
    }
}

void FileWriter::WriteXrefTable(IOutputStreamPtr output, XrefTablePtr xref_table) {

    if (m_recalculate_offset) {
        auto offset = output->GetOutputPosition();
        xref_table->SetLastXrefOffset(offset);
        xref_table->SetOffset(offset);
    }

    auto table_size = xref_table->GetSize();
    auto table_items = xref_table->Entries();

    output->WriteLine("xref");

    for (decltype(table_size) i = 0; i < table_size;) {
        auto first = table_items[i];
        auto subsection_idx = first->GetObjectNumber();

        types::size_type subsection_size = 1;
        for (decltype(i) j = 1; j < table_size - i; ++j, ++subsection_size) {
            auto next_entry = table_items[i + j];
            if (next_entry->GetObjectNumber() != vanillapdf::SafeAddition<types::big_uint>(subsection_idx, j)) {
                break;
            }
        }

        output->Write(subsection_idx);
        output->Write(WhiteSpace::SPACE);
        output->Write(subsection_size);
        output->WriteLine();

        for (decltype(subsection_size) j = 0; j < subsection_size; ++j) {
            auto entry = table_items[i + j];

            // Write free entry
            if (ConvertUtils<XrefEntryBasePtr>::IsType<XrefFreeEntryPtr>(entry)) {
                auto free_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefFreeEntryPtr>(entry);
                auto formatted_object_number = GetFormattedObjectNumber(free_entry->GetNextFreeObjectNumber());
                auto formatted_generation_number = GetFormattedGenerationNumber(free_entry->GetGenerationNumber());

                output->Write(formatted_object_number);
                output->Write(WhiteSpace::SPACE);
                output->Write(formatted_generation_number);
                output->Write(WhiteSpace::SPACE);
                output->Write('f');
                output->Write(WhiteSpace::SPACE);
                output->WriteLine();
                continue;
            }

            if (ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryPtr>(entry)) {
                auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);

                // Entry was released
                if (!used_entry->HasReference()) {
                    continue;
                }

                auto formatted_offset = GetFormattedOffset(used_entry->GetOffset());
                auto formatted_generation_number = GetFormattedGenerationNumber(used_entry->GetGenerationNumber());

                output->Write(formatted_offset);
                output->Write(WhiteSpace::SPACE);
                output->Write(formatted_generation_number);
                output->Write(WhiteSpace::SPACE);
                output->Write('n');
                output->Write(WhiteSpace::SPACE);
                output->WriteLine();
                continue;
            }
        }

        i += subsection_size;
    }

    auto trailer = xref_table->GetTrailerDictionary();
    auto trailer_pdf = trailer->ToPdf();

    output->WriteLine("trailer");
    output->WriteLine(trailer_pdf);
}

std::string FileWriter::GetFormattedOffset(types::stream_offset offset) {
    return fmt::format("{:010}", offset);
}

std::string FileWriter::GetFormattedGenerationNumber(types::ushort generation_number) {
    return fmt::format("{:05}", generation_number);
}

std::string FileWriter::GetFormattedObjectNumber(types::big_uint object_number) {
    return fmt::format("{:010}", object_number);
}

void FileWriter::CopyStreamContent(IInputStreamPtr source, IOutputStreamPtr destination) {

    // Block copy to destination
    Buffer buffer(constant::BUFFER_SIZE);

    source->SetInputPosition(0);
    destination->SetOutputPosition(0);

    for (;;) {
        auto read = source->Read(buffer, buffer.size());
        if (read == 0) {
            break;
        }

        destination->Write(buffer, read);
    }
}

void FileWriter::ApplyWatermark(FilePtr destination) {

    // Watermark only for free version
    if (LicenseInfo::IsValid()) {
        return;
    }

    auto chain = destination->GetXrefChain();
    auto xref = chain->Begin()->Value();
    auto trailer_dictionary = xref->GetTrailerDictionary();

    // File has no root entry
    if (!trailer_dictionary->Contains(constant::Name::Root)) {
        return;
    }

    // File has not root entry
    OutputDictionaryObjectPtr root;
    if (!trailer_dictionary->TryFindAs(constant::Name::Root, root)) {
        return;
    }

    OutputDictionaryObjectPtr pages;
    if (!root->TryFindAs(constant::Name::Pages, pages)) {
        return;
    }

    OutputArrayObjectPtr<DictionaryObjectPtr> kids;
    if (!pages->TryFindAs(constant::Name::Kids, kids)) {
        return;
    }

    auto watermark_font = AddWatermarkFont(destination);

    // The Pages nodes the walk has reached, by the /Kids references that lead
    // to them. The root is not marked: it is not reached through /Kids, and a
    // cycle back to it still repeats a /Kids reference on its way around.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/802
    std::map<IndirectReferenceId, bool> visited;
    ApplyWatermarkPageKids(*pages, watermark_font, visited);
}

void FileWriter::ApplyWatermarkPageKids(DictionaryObjectPtr obj, DictionaryObjectPtr watermark_font, std::map<IndirectReferenceId, bool>& visited) {
    auto kids = obj->FindAs<MixedArrayObjectPtr>(constant::Name::Kids);

    // Walk by index rather than with iterators - the array locks each
    // GetValue, while its iterators point straight into the storage and
    // are invalidated when another thread grows the array
    auto kids_size = kids->GetSize();
    for (decltype(kids_size) i = 0; i < kids_size; i++) {
        auto kid_entry = kids->GetValue(i);
        auto kid = ObjectUtils::ConvertTo<DictionaryObjectPtr>(kid_entry);

        // A Pages node reached a second time is in a cycle, or is shared by
        // two parents: the page tree is not a tree (ISO 32000-1, 7.7.3.2).
        // A direct /Kids entry is not tracked: a cycle has to pass through a
        // reference, so it still repeats an indirect /Kids entry.
        bool is_pages_node = kid->Contains(constant::Name::Kids);
        bool is_reference = ObjectUtils::IsType<IndirectReferenceObjectPtr>(kid_entry);
        if (is_pages_node && is_reference) {
            auto kid_reference = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(kid_entry);
            auto kid_id = kid_reference->GetReferencedId();

            auto found = visited.find(kid_id);
            if (found != visited.end() && found->second) {
                LOG_ERROR_AND_THROW(ParseException, "The page tree reaches the node {} {} R more than once, in a cycle or from two parents", kid_id.obj_number, kid_id.gen_number);
            }

            visited[kid_id] = true;
        }

        ApplyWatermarkPageNode(kid, watermark_font, visited);
    }
}

DictionaryObjectPtr FileWriter::AddWatermarkFont(FilePtr destination) {

    DictionaryObjectPtr watermark_font;
    watermark_font->Insert(constant::Name::Type, constant::Name::Font.Clone());
    watermark_font->Insert(constant::Name::Subtype, constant::Name::Type1.Clone());
    watermark_font->Insert(constant::Name::BaseFont, NameObject::CreateFromDecoded("Helvetica"));
    watermark_font->SetInitialized();

    auto watermark_font_entry = destination->AllocateNewEntry();
    watermark_font_entry->SetReference(watermark_font);
    watermark_font_entry->SetInitialized();

    return watermark_font;
}

void FileWriter::ApplyWatermarkPageNode(DictionaryObjectPtr obj, DictionaryObjectPtr watermark_font, std::map<IndirectReferenceId, bool>& visited) {

    if (obj->Contains(constant::Name::Kids)) {
        ApplyWatermarkPageKids(obj, watermark_font, visited);
    }

    if (obj->Contains(constant::Name::Type)) {
        auto type = obj->FindAs<NameObjectPtr>(constant::Name::Type);
        auto equal = type->Equals(constant::Name::Page) || type->Equals(constant::Name::Pages);

        assert(equal && "Just take a look, the type should be page"); UNUSED(equal);
    }

    ArrayObjectPtr<RealObjectPtr> media_box;
    if (obj->Contains(constant::Name::MediaBox)) {
        media_box = obj->FindAs<ArrayObjectPtr<RealObjectPtr>>(constant::Name::MediaBox);
    }

    if (obj->Contains(constant::Name::Contents)) {

        if (!obj->Contains(constant::Name::Resources)) {

            DictionaryObjectPtr resources;
            obj->Insert(constant::Name::Resources, resources);
        }

        auto resources = obj->FindAs<DictionaryObjectPtr>(constant::Name::Resources);
        if (!resources->Contains(constant::Name::Font)) {

            DictionaryObjectPtr font;
            resources->Insert(constant::Name::Font, font);
        }

        auto font_dictionary = resources->FindAs<DictionaryObjectPtr>(constant::Name::Font);

        std::string watermark_font_name_string = "VanillaWatermarkFont";
        auto watermark_font_name = NameObject::CreateFromDecoded(watermark_font_name_string);

        if (!font_dictionary->Contains(watermark_font_name)) {
            auto font_reference = make_deferred<IndirectReferenceObject>(watermark_font);
            font_dictionary->Insert(watermark_font_name, font_reference);
        }

        auto contents = obj->Find(constant::Name::Contents);

        if (ObjectUtils::IsType<StreamObjectPtr>(contents)) {
            auto content_stream = ObjectUtils::ConvertTo<StreamObjectPtr>(contents);

            ApplyWatermarkPrependSave(content_stream);
            ApplyWatermarkContentStream(content_stream, media_box, watermark_font_name_string);
        }

        if (ObjectUtils::IsType<ArrayObjectPtr<StreamObjectPtr>>(contents)) {
            auto content_array = ObjectUtils::ConvertTo<ArrayObjectPtr<StreamObjectPtr>>(contents);
            auto content_array_size = content_array->GetSize();

            if (content_array_size > 0) {
                auto first_stream = content_array->GetValue(0);
                auto last_stream = content_array->GetValue(content_array_size - 1);

                ApplyWatermarkPrependSave(first_stream);
                ApplyWatermarkContentStream(last_stream, media_box, watermark_font_name_string);
            }
        }
    }
}

void FileWriter::ApplyWatermarkPrependSave(StreamObjectPtr obj) {

    auto save_operation = make_deferred<contents::OperationSaveGraphicsState>();

    auto stream = StreamUtils::InputOutputStreamFromMemory();
    stream->WriteLine(save_operation->ToPdf());

    auto save_operation_text = stream->ToString();

    auto body = obj->GetBody();
    body->insert(body.begin(), save_operation_text.begin(), save_operation_text.end());
}

void FileWriter::ApplyWatermarkContentStream(StreamObjectPtr obj, ArrayObjectPtr<RealObjectPtr> media_box, const std::string& watermark_font) {

    const char WATERMARK_TEXT[] = "This file was created by trial version of software Vanilla.PDF and should ONLY be used for evaluation purpose.";
    const char COPYRIGHT_TEXT[] = "Copyright";
    const char COMPANY_TEXT[] = "Vanilla.PDF Labs";

    auto begin_text_operation = make_deferred<contents::OperationBeginText>();
    auto end_text_operation = make_deferred<contents::OperationEndText>();
    auto restore_state_operation = make_deferred<contents::OperationRestoreGraphicsState>();

    auto stroking_rgb = make_deferred<contents::OperationSetStrokingColorSpaceRGB>();
    stroking_rgb->SetRed(make_deferred<RealObject>(1));
    stroking_rgb->SetGreen(make_deferred<RealObject>(0));
    stroking_rgb->SetBlue(make_deferred<RealObject>(0.4));

    auto nonstroking_rgb = make_deferred<contents::OperationSetNonstrokingColorSpaceRGB>();
    nonstroking_rgb->SetRed(make_deferred<RealObject>(1));
    nonstroking_rgb->SetGreen(make_deferred<RealObject>(0));
    nonstroking_rgb->SetBlue(make_deferred<RealObject>(0.4));

    auto text_font_operation = make_deferred<contents::OperationTextFont>();
    text_font_operation->SetName(NameObject::CreateFromDecoded(watermark_font));
    text_font_operation->SetScale(make_deferred<RealObject>(8));

    auto text_position_operation = make_deferred<contents::OperationTextTranslate>();
    text_position_operation->SetX(make_deferred<IntegerObject>(20));
    text_position_operation->SetY(make_deferred<IntegerObject>(20));

    auto watermark_text = fmt::format("{} {} {} {}", WATERMARK_TEXT, COPYRIGHT_TEXT, LibraryInfo::BuildYear(), COMPANY_TEXT);

    auto text_show_operation = make_deferred<contents::OperationTextShow>();
    text_show_operation->SetValue(LiteralStringObject::CreateFromDecoded(watermark_text));

    contents::BaseInstructionCollectionPtr instructions;
    instructions->push_back(restore_state_operation);
    instructions->push_back(begin_text_operation);
    instructions->push_back(text_font_operation);
    instructions->push_back(stroking_rgb);
    instructions->push_back(nonstroking_rgb);
    instructions->push_back(text_position_operation);
    instructions->push_back(text_show_operation);
    instructions->push_back(end_text_operation);

    // Watermark image
    if (!media_box.empty() && media_box->GetSize() == 4) {

        const int WATERMARK_WIDTH_RAW = 201;
        const int WATERMARK_HEIGHT_RAW = 142;
        const int WATERMARK_BPC = 8;
        const int SCALE = 4;
        const int OFFSET = 10;

        // Rectangle structure 7.9.5
        auto llx = media_box->GetValue(0);
        auto lly = media_box->GetValue(1);
        auto urx = media_box->GetValue(2);
        auto ury = media_box->GetValue(3);

        auto watermark_width = WATERMARK_WIDTH_RAW / SCALE;
        auto watermark_height = WATERMARK_HEIGHT_RAW / SCALE;

        // The media box is commonly fractional, such as [0 0 595.28 841.89] for A4,
        // while the watermark position is written as integers.
        // Rounding down moves the watermark by less than a point, which is not visible.
        types::real upper_right_x = urx->GetValue();
        types::real upper_right_y = ury->GetValue();
        types::real upper_right_x_rounded = std::floor(upper_right_x);
        types::real upper_right_y_rounded = std::floor(upper_right_y);
        auto upper_right_x_converted = ValueConvertUtils::SafeConvert<types::big_int>(upper_right_x_rounded);
        auto upper_right_y_converted = ValueConvertUtils::SafeConvert<types::big_int>(upper_right_y_rounded);

        auto watermark_x = upper_right_x_converted - watermark_width - OFFSET;
        auto watermark_y = upper_right_y_converted - watermark_height - OFFSET;

        auto transformation_matrix_operation = make_deferred<contents::OperationTransformationMatrix>();
        transformation_matrix_operation->SetA(make_deferred<IntegerObject>(watermark_width));
        transformation_matrix_operation->SetB(make_deferred<IntegerObject>(0));
        transformation_matrix_operation->SetC(make_deferred<IntegerObject>(0));
        transformation_matrix_operation->SetD(make_deferred<IntegerObject>(watermark_height));
        transformation_matrix_operation->SetE(make_deferred<IntegerObject>(watermark_x));
        transformation_matrix_operation->SetF(make_deferred<IntegerObject>(watermark_y));

        auto image_dictionary = make_deferred_container<DictionaryObject>();
        image_dictionary->Insert(constant::Name::BitsPerComponent, make_deferred<IntegerObject>(WATERMARK_BPC));
        image_dictionary->Insert(constant::Name::Width, make_deferred<IntegerObject>(WATERMARK_WIDTH_RAW));
        image_dictionary->Insert(constant::Name::Height, make_deferred<IntegerObject>(WATERMARK_HEIGHT_RAW));
        image_dictionary->Insert(constant::Name::Filter, constant::Name::DCTDecode.Clone());
        image_dictionary->Insert(constant::Name::ColorSpace, constant::Name::DeviceRGB.Clone());

        auto image_data = Resource::Load(ResourceID::WATERMARK_IMAGE);
        auto image_raw = image_data->FromBase64();

        auto inline_image_object = make_deferred<contents::InlineImageObject>(image_dictionary, image_raw);

        instructions->push_back(transformation_matrix_operation);
        instructions->push_back(inline_image_object);
    }

    auto stream = StreamUtils::InputOutputStreamFromMemory();

    // Separate from content
    stream->WriteLine();

    // Serialize instructions
    for (auto instruction : instructions) {
        stream->WriteLine(instruction->ToPdf());
    }

    auto watermark_body = stream->ToString();

    auto body = obj->GetBody();
    body->insert(body.end(), watermark_body.begin(), watermark_body.end());
}

// The writer builds the destination the way the parser reads a file: the
// objects are copies, which start clean and not initialized, so the changes
// the writer makes on the way (stream lengths, rebuilt object streams and
// cross-reference streams) are not recorded. Once written, the objects are
// initialized, so a later change of the caller is recorded:
//   Clone (clean, not initialized) -> write -> initialize -> clean, tracked
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/840
void FileWriter::InitializeWrittenObjects(XrefChainPtr chain) {
    for (auto iterator = chain->begin(); iterator != chain->end(); ++iterator) {
        auto xref = *iterator;

        auto entries = xref->Entries();
        for (auto& entry : entries) {
            bool is_used_entry = ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(entry);
            if (!is_used_entry) {
                continue;
            }

            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(entry);

            // The written file has no change of its own
            assert(!used_entry->IsDirty() && "A written entry must not be dirty");

            // Do not load an entry, that the writer did not load
            if (!used_entry->HasReference()) {
                continue;
            }

            auto obj = used_entry->GetReference();
            obj->SetInitialized();
        }
    }
}

void FileWriter::CompressAndOptimize(FilePtr destination) {

    auto xref = destination->GetXrefChain();

    // Stage: Squash xref chain into single element
    MergeXrefs(xref);

    // Stage: Remove unreferenced objects
    RemoveUnreferencedObjects(xref);

    // Stage: Search for duplicate direct objects and create indirect objects
    ExtractDuplicateDirectObjects(xref);

    // Stage: Remove duplicate indirect objects
    RemoveAllDuplicateIndirectObjects(xref);

    // Stage: Create object streams
    CompressObjects(xref);

    // Stage: Remove objects that were freed
    RemoveFreedObjects(xref);

    // Stage: Close the object number gaps
    SquashTableSpace(xref);

    // Stage: Compress xref
    CompressXref(xref);
}

void FileWriter::RemoveFreedObjects(XrefChainPtr xref) {

    // Disabled feature
    if (!m_remove_freed) {
        return;
    }

    // Iterate over all tables
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current_xref = *iterator;

        // Ignore first entry - it represents the free item linked list
        auto sorted_entries = current_xref->Entries();

        // The document "cv_juraj_matys.pdf" contains xref table with 0 entries
        if (sorted_entries.size() > 0) {
            sorted_entries.erase(sorted_entries.begin());
        }

        // For each xref entry
        for (auto entry_iterator = sorted_entries.begin(); entry_iterator != sorted_entries.end(); ++entry_iterator) {
            auto current_entry = *entry_iterator;
            if (current_entry->InUse()) {
                continue;
            }

            // Remove if not used
            bool removed = current_xref->Remove(current_entry->GetObjectNumber());
            assert(removed && "Could not release xref entry"); UNUSED(removed);
        }
    }
}

void FileWriter::MergeXrefs(XrefChainPtr xref) {

    // Disabled feature
    if (!m_merge_xrefs) {
        return;
    }

    // Nothing to do
    if (xref->Empty()) {
        return;
    }

    // TODO: Check if document is signed - if so, warn the user

    // Merge all items into single table
    XrefBasePtr new_xref = XrefTablePtr();

    // If the chain contains xref stream, switch to merged xref to stream as well
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current = *iterator;

        // Xref streams needs to be handled differenty.
        // They may contain compressed entries,
        // that cannot be stored int the table
        if (ConvertUtils<XrefBasePtr>::IsType<XrefStreamPtr>(current)) {
            auto last_xref_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(current);
            auto last_xref_stream_object = last_xref_stream->GetStreamObject();

            // TODO
            // I am reusing existing stream object
            // It could cause some side-effects in the future,
            // so take a deeper look at the problems, that may arise.
            XrefStreamPtr new_xref_stream;
            new_xref_stream->SetStreamObject(last_xref_stream_object);

            new_xref = new_xref_stream;

            break;
        }

        if (ConvertUtils<XrefBasePtr>::IsType<XrefTablePtr>(current)) {
            auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(current);
            if (xref_table->HasHybridStream()) {
                auto hybrid_stream = xref_table->GetHybridStream();
                auto hybrid_stream_object = hybrid_stream->GetStreamObject();

                XrefStreamPtr new_xref_stream;
                new_xref_stream->SetStreamObject(hybrid_stream_object);
                new_xref = new_xref_stream;
                break;
            }
        }
    }

    // Create head of the new xref table
    // We need to include this as the copy of free entries was disabled in the later stages
    XrefFreeEntryPtr free_list_head_entry = make_deferred<XrefFreeEntry>(0, constant::MAX_GENERATION_NUMBER);
    new_xref->Add(free_list_head_entry);

    // 23.9.2023
    // We are using rbegin instead of begin due to ordering of the xref tables.
    // It looks like that the order should be overriden meaning that the first one is the least relevant.
    // The recent VirtualXrefTable mechanism actually made this behavior more visible.

    // Problematic file s2010135x20500290.pdf contained two xref entries - one xref stream and one virtual table.
    // The xref stream contained the item 657 marked as free entry and it was incorrectly overriden.
    // Changing the order does pass all of the test cases and makes more sense, than making other exceptions.

    // Update 13.1.2024
    // We are using begin again with filtering the free entries, as this breaks the incremental update documents.
    // For example document "sample_signed.pdf" is digitally signed containing updated objects in the second xref table.
    // In the reverse order there will be only the first and not the second object number 57, which loses information.
    // After this change all the documents pass the test cases.

    // Merge all xref entries into freshly created one
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current = *iterator;

        // All conflicts are overwritten
        for (auto& [obj_num, item] : current) {

            // Skip unused entries
            if (!item->InUse()) {
                continue;
            }

            new_xref->Add(item);
        }

        if (ConvertUtils<XrefBasePtr>::IsType<XrefTablePtr>(current)) {
            auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(current);
            if (xref_table->HasHybridStream()) {
                auto hybrid_stream = xref_table->GetHybridStream();

                for (auto& [obj_num, item] : hybrid_stream) {

                    // Skip unused entries
                    if (!item->InUse()) {
                        continue;
                    }

                    new_xref->Add(item);
                }
            }
        }
    }

    // Clone original table trailer
    auto last_xref = xref->Back();
    auto weak_file = last_xref->GetFile();
    auto file = weak_file.GetReference();

    // The trailer should be correctly duplicated in the CloneXref method
    auto last_trailer = CloneTrailerDictionary(file, last_xref);
    auto new_trailer = new_xref->GetTrailerDictionary();

    // Merge contents of the last xref section into new trailer
    new_trailer->Merge(last_trailer);

    if (new_trailer->Contains(constant::Name::Prev)) {
        bool removed = new_trailer->Remove(constant::Name::Prev);
        assert(removed && "Could not remove Prev from trailer"); UNUSED(removed);
    }

    new_xref->SetFile(weak_file);
    new_xref->SetInitialized();

    // Release all other xrefs
    xref->Clear();

    // Insert merged one
    xref->Append(new_xref);
}

void FileWriter::RemoveUnreferencedObjects(XrefChainPtr xref) {

    // Disabled feature
    if (!m_remove_unreferenced) {
        return;
    }

    std::unordered_map<XrefEntryBasePtr, bool> used_entries;
    std::unordered_map<XrefEntryBasePtr, bool> visited_entries;

    // Add all existing entries into the dictionary
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current = *iterator;

        for (auto& [obj_num, item] : current) {

            // Accept either used and compressed entries
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(item)) {
                continue;
            }

            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(item);

            // Insert into the dictionary as unused by default, unless there is a reference
            used_entries[used_entry] = false;
        }

        // Check for hybrid streams
        if (ConvertUtils<XrefBasePtr>::IsType<XrefTablePtr>(current)) {
            auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(current);
            if (xref_table->HasHybridStream()) {
                auto hybrid_stream = xref_table->GetHybridStream();

                for (auto& [obj_num, item] : hybrid_stream) {
                    // Accept either used and compressed entries
                    if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(item)) {
                        continue;
                    }

                    auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(item);

                    // Insert into the dictionary as unused by default, unless there is a reference
                    used_entries[used_entry] = false;
                }
            }
        }
    }

    // Find and mark all used objects
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current = *iterator;

        auto trailer_dictionary = current->GetTrailerDictionary();
        auto trailer_dictionary_weak_entry = trailer_dictionary->GetXrefEntry();

        // If the entry is not active, it could be reference to missing/null object
        if (!trailer_dictionary_weak_entry.IsActive()) {
            continue;
        }

        auto trailer_dictionary_entry = trailer_dictionary_weak_entry.GetReference();
        used_entries[trailer_dictionary_entry] = true;
    }

    // Find and mark all xref streams and object streams
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current = *iterator;

        if (ConvertUtils<XrefBasePtr>::IsType<XrefTablePtr>(current)) {
            auto xref_table = ConvertUtils<XrefBasePtr>::ConvertTo<XrefTablePtr>(current);
            auto xref_trailer_dictionary = xref_table->GetTrailerDictionary();

            // Xref table trailer dictionary is the entry point of the PDF file
            FindIndirectReferences(xref_trailer_dictionary, used_entries);
        }

        // Accept either used and compressed entries
        if (ConvertUtils<XrefBasePtr>::IsType<XrefStreamPtr>(current)) {
            auto xref_stream = ConvertUtils<XrefBasePtr>::ConvertTo<XrefStreamPtr>(current);
            auto xref_stream_object = xref_stream->GetStreamObject();
            auto xref_stream_weak_entry = xref_stream_object->GetXrefEntry();

            // If the entry is not active, it could be reference to missing/null object
            if (xref_stream_weak_entry.IsActive()) {
                auto xref_stream_entry = xref_stream_weak_entry.GetReference();
                used_entries[xref_stream_entry] = true;
            }

            for (auto& [obj_num, stream_entry] : xref_stream) {
                if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefCompressedEntryPtr>(stream_entry)) {
                    continue;
                }

                auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(stream_entry);
                auto object_stream_obj_number = compressed_entry->GetObjectStreamNumber();
                auto object_stream_xref_entry = xref->GetXrefEntry(object_stream_obj_number, 0);

                used_entries[object_stream_xref_entry] = true;
            }
        }

        // TODO: Linearization dictionary - F.3.3 Linearization Parameter Dictionary (Part 2)
        // The linearization dictionary is not referenced by any other object,
        // however we do not support linearization yet, so it does not make sense to keep the dictionary.
        // It also contains hint table offsets, which are removed as well.
    }

    while (true) {

        bool found_unvisited = false;
        for (auto used_entry_pair : used_entries) {
            if (!used_entry_pair.second) {
                continue;
            }

            if (visited_entries[used_entry_pair.first]) {
                continue;
            }

            // Accept either used and compressed entries
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(used_entry_pair.first)) {
                continue;
            }

            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(used_entry_pair.first);
            auto used_object = used_entry->GetReference();

            FindIndirectReferences(used_object, used_entries);

            visited_entries[used_entry] = true;
            found_unvisited = true;
        }

        if (!found_unvisited) {
            break;
        }
    }

    // ----- DEBUG BEGIN -----

#ifdef DEBUG

    int used_count = 0;
    int unused_count = 0;
    for (auto used_entry : used_entries) {
        if (used_entry.second) {
            used_count++;
        }
        else {
            unused_count++;
        }
    }

    spdlog::debug("RemoveUnreferencedObjects used: {} / unused: {}", used_count, unused_count);

#endif

    // ----- DEBUG END -----

    // Remove all unused objects
    for (auto used_entry : used_entries) {

        if (used_entry.second) {
            continue;
        }

        bool removed = false;
        for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
            auto current = *iterator;

            auto obj_number = used_entry.first->GetObjectNumber();
            if (current->Contains(obj_number)) {
                removed = current->Remove(obj_number);
                break;
            }
        }

        if (!removed) {
            // TODO: Log error cannot remove
        }
    }
}

void FileWriter::ExtractDuplicateDirectObjects(XrefChainPtr xref) {

    // Disabled feature
    if (!m_extract_duplicate_direct_objects) {
        return;
    }
}

void FileWriter::RemoveAllDuplicateIndirectObjects(XrefChainPtr xref) {

    // Disabled feature
    if (!m_remove_duplicate_indirect_objects) {
        return;
    }

    for (;;) {

        // Repeat until no duplicate items are found
        bool found = RemoveDuplicateIndirectObjects(xref);
        if (!found) {
            break;
        }
    }
}

bool FileWriter::RemoveDuplicateIndirectObjects(XrefChainPtr xref) {

    // Disabled feature
    if (!m_remove_duplicate_indirect_objects) {
        return false;
    }

    std::unordered_set<ObjectPtr> unique_set;
    DuplicateMap duplicate_list;

    // Find all duplicate indirect objects
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current = *iterator;

        for (auto& [obj_num, item] : current) {

            // Accept either used and compressed entries
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryPtr>(item)) {
                continue;
            }

            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(item);
            auto object = used_entry->GetReference();

            // Just skip stream objects as they are never redundant
            // The comparison is also problematic - hash of the content needs to be often recalculated

            // Update 30.5.2021
            // Now, we're having a raging debate, why should someone skip the stream objects.
            // The sentence "stream objects as they are never redundant" is actually true
            // However, we are not removing the stream objects, but removing the duplicates instead.
            // The streams with equal content are redundant and it seems they can be removed.
            // Reason for this change is with the document merge functionality the
            // page fonts are being duplicated for every page, even if they were a single object
            // within the original file. The deduplication in the page clone phase would be
            // even more problematic and it does not solve this issue entirely.

            //if (ObjectUtils::IsType<StreamObjectPtr>(object)) {
            //	continue;
            //}

            // Check if object is already in our unique list
            auto inserted = unique_set.insert(object);

            // New item was already in the set
            if (!inserted.second) {

                // In other case add to duplicate list
                auto duplicate_item = std::make_pair(object, *inserted.first);

                // The item may already be in the list, but we don't care
                duplicate_list.insert(duplicate_item);
            }
        }
    }

    // Skip redirection, if there were no duplicates
    if (duplicate_list.size() == 0) {
        return false;
    }

    // Redirect all references to chosen unique item
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current_xref = *iterator;

        for (auto& [obj_num, item] : current_xref) {

            // Accept either used and compressed entries
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(item)) {
                continue;
            }

            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(item);

            // Redirect the referenced object
            auto object = used_entry->GetReference();
            RedirectReferences(object, duplicate_list);

            // Handle compressed entry separately
            // Compressed entries have stored object number of the object stream
            // the reference is contained in. We have to redirect this reference.
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefCompressedEntryPtr>(item)) {
                continue;
            }

            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(item);
            auto original_object_stream_number = compressed_entry->GetObjectStreamNumber();
            auto original_object_stream_entry = xref->GetXrefEntry(original_object_stream_number, 0);

            // I believe that this should be true, but lets check, whether the entry is used
            // It is possible, that this won't work for some documents.
            // The reason may be, that there are more objects with the same ID and the xref chain is confused.
            bool is_used = ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(original_object_stream_entry);
            assert(is_used && "Xref entry is not in use");

            if (!is_used) {
                continue;
            }

            auto original_object_stream_used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(original_object_stream_entry);
            auto original_object_stream = original_object_stream_used_entry->GetReference();

            auto destination_object_iterator = duplicate_list.find(original_object_stream);
            if (destination_object_iterator == duplicate_list.end()) {
                continue;
            }

            // Remove this assertion after verifying this code really works
            assert(!"The code behind this point is not tested");

            auto destination_object = destination_object_iterator->second;
            auto destination_object_number = destination_object->GetObjectNumber();
            compressed_entry->SetObjectStreamNumber(destination_object_number);
        }

        // Trailer may contain references to Root or Info dictionary
        auto trailer_dictionary = current_xref->GetTrailerDictionary();
        RedirectReferences(trailer_dictionary, duplicate_list);
    }

    // Release all duplicate items
    for (auto item : duplicate_list) {
        auto duplicate_item = item.first;
        auto duplicate_xref_weak = duplicate_item->GetXrefEntry();
        auto duplicate_xref = duplicate_xref_weak.GetReference();

        bool released = xref->ReleaseEntry(duplicate_xref);
        assert(released && "Could not release xref entry"); UNUSED(released);
    }

    // Return true, if there was at least one duplicate item
    return (duplicate_list.size() != 0);
}

void FileWriter::CompressObjects(XrefChainPtr xref) {

    // Disabled feature
    if (!m_compress_objects) {
        return;
    }
}

void FileWriter::SquashTableSpace(XrefChainPtr xref) {

    // Disabled feature
    if (!m_squash_table_space) {
        return;
    }

    // Force the indirect reference initialization
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current_xref = *iterator;

        for (auto& [obj_num, item] : current_xref) {

            // Initialize used and compressed entries as well
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(item)) {
                continue;
            }

            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(item);
            auto object = used_entry->GetReference();

            // Calling this we force the reference initialization
            // Indirect references will point to their objects
            // Referenced objects keep reference to XrefEntry
            // After changing XrefEntry object number no additional
            // work should be needed.
            InitializeReferences(object);
        }

        // Initialize also trailer, which may contain references to Root or Info dictionary
        auto trailer_dictionary = current_xref->GetTrailerDictionary();
        InitializeReferences(trailer_dictionary);
    }

    // Maps the old object number to the updated ones
    std::unordered_map<types::big_uint, types::big_uint> squash_object_map;

    types::big_uint current_object_number = 0;
    for (auto iterator = xref->begin(); iterator != xref->end(); ++iterator) {
        auto current_xref = *iterator;

        auto sorted_entries = current_xref->Entries();
        for (auto it = sorted_entries.begin(); it != sorted_entries.end(); ++it, ++current_object_number) {
            auto entry = *it;

            auto original_object_number = entry->GetObjectNumber();
            auto new_object_number = current_object_number;

            if (original_object_number == new_object_number) {
                continue;
            }

            // Store the object mapping for later object number fixups
            //auto remapped_object = std::make_pair(original_object_number, new_object_number);
            //auto inserted = squash_object_map.insert(remapped_object);
            //assert(inserted.second && "Could not insert object mapping"); UNUSED(inserted);
            squash_object_map[original_object_number] = new_object_number;

            if (ConvertUtils<XrefEntryBasePtr>::IsType<XrefFreeEntryPtr>(entry)) {
                auto free_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefFreeEntryPtr>(entry);

                auto generation_number = free_entry->GetGenerationNumber();
                auto next_free_object = free_entry->GetNextFreeObjectNumber();

                XrefFreeEntryPtr new_entry = make_deferred<XrefFreeEntry>(
                    current_object_number,
                    generation_number,
                    next_free_object);

                new_entry->SetFile(entry->GetFile());
                new_entry->SetInitialized();

                bool removed = current_xref->Remove(entry->GetObjectNumber());
                assert(removed && "Could not release xref entry"); UNUSED(removed);

                current_xref->Add(new_entry);
                continue;
            }

            if (ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryPtr>(entry)) {
                auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryPtr>(entry);

                auto generation_number = used_entry->GetGenerationNumber();
                auto offset = used_entry->GetOffset();
                auto referenced_object = used_entry->GetReference();

                XrefUsedEntryPtr new_entry = make_deferred<XrefUsedEntry>(
                    current_object_number,
                    generation_number,
                    offset);

                // Release the old entry before assigning the new one
                used_entry->ReleaseReference();

                new_entry->SetFile(entry->GetFile());
                new_entry->SetReference(referenced_object);
                new_entry->SetInitialized();

                bool removed = current_xref->Remove(entry->GetObjectNumber());
                assert(removed && "Could not release xref entry"); UNUSED(removed);

                current_xref->Add(new_entry);
                continue;
            }

            if (ConvertUtils<XrefEntryBasePtr>::IsType<XrefCompressedEntryPtr>(entry)) {
                auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(entry);

                auto generation_number = compressed_entry->GetGenerationNumber();
                auto object_stream_number = compressed_entry->GetObjectStreamNumber();
                auto index = compressed_entry->GetIndex();
                auto referenced_object = compressed_entry->GetReference();

                XrefCompressedEntryPtr new_entry = make_deferred<XrefCompressedEntry>(
                    current_object_number,
                    generation_number,
                    object_stream_number,
                    index);

                // Release the old entry before assigning the new one
                compressed_entry->ReleaseReference();

                new_entry->SetFile(entry->GetFile());
                new_entry->SetReference(referenced_object);
                new_entry->SetInitialized();

                bool removed = current_xref->Remove(entry->GetObjectNumber());
                assert(removed && "Could not release xref entry"); UNUSED(removed);

                current_xref->Add(new_entry);
                continue;
            }

            assert(!"Unknown entry type");
        }
    }

    // Fix object stream numbers for compressed xref entries
    // We need to fix these after all objects have been moved
    for (auto& item : xref) {

        // For every xref
        for (auto& [obj_num, xref_entry] : item) {

            // Accept only compressed entries
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefCompressedEntryPtr>(xref_entry)) {
                continue;
            }

            // Convert to compressed entry
            auto compressed_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefCompressedEntryPtr>(xref_entry);

            // Get the old object stream number
            auto old_object_stream_number = compressed_entry->GetObjectStreamNumber();

            // Find the mapped value
            auto new_object_stream_number = squash_object_map.find(old_object_stream_number);

            // Object stream was not remapped
            if (new_object_stream_number == squash_object_map.end()) {
                continue;
            }

            // Set the new object stream number
            compressed_entry->SetObjectStreamNumber(new_object_stream_number->second);
        }
    }
}

void FileWriter::CompressXref(XrefChainPtr xref) {

    // Disabled feature
    if (!m_compress_xref) {
        return;
    }
}

void FileWriter::InitializeReferences(ObjectPtr source) {
    if (ObjectUtils::IsType<IndirectReferenceObjectPtr>(source)) {
        auto source_ref = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(source);

        // This is the initialization
        auto referenced_object = source_ref->GetReferencedObject();
    } else if (ObjectUtils::IsType<MixedArrayObjectPtr>(source)) {
        auto arr = ObjectUtils::ConvertTo<MixedArrayObjectPtr>(source);
        for (auto item : arr) {
            InitializeReferences(item);
        }
    } else if (ObjectUtils::IsType<DictionaryObjectPtr>(source)) {
        auto dict = ObjectUtils::ConvertTo<DictionaryObjectPtr>(source);
        for (auto item : dict) {
            InitializeReferences(item.second);
        }
    } else if (ObjectUtils::IsType<StreamObjectPtr>(source)) {
        auto stream = ObjectUtils::ConvertTo<StreamObjectPtr>(source);
        auto dict = stream->GetHeader();
        InitializeReferences(dict);
    }
}

void FileWriter::RedirectReferences(ObjectPtr source, const DuplicateMap& duplicate_items) {
    if (ObjectUtils::IsType<IndirectReferenceObjectPtr>(source)) {
        auto source_ref = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(source);
        auto referenced_object = source_ref->GetReferencedObject();

        auto found = duplicate_items.find(referenced_object);
        if (found != duplicate_items.end()) {
            source_ref->SetReferencedObject(found->second);
        }
    } else if (ObjectUtils::IsType<MixedArrayObjectPtr>(source)) {
        auto arr = ObjectUtils::ConvertTo<MixedArrayObjectPtr>(source);
        for (auto item : arr) {
            RedirectReferences(item, duplicate_items);
        }
    } else if (ObjectUtils::IsType<DictionaryObjectPtr>(source)) {
        auto dict = ObjectUtils::ConvertTo<DictionaryObjectPtr>(source);
        for (auto item : dict) {
            RedirectReferences(item.second, duplicate_items);
        }
    } else if (ObjectUtils::IsType<StreamObjectPtr>(source)) {
        auto stream = ObjectUtils::ConvertTo<StreamObjectPtr>(source);
        auto dict = stream->GetHeader();
        RedirectReferences(dict, duplicate_items);
    }
}

void FileWriter::FindIndirectReferences(ObjectPtr source, std::unordered_map<XrefEntryBasePtr, bool>& used_entries) {

    // Find all references inside
    if (ConvertUtils<ObjectPtr>::IsType<IndirectReferenceObjectPtr>(source)) {
        auto used_reference = ConvertUtils<ObjectPtr>::ConvertTo<IndirectReferenceObjectPtr>(source);
        auto used_reference_destination = used_reference->GetReferencedObject();
        auto used_reference_destination_weak_entry = used_reference_destination->GetXrefEntry();

        // If the entry is not active, it could be reference to missing/null object
        if (used_reference_destination_weak_entry.IsActive()) {
            auto used_reference_destination_entry = used_reference_destination_weak_entry.GetReference();
            used_entries[used_reference_destination_entry] = true;
        }
    }

    if (ConvertUtils<ObjectPtr>::IsType<DictionaryObjectPtr>(source)) {
        auto used_dictionary = ConvertUtils<ObjectPtr>::ConvertTo<DictionaryObjectPtr>(source);

        for (auto current_pair : used_dictionary) {
            FindIndirectReferences(current_pair.second, used_entries);
        }
    }

    if (ConvertUtils<ObjectPtr>::IsType<StreamObjectPtr>(source)) {
        auto used_stream = ConvertUtils<ObjectPtr>::ConvertTo<StreamObjectPtr>(source);
        auto used_stream_header = used_stream->GetHeader();

        for (auto current_pair : used_stream_header) {
            FindIndirectReferences(current_pair.second, used_entries);
        }
    }

    if (ConvertUtils<ObjectPtr>::IsType<MixedArrayObjectPtr>(source)) {
        auto used_array = ConvertUtils<ObjectPtr>::ConvertTo<MixedArrayObjectPtr>(source);

        for (auto item : used_array) {
            FindIndirectReferences(item, used_entries);
        }
    }
}

} // syntax
} // vanillapdf
