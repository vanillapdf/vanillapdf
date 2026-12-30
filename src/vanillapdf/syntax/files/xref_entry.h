#ifndef _XREF_ENTRY_H
#define _XREF_ENTRY_H

#include "syntax/utils/syntax_fwd.h"
#include "utils/versionable.h"
#include "utils/constants.h"

namespace vanillapdf {
namespace syntax {

class XrefEntryBase : public Versionable {
public:
    enum class Usage {
        Undefined = 0,
        Null,
        Used,
        Free,
        Compressed
    };

public:
    XrefEntryBase(types::big_uint obj_number, types::ushort gen_number);

public:
    types::big_uint GetObjectNumber(void) const noexcept {
        return _obj_number;
    }

    types::ushort GetGenerationNumber(void) const noexcept {
        return _gen_number;
    }

    void SetGenerationNumber(types::ushort value) {
        _gen_number = value;
        IncrementVersion();
    }

    virtual Usage GetUsage(void) const noexcept = 0;

    // True if the entry occupies an object slot in the file - it is either used or compressed.
    // This is derived from the entry usage, therefore it does not materialize the referenced object.
    bool InUse(void) const noexcept {
        Usage usage = GetUsage();
        return (usage == Usage::Used) || (usage == Usage::Compressed);
    }

    void SetFile(WeakReference<File> file) noexcept { _file = file; }
    WeakReference<File> GetFile() const noexcept { return _file; }

    virtual bool IsDirty(void) const { return m_version > 0; }
    void SetDirty(bool dirty = true) noexcept {
        m_version.store(dirty ? 1 : 0, std::memory_order_relaxed);
    }

    bool operator==(const XrefEntryBase& other) const;
    bool operator!=(const XrefEntryBase& other) const;
    bool operator<(const XrefEntryBase& other) const;

protected:
    WeakReference<File> _file;
    types::big_uint _obj_number = 0;
    types::ushort _gen_number = 0;

private:
    // Private only for NullEntry
    XrefEntryBase() = default;
    friend class XrefNullEntry;
};

class XrefNullEntry : public XrefEntryBase {
public:
    virtual Usage GetUsage(void) const noexcept override {
        return XrefEntryBase::Usage::Null;
    }
};

class XrefFreeEntry : public XrefEntryBase {
public:
    XrefFreeEntry(types::big_uint obj_number, types::ushort gen_number);
    XrefFreeEntry(types::big_uint obj_number, types::ushort gen_number, types::big_uint next_free_object);

    static XrefFreeEntryPtr Create(types::big_uint obj_number, types::ushort gen_number) {
        return make_deferred<XrefFreeEntry>(obj_number, gen_number);
    }

    static XrefFreeEntryPtr Create(types::big_uint obj_number, types::ushort gen_number, types::big_uint next_free_object) {
        return make_deferred<XrefFreeEntry>(obj_number, gen_number, next_free_object);
    }

public:
    virtual Usage GetUsage(void) const noexcept override {
        return XrefEntryBase::Usage::Free;
    }

    types::big_uint GetNextFreeObjectNumber(void) const noexcept {
        return m_next_free_object;
    }

    void SetNextFreeObjectNumber(types::big_uint value) {
        m_next_free_object = value;
        IncrementVersion();
    }

private:
    types::big_uint m_next_free_object = 0;
};

class XrefUsedEntryBase : public XrefEntryBase, public IWeakReferenceable<XrefUsedEntryBase> {
public:
    XrefUsedEntryBase(types::big_uint obj_number, types::ushort gen_number);

public:
    ObjectPtr GetReference(void);
    void SetReference(ObjectPtr ref);
    void ReleaseReference(bool check_object_xref = true);

    virtual bool IsDirty(void) const override {
        if (m_version > 0) return true;
        if (HasReference() && _reference->IsDirty()) return true;
        return false;
    }

    // True if the entry currently holds a materialized object reference.
    // Lazily loaded entries report false until the object has been parsed
    // and released entries report false again afterwards.
    bool HasReference(void) const noexcept;

    ~XrefUsedEntryBase();

protected:
    // Empty while the entry holds no materialized object, see HasReference
    ObjectPtr _reference;

    // Protects concurrent access during lazy initialization of the entry reference
    std::unique_ptr<std::recursive_mutex> m_access_lock;

    virtual void Initialize(void) = 0;
};

class XrefUsedEntry : public XrefUsedEntryBase {
public:
    XrefUsedEntry(types::big_uint obj_number, types::ushort gen_number);
    XrefUsedEntry(types::big_uint obj_number, types::ushort gen_number, types::stream_offset offset);

public:
    virtual Usage GetUsage(void) const noexcept override {
        return XrefEntryBase::Usage::Used;
    }

    types::stream_offset GetOffset(void) const noexcept {
        return _offset;
    }

    // The offset records where the object is stored in the file, it is not a
    // change of the object. The writer sets it for every entry it writes, and an
    // incremental save of the written file then repeated every object:
    //   WriteEntry -> SetOffset -> IncrementVersion -> IsDirty
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/840
    void SetOffset(types::stream_offset value) noexcept {
        _offset = value;
    }

private:
    virtual void Initialize(void) override;
    types::stream_offset _offset = constant::BAD_OFFSET;
};

class XrefCompressedEntry : public XrefUsedEntryBase {
public:
    XrefCompressedEntry(types::big_uint obj_number, types::ushort gen_number);
    XrefCompressedEntry(types::big_uint obj_number, types::ushort gen_number, types::big_uint object_stream_number, types::size_type index);

public:
    virtual Usage GetUsage(void) const noexcept override {
        return XrefEntryBase::Usage::Compressed;
    }

    types::big_uint GetObjectStreamNumber(void) const noexcept {
        return _object_stream_number;
    }

    // The object stream number and the index record where the object is stored,
    // the same as the offset of a used entry, they are not a change of the object.
    // The writer renumbers the object streams of the entries it writes, and an
    // incremental save of the written file then repeated those objects:
    //   SquashTableSpace -> SetObjectStreamNumber -> IncrementVersion -> IsDirty
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/840
    void SetObjectStreamNumber(types::big_uint value) noexcept {
        _object_stream_number = value;
    }

    types::size_type GetIndex(void) const noexcept {
        return _index;
    }

    // Not a change of the object, see SetObjectStreamNumber
    void SetIndex(types::size_type value) noexcept {
        _index = value;
    }

private:
    virtual void Initialize(void) override;

    types::big_uint _object_stream_number = 0;
    types::size_type _index = 0;
};

inline bool operator==(const Deferred<syntax::XrefEntryBase>& left, const Deferred<syntax::XrefEntryBase>& right) {
    return *left == *right;
}

inline bool operator!=(const Deferred<syntax::XrefEntryBase>& left, const Deferred<syntax::XrefEntryBase>& right) {
    return *left != *right;
}

inline bool operator<(const Deferred<syntax::XrefEntryBase>& left, const Deferred<syntax::XrefEntryBase>& right) {
    return *left < *right;
}

} // syntax
} // vanillapdf

namespace std {

template <> struct hash<vanillapdf::syntax::XrefEntryBasePtr> {
    size_t operator()(const vanillapdf::syntax::XrefEntryBasePtr& entry) const;
};

} // std

#endif /* _XREF_ENTRY_H */
