#ifndef _XREF_H
#define _XREF_H

#include "syntax/utils/syntax_fwd.h"
#include "syntax/files/xref_entry.h"
#include "utils/streams/output_stream_interface.h"

#include <unordered_map>

namespace vanillapdf {
namespace syntax {

class XrefBase : public Versionable {
public:

    using map_type = std::unordered_map<types::big_uint, XrefEntryBasePtr>;

    typedef map_type::value_type value_type;
    typedef map_type::iterator iterator;
    typedef map_type::const_iterator const_iterator;
    typedef map_type::size_type size_type;
    typedef map_type::reference reference;
    typedef map_type::const_reference const_reference;
    typedef map_type::difference_type difference_type;

public:
    class Iterator : public BaseIterator<map_type::const_iterator> {
    public:
        using BaseIterator<map_type::const_iterator>::BaseIterator;

        XrefEntryBasePtr Value() const { return m_current->second; }
        XrefEntryBasePtr operator*() { return m_current->second; }

        const Iterator& operator++() {
            ++BaseIterator<map_type::const_iterator>::m_current;
            return *this;
        }

        const Iterator operator++(int) {
            Iterator temp(BaseIterator<map_type::const_iterator>::m_current, BaseIterator<map_type::const_iterator>::m_invalid);
            ++BaseIterator<map_type::const_iterator>::m_current;
            return temp;
        }
    };

    using IteratorPtr = DeferredIterator<Iterator>;

public:
    enum class Type {
        Undefined = 0,
        Table,
        Stream,
        Virtual
    };

    virtual void SetFile(WeakReference<File>file) noexcept = 0;
    virtual WeakReference<File> GetFile() const noexcept = 0;

    virtual DictionaryObjectPtr GetTrailerDictionary(void) const = 0;
    virtual void SetTrailerDictionary(DictionaryObjectPtr dictionary) = 0;

    virtual types::stream_offset GetOffset() const = 0;
    virtual void SetOffset(types::stream_offset offset) = 0;

    types::stream_offset GetLastXrefOffset() const noexcept { return _last_xref_offset; }
    void SetLastXrefOffset(types::stream_offset offset) noexcept { _last_xref_offset = offset; }

    virtual bool IsDirty(void) const = 0;
    virtual void SetDirty(bool dirty = true) noexcept = 0;

    IteratorPtr Begin(void) const { return make_deferred_iterator<Iterator>(_entries.begin(), _entries.end()); }
    IteratorPtr End(void) const { return make_deferred_iterator<Iterator>(_entries.end(), _entries.end()); }

    virtual void Add(XrefEntryBasePtr entry);
    bool Remove(types::big_uint obj_number);
    types::size_type GetSize(void) const noexcept;
    virtual XrefEntryBasePtr Find(types::big_uint obj_number) const;
    virtual bool TryFind(types::big_uint obj_number, OutputXrefEntryBasePtr& result) const;
    virtual bool Contains(types::big_uint obj_number) const;
    std::vector<XrefEntryBasePtr> Entries(void) const;
    void Clear(void) noexcept;

    // Re-key the entries whose object number changed after their object was parsed.
    // Iterators to the other entries stay valid.
    // Returns true when an entry was re-keyed.
    bool RebuildIndex(void);

    template <typename T>
    T FindAs(types::big_uint obj_number) const {
        auto found = Find(obj_number);
        return ConvertUtils<XrefEntryBasePtr>::ConvertTo<T>(found);
    }

    virtual Type GetType(void) const noexcept = 0;
    virtual ~XrefBase() = default;

    // stl compatibility
    iterator begin();
    const_iterator begin() const;

    iterator end();
    const_iterator end() const;

    iterator erase(const_iterator pos);

protected:
    map_type _entries;
    types::stream_offset _last_xref_offset = constant::BAD_OFFSET;
};

class XrefStream : public XrefBase {
public:
    virtual Type GetType(void) const noexcept override {
        return XrefBase::Type::Stream;
    }

    virtual void SetFile(WeakReference<File> file) noexcept override;
    virtual WeakReference<File> GetFile() const noexcept override;

    virtual types::stream_offset GetOffset() const override;
    virtual void SetOffset(types::stream_offset offset) override;

    virtual bool IsDirty(void) const override;
    virtual void SetDirty(bool dirty = true) noexcept override;

    virtual DictionaryObjectPtr GetTrailerDictionary(void) const override;
    virtual void SetTrailerDictionary(DictionaryObjectPtr dictionary) override;

    StreamObjectPtr GetStreamObject(void) const;
    void SetStreamObject(StreamObjectPtr stream);

    void RecalculateContent();

    ~XrefStream() = default;

private:
    StreamObjectPtr _stream;

    void WriteValue(IOutputStream& dest, types::big_uint value, int64_t width);
};

class XrefTable : public XrefBase {
public:
    virtual Type GetType(void) const noexcept override {
        return XrefBase::Type::Table;
    }

    virtual void SetFile(WeakReference<File> file) noexcept override { _file = file; }
    virtual WeakReference<File> GetFile() const noexcept override { return _file; }

    virtual types::stream_offset GetOffset() const override { return _offset; }
    virtual void SetOffset(types::stream_offset offset) override { _offset = offset; }

    virtual bool IsDirty(void) const noexcept override { return m_version > 0; }
    virtual void SetDirty(bool dirty = true) noexcept override {
        m_version.store(dirty ? 1 : 0, std::memory_order_relaxed);
    }

    virtual void Add(XrefEntryBasePtr entry) override;
    virtual XrefEntryBasePtr Find(types::big_uint obj_number) const override;
    virtual bool TryFind(types::big_uint obj_number, OutputXrefEntryBasePtr& result) const override;
    virtual bool Contains(types::big_uint obj_number) const override;

    virtual DictionaryObjectPtr GetTrailerDictionary(void) const override;
    virtual void SetTrailerDictionary(DictionaryObjectPtr dictionary) override;

    bool HasHybridStream(void) const;
    XrefStreamPtr GetHybridStream(void) const;
    void SetHybridStream(XrefStreamPtr stream);

private:
    WeakReference<File> _file;
    XrefStreamPtr m_xref_stm;
    DictionaryObjectPtr m_trailer_dictionary;

    types::stream_offset _offset = constant::BAD_OFFSET;
};

class XrefVirtualTable : public XrefBase {
public:
    virtual Type GetType(void) const noexcept override {
        return XrefBase::Type::Virtual;
    }

    virtual void SetFile(WeakReference<File> file) noexcept override { _file = file; }
    virtual WeakReference<File> GetFile() const noexcept override { return _file; }

    virtual types::stream_offset GetOffset() const override { return _offset; }
    virtual void SetOffset(types::stream_offset offset) override { _offset = offset; }

    virtual bool IsDirty(void) const noexcept override { return m_version > 0; }
    virtual void SetDirty(bool dirty = true) noexcept override {
        m_version.store(dirty ? 1 : 0, std::memory_order_relaxed);
    }

    virtual DictionaryObjectPtr GetTrailerDictionary(void) const override { return m_trailer_dictionary; }
    virtual void SetTrailerDictionary(DictionaryObjectPtr dictionary) override { m_trailer_dictionary = dictionary; }

private:
    WeakReference<File> _file;
    DictionaryObjectPtr m_trailer_dictionary;

    types::stream_offset _offset = constant::BAD_OFFSET;
};

} // syntax
} // vanillapdf

#endif /* _XREF_H */
