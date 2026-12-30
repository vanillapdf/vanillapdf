#ifndef _OBJECT_H
#define _OBJECT_H

#include "syntax/utils/syntax_fwd.h"
#include "syntax/utils/object_attribute_list.h"

#include "utils/constants.h"
#include "utils/unknown_interface.h"
#include "utils/versionable.h"

#include <memory>
#include <string>

namespace vanillapdf {
namespace syntax {

class Object : public Versionable {
public:
    enum class Type {
        Undefined = 0,
        Null,
        Array,
        Boolean,
        Dictionary,
        Integer,
        Name,
        Real,
        Stream,
        String,
        IndirectReference
    };

    static const char* TypeName(Type type);

public:
    Object() = default;

    // The copy gets its own attribute list. The implicit copy would share
    // the list with the source and create it there, when it does not exist.
    // The name constants are copied concurrently from many threads,
    // so the copy must not change the source.
    Object(const Object& other);
    Object& operator=(const Object& other);

public:
    virtual Type GetObjectType(void) const noexcept = 0;
    virtual std::string ToString(void) const { return ToPdf(); }
    virtual std::string ToPdf(void) const;
    virtual void ToPdfStream(IOutputStreamPtr output) const;
    virtual void ToPdfStreamInternal(IOutputStreamPtr output) const = 0;
    virtual void ToPdfStreamUpdateOffset(IOutputStreamPtr output);
    virtual void UpdateOffset(IOutputStreamPtr output);

protected:
    bool HasOverrideAttribute() const;
    std::string GetOverrideAttribute() const;

public:
    bool IsIndirect(void) const;
    void SetXrefEntry(XrefUsedEntryBasePtr entry);
    WeakReference<XrefUsedEntryBase> GetXrefEntry() const;
    void ClearXrefEntry(bool check_xref_reference);

    virtual bool IsDirty(void) const { return m_version > 0; }
    void SetDirty(bool dirty = true) noexcept {
        m_version.store(dirty ? 1 : 0, std::memory_order_relaxed);
    }

    bool IsEncryptionExempted() const;
    void SetEncryptionExempted(bool exempted = true) noexcept { m_encryption_exempted = exempted; }

    void SetOffset(types::stream_offset offset) noexcept { m_offset = offset; }
    types::stream_offset GetOffset() const noexcept { return m_offset; }

    types::big_uint GetObjectNumber() const;
    types::ushort GetGenerationNumber() const;

    types::big_uint GetRootObjectNumber() const;
    types::ushort GetRootGenerationNumber() const;

    void SetOwner(WeakReference<Object> owner) noexcept { m_owner = owner; }
    WeakReference<Object> GetOwner() const noexcept { return m_owner; }
    void ClearOwner() noexcept { m_owner.Reset(); }
    bool HasOwner() const noexcept;

    virtual void SetFile(WeakReference<File> file) { m_file = file; }
    WeakReference<File> GetFile() const noexcept { return m_file; }

    void AddAttribute(BaseAttributePtr attribute);
    bool RemoveAttribute(BaseAttribute::Type type);
    bool ContainsAttribute(BaseAttribute::Type type) const;
    BaseAttributePtr GetAttribute(BaseAttribute::Type type) const;
    AttributeListPtr GetAttributeList() const;

    template <typename T>
    T GetAttributeAs(BaseAttribute::Type type) {
        auto attribute = GetAttribute(type);
        return ConvertUtils<BaseAttributePtr>::ConvertTo<T>(attribute);
    }

    bool Identity(ObjectPtr other) const;

    // Same interface as IWeakReferenceable<Object>, which Object used to derive from
    WeakReference<Object> GetWeakReference() {

        // Created on the first call and shared by every weak reference to this object
        auto counter = m_weak_reference_counter.GetCounter();

        // The counter is deactivated when this object is destroyed,
        // and every weak reference created here then reports inactive
        return WeakReference<Object>(this, counter);
    }

    virtual size_t Hash() const = 0;
    virtual bool Equals(ObjectPtr other) const = 0;

    // Returns a new object with a reference count of 0. The caller takes it into a Deferred.
    //
    // Every clone is clean and not initialized, whatever its type. Changes made
    // while the clone is built are not recorded. The owner initializes it once
    // it is complete, the same as the parser does with a parsed object:
    //   Clone (clean, not initialized) -> build -> SetInitialized -> changes recorded
    // Implementations call CloneBaseProperties, and never initialize the clone.
    //
    // Implementations hold the new object in a std::unique_ptr until they return it.
    // A Deferred created without a reference (add_ref = false) does not own the object:
    // if the clone throws, its destructor decrements the count from 0, and the object leaks.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/724
    virtual Object* Clone(void) const = 0;

    // Raw pointer, because at this point the smart pointer may not be constructed
    // When cloning an object, it's reference counter must be zero
    void CloneBaseProperties(Object* other) const;

private:
    void CloneAttributes(Object* other) const;

protected:
    WeakReference<File> m_file;
    types::stream_offset m_offset = constant::BAD_OFFSET;
    WeakReference<XrefUsedEntryBase> m_entry;
    WeakReference<Object> m_owner;

    bool m_encryption_exempted = false;

    AttributeListPtr m_attributes;

private:
    // A member instead of the IWeakReferenceable base, see WeakReferenceCounterHolder
    WeakReferenceCounterHolder m_weak_reference_counter;
};

class ObjectPtr : public Deferred<Object> {
    using Deferred<Object>::Deferred;

public:
    ObjectPtr();
    ObjectPtr(Deferred<Object> value);
};

} // syntax

bool operator==(const syntax::ObjectPtr& left, const syntax::ObjectPtr& right);
bool operator!=(const syntax::ObjectPtr& left, const syntax::ObjectPtr& right);
bool operator<(const syntax::ObjectPtr& left, const syntax::ObjectPtr& right);

} // vanillapdf

namespace std {

template <> struct hash<vanillapdf::syntax::ObjectPtr> {
    size_t operator()(const vanillapdf::syntax::ObjectPtr& x) const {
        return x->Hash();
    }
};

} // std

#endif /* _OBJECT_H */
