#include "unittest.h"
#include "handle_guard.h"

namespace attributes {

TEST(ObjectAttributeList, CreateRelease) {

    HandleGuard<ObjectAttributeListHandle, ObjectAttributeList_Release> attribute_list;

    ASSERT_EQ(ObjectAttributeList_Create(attribute_list.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(attribute_list.get(), nullptr);
}

TEST(ObjectAttributeList, NullCheck) {
    EXPECT_NE(ObjectAttributeList_Create(nullptr), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(ObjectAttributeList_Release(nullptr), VANILLAPDF_ERROR_SUCCESS);
}

TEST(ObjectAttributeList, Clear) {

    HandleGuard<ObjectAttributeListHandle, ObjectAttributeList_Release> attribute_list;

    ASSERT_EQ(ObjectAttributeList_Create(attribute_list.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(attribute_list.get(), nullptr);

    EXPECT_EQ(ObjectAttributeList_Clear(attribute_list), VANILLAPDF_ERROR_SUCCESS);
}

TEST(ObjectAttributeList, MissingKey) {

    BaseObjectAttributeHandle* found_attribute = NULL;
    HandleGuard<ObjectAttributeListHandle, ObjectAttributeList_Release> attribute_list;

    ASSERT_EQ(ObjectAttributeList_Create(attribute_list.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(attribute_list.get(), nullptr);

    EXPECT_NE(ObjectAttributeList_Get(attribute_list, ObjectAttributeType_Undefined, &found_attribute), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(ObjectAttributeList_Get(attribute_list, ObjectAttributeType_Empty, &found_attribute), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(ObjectAttributeList_Get(attribute_list, ObjectAttributeType_SerializationOverride, &found_attribute), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(ObjectAttributeList_Get(attribute_list, ObjectAttributeType_TrackingIdentifier, &found_attribute), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(ObjectAttributeList_Get(attribute_list, ObjectAttributeType_ImageMetadata, &found_attribute), VANILLAPDF_ERROR_SUCCESS);
}

// Inserting a key by const handle stores a copy of the name.
// The copy has its own attribute list, so an attribute
// added to the stored key does not appear on the original name.
TEST(ObjectAttributeList, CopiedKeyDoesNotShareAttributes) {

    HandleGuard<NameObjectHandle, NameObject_Release> name;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> value;
    HandleGuard<ObjectHandle, Object_Release> value_object;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;

    ASSERT_EQ(NameObject_CreateFromDecodedString("Key", name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(1, value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(value, value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Create(dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(dictionary, name, value_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    // Find the key that the dictionary stored
    HandleGuard<DictionaryObjectIteratorHandle, DictionaryObjectIterator_Release> iterator;
    HandleGuard<NameObjectHandle, NameObject_Release> stored_key;
    HandleGuard<ObjectHandle, Object_Release> stored_key_object;
    HandleGuard<ObjectAttributeListHandle, ObjectAttributeList_Release> stored_key_attributes;

    ASSERT_EQ(DictionaryObject_GetIterator(dictionary, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObjectIterator_GetKey(iterator, stored_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(stored_key, stored_key_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_GetAttributeList(stored_key_object, stored_key_attributes.out()), VANILLAPDF_ERROR_SUCCESS);

    // Add an attribute to the stored key
    HandleGuard<SerializationOverrideObjectAttributeHandle, SerializationOverrideObjectAttribute_Release> attribute;
    HandleGuard<BaseObjectAttributeHandle, BaseObjectAttribute_Release> base_attribute;

    ASSERT_EQ(SerializationOverrideObjectAttribute_Create(attribute.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SerializationOverrideObjectAttribute_ToBaseAttribute(attribute, base_attribute.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ObjectAttributeList_Add(stored_key_attributes, base_attribute, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    // The original name does not have the attribute
    HandleGuard<ObjectHandle, Object_Release> name_object;
    HandleGuard<ObjectAttributeListHandle, ObjectAttributeList_Release> name_attributes;

    ASSERT_EQ(NameObject_ToObject(name, name_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_GetAttributeList(name_object, name_attributes.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type contains = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(ObjectAttributeList_Contains(name_attributes, ObjectAttributeType_SerializationOverride, &contains), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(contains, VANILLAPDF_RV_FALSE);
}

TEST(SerializationOverrideObjectAttribute, CreateRelease) {

    HandleGuard<SerializationOverrideObjectAttributeHandle, SerializationOverrideObjectAttribute_Release> serialization_override_attribute;

    ASSERT_EQ(SerializationOverrideObjectAttribute_Create(serialization_override_attribute.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(serialization_override_attribute.get(), nullptr);
}

TEST(SerializationOverrideObjectAttribute, NullCheck) {
    EXPECT_NE(SerializationOverrideObjectAttribute_Create(nullptr), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(SerializationOverrideObjectAttribute_Release(nullptr), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<SerializationOverrideObjectAttributeHandle, SerializationOverrideObjectAttribute_Release> attribute;
    EXPECT_EQ(SerializationOverrideObjectAttribute_CreateFromData(nullptr, 5, attribute.out()), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(SerializationOverrideObjectAttribute_CreateFromData("data", 4, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// A null pointer with size 0 is empty data, as Buffer_GetData returns it for
// an empty buffer
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/814
TEST(SerializationOverrideObjectAttribute, CreateFromNullEmptyData) {
    HandleGuard<SerializationOverrideObjectAttributeHandle, SerializationOverrideObjectAttribute_Release> attribute;
    ASSERT_EQ(SerializationOverrideObjectAttribute_CreateFromData(nullptr, 0, attribute.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(attribute.get(), nullptr);
}

TEST(ImageMetadataObjectAttribute, CreateRelease) {

    HandleGuard<ImageMetadataObjectAttributeHandle, ImageMetadataObjectAttribute_Release> image_metadata_attribute;

    ASSERT_EQ(ImageMetadataObjectAttribute_Create(image_metadata_attribute.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(image_metadata_attribute.get(), nullptr);
}

TEST(ImageMetadataObjectAttribute, NullCheck) {
    EXPECT_NE(ImageMetadataObjectAttribute_Create(nullptr), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(ImageMetadataObjectAttribute_Release(nullptr), VANILLAPDF_ERROR_SUCCESS);
}

} /* attributes */
