#include "precompiled.h"

#include "syntax/objects/indirect_reference_object.h"

#include "syntax/files/file.h"

#include "syntax/exceptions/syntax_exceptions.h"

namespace vanillapdf {
namespace syntax {

IndirectReferenceObject::IndirectReferenceObject(ObjectPtr obj) {
    SetReferencedObject(obj);
}

IndirectReferenceObject::IndirectReferenceObject(types::big_uint obj, types::ushort gen)
    : m_reference_object_number(obj), m_reference_generation_number(gen) {
}

types::big_uint IndirectReferenceObject::GetReferencedObjectNumber() const {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (IsReferenceInitialized()) {
        auto referenced_object = GetReferencedObject();
        return referenced_object->GetObjectNumber();
    }

    // Use the backup number for uninitialized references
    return m_reference_object_number;
}

types::ushort IndirectReferenceObject::GetReferencedGenerationNumber() const {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (IsReferenceInitialized()) {
        auto referenced_object = GetReferencedObject();
        return referenced_object->GetGenerationNumber();
    }

    // Use the backup number for uninitialized references
    return m_reference_generation_number;
}

void IndirectReferenceObject::SetReferencedObjectNumber(types::big_uint value) {
    ACCESS_LOCK_GUARD(m_access_lock);

    m_reference_object_number = value;
    m_reference.Reset();

    IncrementVersion();
}

void IndirectReferenceObject::SetReferencedGenerationNumber(types::ushort value) {
    ACCESS_LOCK_GUARD(m_access_lock);

    m_reference_generation_number = value;
    m_reference.Reset();

    IncrementVersion();
}

bool IndirectReferenceObject::IsReferenceInitialized(void) const {
    ACCESS_LOCK_GUARD(m_access_lock);

    bool active = (!m_reference.IsEmpty() && m_reference.IsActive());
    if (!active) {
        return false;
    }

    // Null reference does not count as active.
    //
    // Check the type of the cached object itself. ObjectUtils::IsType follows
    // a reference, and an indirect object can hold a reference to another
    // object. The check then went through the rest of the chain again:
    //   IsReferenceInitialized -> IsType -> GetReferencedObject -> IsReferenceInitialized -> ...
    // which took exponential time for a chain, and never ended for a loop.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/830
    auto referenced_object = m_reference.GetReference();
    return (referenced_object->GetObjectType() != Object::Type::Null);
}

//bool IndirectReferenceObject::IsCyclicReference(ObjectPtr object, std::map<ObjectPtr, bool>& visited) const {
//	// We have found the cycle
//	if (Identity(object)) {
//		return true;
//	}
//
//	bool already_visited = visited[object];
//	if (already_visited) {
//		return false;
//	}
//
//	// Mark current object as visited
//	visited[object] = true;
//
//	//if (ObjectUtils::IsType<IndirectReferenceObjectPtr>(object)) {
//	//	return false;
//	//}
//
//	if (ObjectUtils::IsType<DictionaryObjectPtr>(object)) {
//		auto referenced_dictionary = ObjectUtils::ConvertTo<DictionaryObjectPtr>(object);
//		for (auto item : referenced_dictionary) {
//			if (IsCyclicReference(item.second, visited)) {
//				return true;
//			}
//		}
//
//		return false;
//	}
//
//	if (ObjectUtils::IsType<MixedArrayObjectPtr>(object)) {
//		auto referenced_array = ObjectUtils::ConvertTo<MixedArrayObjectPtr>(object);
//		for (auto item : referenced_array) {
//			if (IsCyclicReference(item, visited)) {
//				return true;
//			}
//		}
//
//		return false;
//	}
//
//	return false;
//}

size_t IndirectReferenceObject::Hash() const {
    auto referenced_id = GetReferencedId();

    std::hash<decltype(referenced_id.obj_number)> obj_hasher;
    std::hash<decltype(referenced_id.gen_number)> gen_hasher;

    return obj_hasher(referenced_id.obj_number) ^ gen_hasher(referenced_id.gen_number);
}

void IndirectReferenceObject::SetReferencedObject(ObjectPtr obj) {

    ACCESS_LOCK_GUARD(m_access_lock);

    // Reference shall be indirect object or null
    bool indirect_or_null = (obj->IsIndirect() || ObjectUtils::IsType<NullObjectPtr>(obj));

    if (!indirect_or_null) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Indirect reference must point to indirect object");
    }

    if (obj->IsIndirect()) {
        m_reference_object_number = obj->GetObjectNumber();
        m_reference_generation_number = obj->GetGenerationNumber();
    }

    m_reference = obj->GetWeakReference();
    IncrementVersion();
}

ObjectPtr IndirectReferenceObject::GetReferencedObject() const {
    std::unique_lock<std::recursive_mutex> lock(*m_access_lock);

    if (IsReferenceInitialized()) {
        return m_reference.GetReference();
    }

    if (!m_file.IsActive()) {
        throw FileDisposedException();
    }

    auto locked_file = m_file.GetReference();
    auto obj_number = m_reference_object_number;
    auto gen_number = m_reference_generation_number;

    // Release M2 before file I/O to avoid the M2->M0 lock-order inversion:
    // parsing holds M0 while calling SetFile() which acquires M2 on new objects.
    lock.unlock();
    auto new_reference = locked_file->GetIndirectObject(obj_number, gen_number);
    lock.lock();

    if (!IsReferenceInitialized()) {
        m_reference = new_reference->GetWeakReference();
    }

    return new_reference;
}

IndirectReferenceId IndirectReferenceObject::GetReferencedId() const {
    ACCESS_LOCK_GUARD(m_access_lock);

    // Read both numbers under one lock, so that a concurrent change of the reference cannot mix them
    auto object_number = GetReferencedObjectNumber();
    auto generation_number = GetReferencedGenerationNumber();

    return IndirectReferenceId(object_number, generation_number);
}

bool IndirectReferenceObject::Equals(const IndirectReferenceObject& other) const {

    // Do not hold the lock of this reference while the other reference takes its lock.
    // GetReferencedId takes only the lock of its own reference, and releases it before it returns.
    // Two references compared in opposite order would take the locks in opposite order:
    //   thread 1: lock A -> lock B
    //   thread 2: lock B -> lock A
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/250
    auto referenced_id = GetReferencedId();
    auto other_referenced_id = other.GetReferencedId();

    return (referenced_id == other_referenced_id);
}

bool IndirectReferenceObject::operator<(const IndirectReferenceObject& other) const {

    // Do not hold the lock of this reference while the other reference takes its lock.
    // See Equals.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/250
    auto referenced_id = GetReferencedId();
    auto other_referenced_id = other.GetReferencedId();

    return (referenced_id < other_referenced_id);
}

void IndirectReferenceObject::ToPdfStreamInternal(IOutputStreamPtr output) const {
    auto referenced_id = GetReferencedId();
    output << std::to_string(referenced_id.obj_number) << " " << std::to_string(referenced_id.gen_number) << " R";
}

bool IndirectReferenceObject::Equals(ObjectPtr other) const {
    if (!ObjectUtils::IsType<IndirectReferenceObjectPtr>(other)) {
        return false;
    }

    auto other_obj = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(other);
    return Equals(*other_obj);
}

IndirectReferenceObject* IndirectReferenceObject::Clone(void) const {
    std::unique_ptr<IndirectReferenceObject> result(pdf_new IndirectReferenceObject());

    ACCESS_LOCK_GUARD(m_access_lock);

    auto object_number = GetReferencedObjectNumber();
    auto generation_number = GetReferencedGenerationNumber();

    result->SetReferencedObjectNumber(object_number);
    result->SetReferencedGenerationNumber(generation_number);

    CloneBaseProperties(result.get());

    return result.release();
}

} // syntax
} // vanillapdf
