#ifndef _FILE_H
#define _FILE_H

#include "syntax/utils/syntax_fwd.h"
#include "syntax/utils/encryption.h"

#include "syntax/files/header.h"
#include "syntax/files/xref_chain.h"

#include "utils/streams/input_stream_interface.h"
#include "utils/streams/output_stream_interface.h"
#include "utils/streams/input_output_stream_interface.h"
#include "utils/streams/io_strategy.h"

#include <ios>
#include <set>
#include <vector>
#include <string>

namespace vanillapdf {
namespace syntax {

class File : public IUnknown, public IWeakReferenceable<File> {
public:
    // Filesystem
    static FilePtr Open(const std::string& path);
    static FilePtr Open(const std::string& path, IOStrategy strategy);
    static FilePtr Create(const std::string& path);
    static FilePtr Create(const std::string& path, IOStrategy strategy);

    static FilePtr OpenStream(IInputOutputStreamPtr stream, const std::string& name);
    static FilePtr CreateStream(IInputOutputStreamPtr stream, const std::string& name);
    static IInputOutputStreamPtr CreateIOStream(const std::string& path, std::ios_base::openmode mode, IOStrategy strategy);

    BufferPtr GetByteRange(types::stream_size begin, types::size_type length);
    IInputStreamPtr GetByteRangeStream(types::stream_size begin, types::size_type length);

    // Size of the input in bytes, so that a byte range can be checked before it is read
    types::stream_size GetFileSize(void);

    std::vector<ObjectPtr> DeepCopyObject(ObjectPtr object);
    std::vector<ObjectPtr> DeepCopyObjects(const std::vector<ObjectPtr>& objects);
    void DeepCopyObject(std::map<ObjectPtr, ObjectPtr>& map, std::map<ObjectPtr, bool>& visited, ObjectPtr original);
    void ShallowCopyObject(std::map<ObjectPtr, ObjectPtr>& map, ObjectPtr original);
    ObjectPtr ShallowCopyObject(ObjectPtr original);
    void FixObjectReferences(const std::map<ObjectPtr, ObjectPtr>& map, std::map<ObjectPtr, bool>& visited, ObjectPtr copied);

    void Initialize(void);
    bool IsInitialized(void) const noexcept {
        return _initialized;
    }

    // The structure could not be read and was recovered by scanning the whole file
    bool IsRecovered(void) const noexcept {
        return m_recovered;
    }

    void InitializeObjectStream(types::big_uint object_stream_number);

    ObjectPtr GetIndirectObject(
        types::big_uint objNumber,
        types::ushort genNumber) const;

    XrefChainPtr GetXrefChain(void) const;
    XrefChainPtr GetXrefChain(bool check_initialization) const;

    HeaderPtr GetHeader(void) const;
    void SetHeader(HeaderPtr header);

    XrefUsedEntryBasePtr AllocateNewEntry();

    BufferPtr GetFilenameData(void) const {
        return _filename;
    }

    std::string GetFilenameString(void) const {
        return _filename->ToString();
    }

    IInputStreamPtr GetInputStream(void);
    IOutputStreamPtr GetOutputStream(void);
    IInputOutputStreamPtr GetInputOutputStream(void);

    // Encryption
    bool IsEncrypted(void) const;
    bool IsEncryptionDirty(void) const noexcept {
        return _is_encryption_dirty;
    }

    ObjectPtr GetEncryptionDictionary(void) const {
        return _encryption_dictionary;
    }

    void SetEncryptionDictionary(ObjectPtr object) {
        SetEncryptionDictionaryInternal(object);
        SetEncryptionDirty();
    }

    bool SetEncryptionPassword(const Buffer& password);
    bool SetEncryptionPassword(const std::string& password);
    bool SetEncryptionKey(IEncryptionKey& key);

    // Returns None until the file is unlocked, and for files that are not encrypted
    EncryptionAccess GetEncryptionAccess(void) const;

    // The user access permissions, as an unsigned 32-bit set of flags.
    // The standard security handler: the P entry, available before the file is unlocked.
    // The public-key security handler: the permissions of the recipient, available after the file is unlocked.
    uint32_t GetUserAccessPermissions(void) const;

    BufferPtr DecryptStream(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber);

    BufferPtr DecryptString(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber);

    BufferPtr DecryptData(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber,
        const NameObject& filter_name);

    BufferPtr DecryptData(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber,
        EncryptionAlgorithm alg);

    BufferPtr EncryptStream(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber);

    BufferPtr EncryptString(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber);

    BufferPtr EncryptData(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber,
        const NameObject& filter_name);

    BufferPtr EncryptData(const Buffer& data,
        types::big_uint objNumber,
        types::ushort genNumber,
        EncryptionAlgorithm alg);

    ~File(void);

private:
    IInputOutputStreamPtr _input;
    HeaderPtr _header;
    XrefChainPtr _xref;

    std::atomic<bool> _initialized = false;
    bool m_recovered = false;
    std::string _full_path;
    BufferPtr _filename;

    bool _is_encryption_dirty = false;
    BufferPtr _decryption_key;
    ObjectPtr _encryption_dictionary;

    // Set right after _decryption_key, which is not synchronized on its own.
    // The atomic lets GetEncryptionAccess race with the lazy unlock in DecryptData without undefined behavior,
    // it does not make the pair of values change at once.
    // SetEncryptionKey updates it with compare_exchange_weak,
    // so the access only goes up, even when several unlocks run at the same time.
    std::atomic<EncryptionAccess> m_encryption_access_type = EncryptionAccess::None;

    // The public-key security handler stores the permissions of each recipient in its enveloped data,
    // they are known after the file is unlocked with the key of a recipient
    std::atomic<uint32_t> m_recipient_permissions = 0;

    types::stream_offset GetLastXrefOffset(types::stream_size file_size);
    void ReadXref(types::stream_offset offset);
    EncryptionAlgorithm GetEncryptionAlgorithmForFilter(const NameObject& filter_name);

    ObjectPtr GetIndirectObjectInternal(
        types::big_uint obj_number,
        types::ushort gen_number) const;

    // Object 0 heads the list of free objects and is never allocated (7.5.4)
    types::big_uint m_next_allocation = 1;

    std::unique_ptr<std::recursive_mutex> m_object_stream_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());

    // Object streams whose initialization is currently in progress, guarded by m_object_stream_lock.
    // A damaged document can require an object stream to initialize itself - its own xref entry can
    // place it inside itself or inside another object stream that is stored back in this one, and the
    // encryption dictionary has to be dereferenced before the body can be decrypted.
    std::set<types::big_uint> m_object_streams_in_progress;

private:
    File(IInputOutputStreamPtr stream, const std::string& path);

    void ReadStructure();

    // Finds the compressed entry of the object number that points into the object stream,
    // searching the sections in the same order as XrefChain::GetXrefEntry.
    // Entries of the same number that are not compressed, or point into another object stream, are skipped.
    bool TryFindObjectStreamEntry(
        types::big_uint object_stream_number,
        types::big_uint object_number,
        OutputXrefCompressedEntryPtr& result) const;

    void ExemptEncryptionDictionary();
    void ExemptDocumentId();
    void ExemptFileSignatures();
    void ExemptCrossReferenceStreams();

    void SetEncryptionDirty(bool dirty = true) noexcept {
        _is_encryption_dirty = dirty;
    }

    void SetEncryptionDictionaryInternal(ObjectPtr object) {
        _encryption_dictionary = object;
    }

    // Derives the key from the default empty password, unless a key is already set.
    // Encrypted documents shall be opened with the default empty password.
    void EnsureEncryptionKey();

    // Throws when no key is set. A copy of an empty BufferPtr allocates an empty
    // buffer into the member, which would then pass for a key and never be derived.
    BufferPtr GetEncryptionKey() const;

    // Each password and each recipient key of a file derive the same encryption key,
    // so only the access depends on what unlocked the file.
    // A later unlock with less access does not lower it: None < User < Owner.
    void SetEncryptionKey(BufferPtr data, EncryptionAccess access_type) {
        _decryption_key = data;

        // Copy of the atomic, another thread can change it at any time.
        // compare_exchange_weak compares the atomic with this copy, and on failure
        // it stores the value that the other thread set into the copy.
        // Retry until the store succeeds or another thread already set at least this access.
        EncryptionAccess current_access_type = m_encryption_access_type;
        while (current_access_type < access_type) {
            if (m_encryption_access_type.compare_exchange_weak(current_access_type, access_type)) {
                break;
            }
        }
    }

    uint32_t GetRecipientPermissions() const noexcept {
        return m_recipient_permissions;
    }

    void SetRecipientPermissions(uint32_t permissions) noexcept {
        m_recipient_permissions = permissions;
    }

    static uint32_t ConvertPermissionsValue(IntegerObjectPtr permissions);

    // FileWriter might need to access some private functions such as encryption key
    friend class FileWriter;
};

} // syntax
} // vanillapdf

#endif /* _FILE_H */
