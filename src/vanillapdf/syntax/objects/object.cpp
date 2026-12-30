#include "precompiled.h"
#include "syntax/objects/object.h"
#include "syntax/files/xref.h"

#include "syntax/exceptions/syntax_exceptions.h"

#include "utils/streams/output_stream.h"
#include "utils/streams/memory_buffer_output_stream.h"

#include "syntax/utils/base_object_attribute.h"
#include "syntax/utils/serialization_override_object_attribute.h"

#include <cassert>

namespace vanillapdf {
namespace syntax {

ObjectPtr::ObjectPtr() : Deferred<Object>(NullObject::GetInstance()) {
}

ObjectPtr::ObjectPtr(Deferred<Object> value) : Deferred<Object>(value) {

}

Object::Object(const Object& other)
    : Versionable(other),
    m_file(other.m_file),
    m_offset(other.m_offset),
    m_entry(other.m_entry),
    m_owner(other.m_owner),
    m_encryption_exempted(other.m_encryption_exempted),
    m_weak_reference_counter(other.m_weak_reference_counter) {
    other.CloneAttributes(this);
}

Object& Object::operator=(const Object& other) {
    if (this == &other) {
        return *this;
    }

    Versionable::operator=(other);

    m_file = other.m_file;
    m_offset = other.m_offset;
    m_entry = other.m_entry;
    m_owner = other.m_owner;
    m_encryption_exempted = other.m_encryption_exempted;
    m_weak_reference_counter = other.m_weak_reference_counter;

    // The attributes of this object are replaced by copies of the other attributes
    m_attributes.reset();
    other.CloneAttributes(this);

    return *this;
}

bool Object::HasOverrideAttribute() const {
    return ContainsAttribute(BaseAttribute::Type::SerializationOverride);
}

std::string Object::GetOverrideAttribute() const {
    // This was first introduced with the digital signatures support
    // Whole file first has to be written, and at the end the byte range
    // and signature value will be updated. Since we don't know the values
    // we can either write the file multiple times OR we leave some space
    // for the the values, when we later update them.

    auto base_attribute = GetAttribute(BaseAttribute::Type::SerializationOverride);
    auto override_attribute = ConvertUtils<decltype(base_attribute)>::ConvertTo<SerializationOverrideAttributePtr>(base_attribute);
    return override_attribute->GetValue();
}

std::string Object::ToPdf(void) const {

    // If the object contains attribute, that controls it's serialization
    if (HasOverrideAttribute()) {
        return GetOverrideAttribute();
    }

    /*
    * Moving from stringstream to fmt::memory_buffer.
    * We have made a custom implementation with stream-like interface backed by fmt::memory_buffer.
    * stringstream is quite heavy, locale dependent monster, that has it's place for many other use-cases.
    * In our use case all the data are pre-formatted and we only need a buffer to hold them.
    * We have also done the benchmarking due-dilligence, so this statement is based on solid data evidence.
    * 
    * std::stringstream
    * ------------------------------------------------------------------------------------------
    * Benchmark                                                Time             CPU   Iterations
    * ------------------------------------------------------------------------------------------
    * BM_RealObjectToPdf/no_precision                       1174 ns         1172 ns       746667
    * BM_RealObjectToPdf/int_precision                      1117 ns         1116 ns       560000
    * BM_HexadecimalStringObjectToPdf/string_empty          1526 ns         1535 ns       448000
    * BM_HexadecimalStringObjectToPdf/string_unpaired       1691 ns         1688 ns       407273
    * BM_HexadecimalStringObjectToPdf/string_values         1833 ns         1842 ns       373333
    * BM_LiteralStringObjectToPdf/string_empty              2212 ns         2197 ns       298667
    * BM_LiteralStringObjectToPdf/string_basic              4259 ns         4332 ns       165926
    * BM_LiteralStringObjectToPdf/string_octal              4684 ns         4708 ns       149333
    * BM_NameObjectToPdf/string_empty                       1435 ns         1444 ns       497778
    * BM_NameObjectToPdf/string_basic                       2281 ns         2302 ns       298667
    * BM_NameObjectToPdf/string_hexadecimal                 2558 ns         2550 ns       263529
    * 
    * fmt::memory_buffer
    * ------------------------------------------------------------------------------------------
    * Benchmark                                                Time             CPU   Iterations
    * ------------------------------------------------------------------------------------------
    * BM_RealObjectToPdf/no_precision                        658 ns          642 ns      1120000
    * BM_RealObjectToPdf/int_precision                       683 ns          684 ns      1120000
    * BM_HexadecimalStringObjectToPdf/string_empty          1188 ns         1172 ns       560000
    * BM_HexadecimalStringObjectToPdf/string_unpaired       1356 ns         1350 ns       497778
    * BM_HexadecimalStringObjectToPdf/string_values         1483 ns         1465 ns       448000
    * BM_LiteralStringObjectToPdf/string_empty              1849 ns         1800 ns       373333
    * BM_LiteralStringObjectToPdf/string_basic              3928 ns         3924 ns       179200
    * BM_LiteralStringObjectToPdf/string_octal              4183 ns         4143 ns       165926
    * BM_NameObjectToPdf/string_empty                       1036 ns         1025 ns       640000
    * BM_NameObjectToPdf/string_basic                       1913 ns         1883 ns       373333
    * BM_NameObjectToPdf/string_hexadecimal                 2229 ns         2197 ns       320000
    */

    auto output_stream = make_deferred<MemoryBufferOutputStream>();
    ToPdfStream(output_stream);
    return output_stream->ToString();
}

void Object::ToPdfStream(IOutputStreamPtr output) const {

    // If the object contains attribute, that controls it's serialization
    if (HasOverrideAttribute()) {
        auto override_attribute = GetOverrideAttribute();
        output->Write(override_attribute);
        return;
    }

    ToPdfStreamInternal(output);
}

void Object::ToPdfStreamUpdateOffset(IOutputStreamPtr output) {
    UpdateOffset(output);
    ToPdfStream(output);
}

void Object::UpdateOffset(IOutputStreamPtr output) {
    bool is_indirect = IsIndirect();
    if (!is_indirect) {
        auto new_offset = output->GetOutputPosition();
        SetOffset(new_offset);
    }
}

bool Object::IsIndirect(void) const {
    bool is_indirect = (!m_entry.IsEmpty() && m_entry.IsActive());
    if (is_indirect) {

        // Verify that the entry refers to this object
        auto entry = m_entry.GetReference();
        if (entry->HasReference()) {
            bool identity = Identity(entry->GetReference());
            assert(identity && "Indirect entry does not reference to this object"); UNUSED(identity);
        }
    }

    return is_indirect;
}

void Object::SetXrefEntry(XrefUsedEntryBasePtr entry) {
    // I have call explicit conversion to weak reference,
    // because it could be either XrefEntryBase or XrefUsedEntryBase
    m_entry = entry->IWeakReferenceable<XrefUsedEntryBase>::GetWeakReference();
}

WeakReference<XrefUsedEntryBase> Object::GetXrefEntry() const {
    return m_entry;
}

void Object::ClearXrefEntry(bool check_xref_reference) {
    if (check_xref_reference && !m_entry.IsEmpty() && m_entry.IsActive()) {

        // Verify that the entry refers to this object
        auto entry = m_entry.GetReference();
        if (entry->HasReference()) {
            assert(entry->GetReference()->Identity(this) && "Reference entry has changed");
            entry->ReleaseReference(false);
        }
    }

    m_entry.Reset();
}

bool Object::HasOwner() const noexcept {
    return (!m_owner.IsEmpty() && m_owner.IsActive());
}

types::big_uint Object::GetObjectNumber() const {

    // An indirect object inserted directly into a container is also owned,
    // and its own xref entry still determines the number
    if (IsIndirect()) {
        XrefEntryBasePtr entry = m_entry.GetReference();
        return entry->GetObjectNumber();
    }

    if (HasOwner()) {
        LOG_ERROR_AND_THROW(InvalidOperationException, "Object is not an indirect object, but is a composite of another object");
    }

    LOG_ERROR_AND_THROW(InvalidOperationException, "Object does not have assigned object number");
}

types::ushort Object::GetGenerationNumber() const {

    // An indirect object inserted directly into a container is also owned,
    // and its own xref entry still determines the number
    if (IsIndirect()) {
        XrefEntryBasePtr entry = m_entry.GetReference();
        return entry->GetGenerationNumber();
    }

    if (HasOwner()) {
        LOG_ERROR_AND_THROW(InvalidOperationException, "Object is not an indirect object, but is a composite of another object");
    }

    LOG_ERROR_AND_THROW(InvalidOperationException, "Object does not have assigned generation number");
}

types::big_uint Object::GetRootObjectNumber() const {

    bool is_indirect = IsIndirect();
    bool has_owner = HasOwner();

    assert(is_indirect || has_owner);
    assert(!(is_indirect && has_owner));

    if (is_indirect) {
        XrefEntryBasePtr entry = m_entry.GetReference();
        return entry->GetObjectNumber();
    }

    if (has_owner) {
        ObjectPtr owner = m_owner.GetReference();
        return owner->GetRootObjectNumber();
    }

    LOG_ERROR_AND_THROW(InvalidParameterException, "Object does not have assigned object number");
}

types::ushort Object::GetRootGenerationNumber() const {

    bool is_indirect = IsIndirect();
    bool has_owner = HasOwner();

    assert(is_indirect || has_owner);
    assert(!(is_indirect && has_owner));

    if (is_indirect) {
        XrefEntryBasePtr entry = m_entry.GetReference();
        return entry->GetGenerationNumber();
    }

    if (has_owner) {
        ObjectPtr owner = m_owner.GetReference();
        return owner->GetRootGenerationNumber();
    }

    LOG_ERROR_AND_THROW(InvalidParameterException, "Object does not have assigned generation number");
}

bool Object::IsEncryptionExempted() const {
    if (m_encryption_exempted) {
        return true;
    }

    if (HasOwner()) {
        ObjectPtr owner = m_owner.GetReference();
        return owner->IsEncryptionExempted();
    }

    return false;
}

const char* Object::TypeName(Type type) {
    // TODO this should be a single line solution using preprocessor

    switch (type) {
        case Type::Array:
            return "Array";
        case Type::Boolean:
            return "Boolean";
        case Type::Dictionary:
            return "Dictionary";
        case Type::Integer:
            return "Integer";
        case Type::Name:
            return "Name";
        case Type::Null:
            return "Null";
        case Type::Real:
            return "Real";
        case Type::Stream:
            return "Stream";
        case Type::String:
            return "String";
        case Type::IndirectReference:
            return "IndirectReference";
        default:

            // The name is used in log and exception messages, so it has to stay
            // a printable string even for values outside of the enumeration.

            return "Undefined";
    }
}

void Object::CloneBaseProperties(Object* other) const {
    assert(other != nullptr && "Invalid clone object parameter");
    if (other == nullptr) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Invalid clone object parameter");
    }

    // Every clone starts not initialized, see Object::Clone
    assert(!other->IsInitialized() && "A clone must not be initialized");

    other->SetFile(m_file);
    // A clone is a new object, it has no change of its own. Its owner records
    // the changes once it initializes the clone, the same as a parsed object.
    // The rule is the same for every type, see Object::Clone.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/840
    other->SetDirty(false);
    other->SetEncryptionExempted(m_encryption_exempted);

    CloneAttributes(other);
}

void Object::CloneAttributes(Object* other) const {

    // Reading the attribute list creates it on first access, without a lock.
    // Shared objects, such as the name constants, are cloned and copied
    // concurrently from many threads. Do not touch the list, when it is empty.
    if (m_attributes.empty() || m_attributes->Empty()) {
        return;
    }

    for (auto attribute : m_attributes) {
        auto new_attribute = attribute.second->Clone();
        other->AddAttribute(new_attribute);
    }
}

bool Object::Identity(ObjectPtr other) const {
    auto other_ptr = other.get();
    return (this == other_ptr);
}

void Object::AddAttribute(BaseAttributePtr attribute) {
    m_attributes->Add(attribute);
}
bool Object::RemoveAttribute(BaseAttribute::Type type) {
    return m_attributes->Remove(type);
}

bool Object::ContainsAttribute(BaseAttribute::Type type) const {

    // Do not create the attribute list, see CloneAttributes
    if (m_attributes.empty()) {
        return false;
    }

    return m_attributes->Contains(type);
}

BaseAttributePtr Object::GetAttribute(BaseAttribute::Type type) const {

    // Do not create the attribute list, see CloneAttributes
    // The exception is the same as for a missing key in AttributeList::Get
    if (m_attributes.empty()) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Attribute with key {} was not found in the list", static_cast<int>(type));
    }

    return m_attributes->Get(type);
}

AttributeListPtr Object::GetAttributeList() const {
    return m_attributes;
}

} // syntax

bool operator==(const syntax::ObjectPtr& left, const syntax::ObjectPtr& right) {
    return left->Equals(right);
}

bool operator!=(const syntax::ObjectPtr& left, const syntax::ObjectPtr& right) {
    return !left->Equals(right);
}

bool operator<(const syntax::ObjectPtr& left, const syntax::ObjectPtr& right) {
    return (left.get() < right.get());
}

} // vanillapdf
