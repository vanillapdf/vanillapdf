#include "precompiled.h"

#include "syntax/objects/mixed_array_object.h"
#include "syntax/utils/output_pointer.h"
#include "utils/streams/output_stream_interface.h"

#include "utils/streams/stream_utils.h"

namespace vanillapdf {
namespace syntax {

MixedArrayObject::MixedArrayObject() {
    m_access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());
}

MixedArrayObject::MixedArrayObject(const list_type& list) : _list(list) {
    m_access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());
    for (auto item : _list) {
        item->SetOwner(Object::GetWeakReference());
    }
}

MixedArrayObject::MixedArrayObject(const std::initializer_list<ContainableObjectPtr>& list) : _list(list) {
    m_access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());
    for (auto item : _list) {
        item->SetOwner(Object::GetWeakReference());
    }
}

MixedArrayObject::MixedArrayObject(const ContainableObject& other, list_type& list)
    : ContainableObject(other), _list(list) {
    m_access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());
    for (auto item : _list) {
        item->SetOwner(Object::GetWeakReference());
    }
}

MixedArrayObject::size_type MixedArrayObject::GetSize(void) const {
    ACCESS_LOCK_GUARD(m_access_lock);

    return _list.size();
}

ContainableObjectPtr MixedArrayObject::GetValue(size_type at) const {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (_list.size() <= at) {
        LOG_ERROR_AND_THROW(OutOfRangeException, "Index {} is outside of the array of size {}", at, _list.size());
    }

    return _list[at];
}

ContainableObjectPtr MixedArrayObject::GetValue(size_type at) {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (_list.size() <= at) {
        LOG_ERROR_AND_THROW(OutOfRangeException, "Index {} is outside of the array of size {}", at, _list.size());
    }

    return _list[at];
}

void MixedArrayObject::SetFile(WeakReference<File> file) {
    ACCESS_LOCK_GUARD(m_access_lock);

    Object::SetFile(file);

    auto size = _list.size();
    for (decltype(size) i = 0; i < size; ++i) {
        auto item = _list[i];
        item->SetFile(file);
    }
}

void MixedArrayObject::SetInitialized(bool initialized) {
    ACCESS_LOCK_GUARD(m_access_lock);

    Versionable::SetInitialized(initialized);

    auto size = _list.size();
    for (decltype(size) i = 0; i < size; ++i) {
        auto item = _list[i];
        item->SetInitialized(initialized);
    }
}

bool MixedArrayObject::IsDirty() const {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (m_version > 0) return true;
    for (const auto& item : _list) {
        if (item->IsDirty()) return true;
    }
    return false;
}

MixedArrayObject* MixedArrayObject::Clone(void) const {
    std::unique_ptr<MixedArrayObject> result(pdf_new MixedArrayObject());

    ACCESS_LOCK_GUARD(m_access_lock);

    for (auto item : _list) {
        auto cloned = ObjectUtils::Clone<ContainableObjectPtr>(item);
        result->Append(cloned);
    }

    CloneBaseProperties(result.get());
    return result.release();
}

void MixedArrayObject::Append(ContainableObjectPtr value) {
    ACCESS_LOCK_GUARD(m_access_lock);

    _list.push_back(value);
    value->SetOwner(Object::GetWeakReference());
    IncrementVersion();
}

void MixedArrayObject::Insert(size_type at, ContainableObjectPtr value) {
    ACCESS_LOCK_GUARD(m_access_lock);

    // Inserting at the size appends the value
    if (_list.size() < at) {
        LOG_ERROR_AND_THROW(OutOfRangeException, "Index {} is outside of the array of size {}", at, _list.size());
    }

    _list.insert(_list.begin() + at, value);
    value->SetOwner(Object::GetWeakReference());
    IncrementVersion();
}

bool MixedArrayObject::Remove(size_type at) {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (_list.size() <= at) {
        return false;
    }

    auto item = _list.begin() + at;

    (*item)->ClearOwner();
    _list.erase(item);
    IncrementVersion();

    return true;
}

void MixedArrayObject::Clear() {
    ACCESS_LOCK_GUARD(m_access_lock);

    for (auto& item : _list) {
        item->ClearOwner();
    }

    _list.clear();
    IncrementVersion();
}

void MixedArrayObject::SetValue(size_type at, ContainableObjectPtr value) {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (_list.size() <= at) {
        LOG_ERROR_AND_THROW(OutOfRangeException, "Index {} is outside of the array of size {}", at, _list.size());
    }

    _list[at] = value;

    value->SetOwner(Object::GetWeakReference());
    IncrementVersion();
}

// stl compatibility
void MixedArrayObject::push_back(ContainableObjectPtr value) {
    ACCESS_LOCK_GUARD(m_access_lock);

    _list.push_back(value);
    IncrementVersion();
}

std::string MixedArrayObject::ToString(void) const {
    ACCESS_LOCK_GUARD(m_access_lock);

    auto stream = StreamUtils::InputOutputStreamFromMemory();
    stream->Write("[");
    bool first = true;
    for (auto item : _list) {
        if (!first) {
            stream->Write(WhiteSpace::SPACE);
        }
        stream->Write(item->ToString());
        first = false;
    }

    stream->Write("]");
    return stream->ToString();
}

void MixedArrayObject::ToPdfStreamInternal(IOutputStreamPtr output) const {
    ACCESS_LOCK_GUARD(m_access_lock);

    output << "[";
    bool first = true;
    for (auto item : _list) {
        output << (first ? "" : " ");
        item->ToPdfStream(output);
        first = false;
    }

    output << "]";
}

void MixedArrayObject::ToPdfStreamUpdateOffset(IOutputStreamPtr output) {
    ACCESS_LOCK_GUARD(m_access_lock);

    UpdateOffset(output);

    // If the object contains attribute, that controls it's serialization
    if (HasOverrideAttribute()) {
        auto override_attribute = GetOverrideAttribute();
        output->Write(override_attribute);
        return;
    }

    output << "[";
    bool first = true;
    for (auto item : _list) {
        output << (first ? "" : " ");
        item->ToPdfStreamUpdateOffset(output);
        first = false;
    }

    output << "]";
}

size_t MixedArrayObject::Hash() const {
    ACCESS_LOCK_GUARD(m_access_lock);

    // FNV-1a combine: element order matters for arrays (e.g. [842 595] vs [595 842])
    size_t result = constant::FNV1A_OFFSET_BASIS;
    for (auto item : _list) {
        result ^= item->Hash();
        result *= constant::FNV1A_PRIME;
    }

    return result;
}

bool MixedArrayObject::TryGetValue(size_type at, OutputContainableObjectPtr& result) const {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (_list.size() <= at) {
        return false;
    }

    result = _list[at];
    return true;
}

bool MixedArrayObject::Equals(ObjectPtr other) const {
    if (!ObjectUtils::IsType<MixedArrayObjectPtr>(other)) {
        return false;
    }

    auto other_obj = ObjectUtils::ConvertTo<MixedArrayObjectPtr>(other);

    // Do not hold the lock of this array while the other array takes its lock.
    // Each call takes only the lock of its own array, and releases it before the next call.
    // Two arrays compared in opposite order would take the locks in opposite order:
    //   thread 1: lock A -> lock B
    //   thread 2: lock B -> lock A
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/250
    auto first_size = GetSize();
    auto second_size = other_obj->GetSize();
    if (first_size != second_size) {
        return false;
    }

    for (size_type i = 0; i < first_size; ++i) {

        // Another thread can remove items between the calls.
        // A missing item means that the arrays are different.
        OutputContainableObjectPtr first_found;
        OutputContainableObjectPtr second_found;
        bool first_contains = TryGetValue(i, first_found);
        bool second_contains = other_obj->TryGetValue(i, second_found);
        if (!first_contains || !second_contains) {
            return false;
        }

        ContainableObjectPtr first_obj = *first_found;
        ContainableObjectPtr second_obj = *second_found;
        if (!first_obj->Equals(second_obj)) {
            return false;
        }
    }

    return true;
}

} // syntax
} // vanillapdf
