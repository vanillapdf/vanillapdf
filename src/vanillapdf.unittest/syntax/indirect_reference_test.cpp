#include "unittest.h"
#include "handle_guard.h"

#include <vector>

namespace indirect_reference {

// Creates an empty document, whose file allocates the tested xref entries
class IndirectReferenceTest : public ::testing::Test {
protected:
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> font;
    HandleGuard<ObjectHandle, Object_Release> font_object;
    HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> font_entry;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> font_reference;

    biguint_type font_object_number = 0;
    ushort_type font_generation_number = 0;

    void SetUp() override {
        ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(io_stream, "indirect_reference", file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);

        // Register the font as a new indirect object within the file
        ASSERT_EQ(DictionaryObject_Create(font.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_ToObject(font, font_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_AllocateNewEntry(file, font_entry.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefUsedEntry_SetReference(font_entry, font_object), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefUsedEntry_GetObjectNumber(font_entry, &font_object_number), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefUsedEntry_GetGenerationNumber(font_entry, &font_generation_number), VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(IndirectReferenceObject_Create(font_reference.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(font_reference, font_object), VANILLAPDF_ERROR_SUCCESS);
    }
};

// An indirect object inserted directly into a dictionary, instead of through a reference,
// is also owned by that dictionary - its own xref entry still determines the number
TEST_F(IndirectReferenceTest, IndirectObjectInsertedDirectly) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> container;
    ASSERT_EQ(DictionaryObject_Create(container.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_EQ(NameObject_CreateFromDecodedString("Font", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(container, key, font_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    biguint_type object_number = 0;
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObjectNumber(font_reference, &object_number), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(object_number, font_object_number);

    ushort_type generation_number = 0;
    ASSERT_EQ(IndirectReferenceObject_GetReferencedGenerationNumber(font_reference, &generation_number), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(generation_number, font_generation_number);
}

// Assigning another object to the xref entry detaches the font,
// which then has neither an xref entry nor an owner
TEST_F(IndirectReferenceTest, DetachedReferencedObject) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> replacement;
    ASSERT_EQ(DictionaryObject_Create(replacement.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> replacement_object;
    ASSERT_EQ(DictionaryObject_ToObject(replacement, replacement_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_SetReference(font_entry, replacement_object), VANILLAPDF_ERROR_SUCCESS);

    biguint_type object_number = 0;
    EXPECT_EQ(IndirectReferenceObject_GetReferencedObjectNumber(font_reference, &object_number), VANILLAPDF_ERROR_INVALID_OPERATION);

    ushort_type generation_number = 0;
    EXPECT_EQ(IndirectReferenceObject_GetReferencedGenerationNumber(font_reference, &generation_number), VANILLAPDF_ERROR_INVALID_OPERATION);
}

// A reference that is itself an indirect object of the file, like "4 0 obj 5 0 R endobj"
struct IndirectReference {
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> reference;
    HandleGuard<ObjectHandle, Object_Release> object;
    HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> entry;
    biguint_type object_number = 0;
};

static void CreateIndirectReference(FileHandle* file, IndirectReference& result) {
    ASSERT_EQ(IndirectReferenceObject_Create(result.reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_ToObject(result.reference, result.object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_AllocateNewEntry(file, result.entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_SetReference(result.entry, result.object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_GetObjectNumber(result.entry, &result.object_number), VANILLAPDF_ERROR_SUCCESS);
}

static void ExpectReferencedObjectNumber(IndirectReferenceObjectHandle* reference, biguint_type expected_object_number) {
    HandleGuard<ObjectHandle, Object_Release> referenced_object;
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(reference, referenced_object.out()), VANILLAPDF_ERROR_SUCCESS);

    biguint_type object_number = 0;
    ASSERT_EQ(Object_GetObjectNumber(referenced_object, &object_number), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(object_number, expected_object_number);
}

// Issue #830: the check of a cached reference followed the rest of the chain
// again, several times for each reference. The time grew about 8 times with
// each reference, and a chain of 12 did not finish within a minute.
TEST_F(IndirectReferenceTest, ChainOfReferencesIsReadInLinearTime) {
    const size_t chain_length = 64;

    std::vector<IndirectReference> chain(chain_length);
    for (auto& link : chain) {
        ASSERT_NO_FATAL_FAILURE(CreateIndirectReference(file, link));
    }

    // Each reference points to the next one, the last one to the font
    for (size_t i = 0; i + 1 < chain_length; i++) {
        ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(chain[i].reference, chain[i + 1].object), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(chain[chain_length - 1].reference, font_object), VANILLAPDF_ERROR_SUCCESS);

    // Each read checks the cached object of the reference
    for (size_t i = 0; i + 1 < chain_length; i++) {
        ASSERT_NO_FATAL_FAILURE(ExpectReferencedObjectNumber(chain[i].reference, chain[i + 1].object_number));
    }

    ASSERT_NO_FATAL_FAILURE(ExpectReferencedObjectNumber(chain[chain_length - 1].reference, font_object_number));
}

// Issue #830: two references that point to each other made the same check
// recurse until the stack was exhausted, which stopped the process.
// A reference returns the object it points to, here the other reference.
TEST_F(IndirectReferenceTest, LoopOfReferencesIsReadWithoutRecursion) {
    IndirectReference first;
    IndirectReference second;

    ASSERT_NO_FATAL_FAILURE(CreateIndirectReference(file, first));
    ASSERT_NO_FATAL_FAILURE(CreateIndirectReference(file, second));

    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(first.reference, second.object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(second.reference, first.object), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_NO_FATAL_FAILURE(ExpectReferencedObjectNumber(first.reference, second.object_number));
    ASSERT_NO_FATAL_FAILURE(ExpectReferencedObjectNumber(second.reference, first.object_number));
}

} /* indirect_reference */
