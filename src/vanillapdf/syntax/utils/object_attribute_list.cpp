#include "precompiled.h"

#include "syntax/utils/object_attribute_list.h"
#include "syntax/exceptions/syntax_exceptions.h"

namespace vanillapdf {
namespace syntax {

std::shared_ptr<AttributeList::map_type> AttributeList::GetAttributes() const {
    if (!m_attributes) {
        m_attributes = std::make_shared<map_type>();
    }

    return m_attributes;
}

bool AttributeList::Empty(void) const {

    // Does not create the map, unlike GetAttributes
    return (!m_attributes || m_attributes->empty());
}

bool AttributeList::Contains(BaseAttribute::Type type) const {
    // Optimization:
    // The unordered map allocates 16 empty entries,
    // but most of the object do not contain any attributes at all
    if (!m_attributes) {
        return false;
    }

    return (GetAttributes()->find(type) != GetAttributes()->end());
}

void AttributeList::Add(BaseAttributePtr attribute, bool overwrite /*= false*/) {

    auto attribute_type = attribute->GetType();
    if (!overwrite && Contains(attribute_type)) {
        LOG_ERROR_AND_THROW(DuplicateKeyException, "An attribute of type {} was already present in the attribute list", static_cast<int>(attribute_type));
    }

    GetAttributes()->insert({ attribute_type , attribute });
}

bool AttributeList::Remove(BaseAttribute::Type type) {

    assert(m_attributes && "Trying to remove key from empty collection");

    auto found = GetAttributes()->find(type);
    if (found == GetAttributes()->end()) {
        return false;
    }

    GetAttributes()->erase(found);
    return true;
}

BaseAttributePtr AttributeList::Get(BaseAttribute::Type type) const {

    // Do not create the map for a lookup, unlike GetAttributes
    if (!m_attributes) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Attribute with key {} was not found in the list", static_cast<int>(type));
    }

    auto found = m_attributes->find(type);
    if (found == m_attributes->end()) {
        LOG_ERROR_AND_THROW(ObjectMissingException, "Attribute with key {} was not found in the list", static_cast<int>(type));
    }

    return found->second;
}

void AttributeList::Clear() {
    GetAttributes()->clear();
}

AttributeList::iterator AttributeList::begin() {
    return GetAttributes()->begin();
}

AttributeList::const_iterator AttributeList::begin() const {
    return GetAttributes()->begin();
}

AttributeList::iterator AttributeList::end() {
    return GetAttributes()->end();
}

AttributeList::const_iterator AttributeList::end() const {
    return GetAttributes()->end();
}

} // syntax
} // vanillapdf
