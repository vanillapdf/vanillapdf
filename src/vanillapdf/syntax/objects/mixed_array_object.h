#ifndef _MIXED_ARRAY_OBJECT_H
#define _MIXED_ARRAY_OBJECT_H

#include "syntax/utils/syntax_fwd.h"
#include "syntax/objects/containable.h"

#include <mutex>
#include <vector>

namespace vanillapdf {
namespace syntax {

class MixedArrayObject : public ContainableObject {
public:
    typedef std::vector<ContainableObjectPtr> list_type;
    typedef list_type::value_type value_type;
    typedef list_type::size_type size_type;
    typedef list_type::iterator iterator;
    typedef list_type::const_iterator const_iterator;
    typedef list_type::reference reference;
    typedef list_type::const_reference const_reference;
    typedef list_type::difference_type difference_type;

public:
    MixedArrayObject();
    MixedArrayObject(const MixedArrayObject&) = delete;

    explicit MixedArrayObject(const list_type& list);
    explicit MixedArrayObject(const std::initializer_list<ContainableObjectPtr>& list);
    MixedArrayObject(const ContainableObject& other, list_type& list);

    virtual void SetFile(WeakReference<File> file) override;
    virtual void SetInitialized(bool initialized = true) override;

    virtual bool IsDirty() const override;

    virtual size_t Hash() const override;
    virtual MixedArrayObject* Clone(void) const override;
    virtual bool Equals(ObjectPtr other) const override;

    virtual Object::Type GetObjectType(void) const noexcept override { return Object::Type::Array; }
    size_type GetSize(void) const;
    const ContainableObjectPtr& operator[](size_type i) const { return _list[i]; }
    ContainableObjectPtr& operator[](size_type i) { return _list[i]; }
    ContainableObjectPtr GetValue(size_type at) const;
    ContainableObjectPtr GetValue(size_type at);
    void SetValue(size_type at, ContainableObjectPtr value);

    void Append(ContainableObjectPtr value);
    void Insert(size_type at, ContainableObjectPtr value);
    bool Remove(size_type at);
    void Clear();

    // stl compatibility
    void push_back(ContainableObjectPtr value);

    iterator begin() noexcept { return _list.begin(); }
    const_iterator begin() const noexcept { return _list.begin(); }
    iterator end() noexcept { return _list.end(); }
    const_iterator end() const noexcept { return _list.end(); }

    template <typename U>
    ArrayObjectPtr<U> Convert(std::function<U(const ContainableObjectPtr& obj)> f) const {
        return ArrayObjectPtr<U>(*this, f);
    }

    virtual std::string ToString(void) const override;
    virtual void ToPdfStreamInternal(IOutputStreamPtr output) const override;
    virtual void ToPdfStreamUpdateOffset(IOutputStreamPtr output) override;

    virtual ~MixedArrayObject() = default;

protected:
    list_type _list;
    std::unique_ptr<std::recursive_mutex> m_access_lock;

private:
    // Copies the items under the lock of the array. The copy holds the
    // items as they were at one moment, and it can be read without the lock.
    list_type CopyEntries(void) const;
};

} // syntax
} // vanillapdf

#endif /* _MIXED_ARRAY_OBJECT_H */
