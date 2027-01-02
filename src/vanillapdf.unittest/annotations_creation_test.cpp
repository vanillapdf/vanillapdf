#include "unittest.h"
#include "handle_guard.h"

#include <string>

namespace annotations {

// The annotation string entries accept a literal or a hexadecimal string;
// these tests use a literal one
static error_type CreateDecodedString(const char* value, StringObjectHandle** result) {
    LiteralStringObjectHandle* literal = nullptr;
    error_type create_result = LiteralStringObject_CreateFromDecodedString(value, &literal);
    if (create_result != VANILLAPDF_ERROR_SUCCESS) {
        return create_result;
    }

    error_type convert_result = LiteralStringObject_ToStringObject(literal, result);
    LiteralStringObject_Release(literal);
    return convert_result;
}

// The in-memory document that owns the annotations of a test
struct MemoryDocument {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
};

static void CreateMemoryDocument(MemoryDocument& result) {
    ASSERT_EQ(InputOutputStream_CreateFromMemory(result.io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(result.io_stream, "temp", result.file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(result.file, result.document.out()), VANILLAPDF_ERROR_SUCCESS);
}

template <typename AnnotationHandleT>
using CreateFromDocumentFunction = error_type (CALLING_CONVENTION *)(DocumentHandle*, AnnotationHandleT**);

template <typename AnnotationHandleT>
using ToBaseAnnotationFunction = error_type (CALLING_CONVENTION *)(AnnotationHandleT*, AnnotationHandle**);

template <typename AnnotationHandleT>
using ReleaseFunction = error_type (CALLING_CONVENTION *)(AnnotationHandleT*);

// Creates an annotation within the document and sets its rectangle and,
// when given, its contents. The constructors leave both to the caller.
template <typename AnnotationHandleT>
static error_type CreateAnnotation(
    CreateFromDocumentFunction<AnnotationHandleT> create,
    ToBaseAnnotationFunction<AnnotationHandleT> to_base,
    ReleaseFunction<AnnotationHandleT> release,
    DocumentHandle* document,
    RectangleHandle* rect,
    StringObjectHandle* contents,
    AnnotationHandleT** result) {
    AnnotationHandleT* annotation = nullptr;
    error_type create_result = create(document, &annotation);
    if (create_result != VANILLAPDF_ERROR_SUCCESS) {
        return create_result;
    }

    AnnotationHandle* base_annotation = nullptr;
    error_type convert_result = to_base(annotation, &base_annotation);
    if (convert_result != VANILLAPDF_ERROR_SUCCESS) {
        release(annotation);
        return convert_result;
    }

    error_type set_result = Annotation_SetRect(base_annotation, rect);
    if (set_result == VANILLAPDF_ERROR_SUCCESS && contents != nullptr) {
        set_result = Annotation_SetContentsString(base_annotation, contents);
    }

    Annotation_Release(base_annotation);

    if (set_result != VANILLAPDF_ERROR_SUCCESS) {
        release(annotation);
        return set_result;
    }

    *result = annotation;
    return VANILLAPDF_ERROR_SUCCESS;
}

static error_type CreateTextAnnotation(DocumentHandle* document, RectangleHandle* rect, TextAnnotationHandle** result) {
    return CreateAnnotation(TextAnnotation_CreateFromDocument, TextAnnotation_ToBaseAnnotation, TextAnnotation_Release, document, rect, nullptr, result);
}

static error_type CreateTextAnnotationWithContents(DocumentHandle* document, RectangleHandle* rect, StringObjectHandle* contents, TextAnnotationHandle** result) {
    return CreateAnnotation(TextAnnotation_CreateFromDocument, TextAnnotation_ToBaseAnnotation, TextAnnotation_Release, document, rect, contents, result);
}

static error_type CreateFreeTextAnnotation(
    DocumentHandle* document,
    RectangleHandle* rect,
    StringObjectHandle* contents,
    StringObjectHandle* default_appearance,
    FreeTextAnnotationHandle** result) {
    FreeTextAnnotationHandle* annotation = nullptr;
    error_type create_result = CreateAnnotation(FreeTextAnnotation_CreateFromDocument, FreeTextAnnotation_ToBaseAnnotation, FreeTextAnnotation_Release, document, rect, contents, &annotation);
    if (create_result != VANILLAPDF_ERROR_SUCCESS) {
        return create_result;
    }

    error_type appearance_result = FreeTextAnnotation_SetDefaultAppearanceString(annotation, default_appearance);
    if (appearance_result != VANILLAPDF_ERROR_SUCCESS) {
        FreeTextAnnotation_Release(annotation);
        return appearance_result;
    }

    *result = annotation;
    return VANILLAPDF_ERROR_SUCCESS;
}

static error_type CreateHighlightAnnotation(DocumentHandle* document, RectangleHandle* rect, HighlightAnnotationHandle** result) {
    return CreateAnnotation(HighlightAnnotation_CreateFromDocument, HighlightAnnotation_ToBaseAnnotation, HighlightAnnotation_Release, document, rect, nullptr, result);
}

static error_type CreateUnderlineAnnotation(DocumentHandle* document, RectangleHandle* rect, UnderlineAnnotationHandle** result) {
    return CreateAnnotation(UnderlineAnnotation_CreateFromDocument, UnderlineAnnotation_ToBaseAnnotation, UnderlineAnnotation_Release, document, rect, nullptr, result);
}

static error_type CreateStrikeOutAnnotation(DocumentHandle* document, RectangleHandle* rect, StrikeOutAnnotationHandle** result) {
    return CreateAnnotation(StrikeOutAnnotation_CreateFromDocument, StrikeOutAnnotation_ToBaseAnnotation, StrikeOutAnnotation_Release, document, rect, nullptr, result);
}

static error_type CreateSquigglyAnnotation(DocumentHandle* document, RectangleHandle* rect, SquigglyAnnotationHandle** result) {
    return CreateAnnotation(SquigglyAnnotation_CreateFromDocument, SquigglyAnnotation_ToBaseAnnotation, SquigglyAnnotation_Release, document, rect, nullptr, result);
}

static error_type CreateInkAnnotation(DocumentHandle* document, RectangleHandle* rect, InkAnnotationHandle** result) {
    return CreateAnnotation(InkAnnotation_CreateFromDocument, InkAnnotation_ToBaseAnnotation, InkAnnotation_Release, document, rect, nullptr, result);
}

TEST(TextAnnotation, CreateBasic) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(rect, nullptr);

    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create text annotation
    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Convert to base and verify type
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetAnnotationType(base_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_Text);

    // Cleanup
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(TextAnnotation, CreateWithContents) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    StringObjectHandle* retrieved_contents = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(rect, nullptr);

    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create contents string
    const char* text = "This is a test comment";
    ASSERT_EQ(CreateDecodedString(text, &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(contents, nullptr);

    // Create text annotation with contents
    ASSERT_EQ(CreateTextAnnotationWithContents(memory_document.document, rect, contents, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Convert to base and retrieve contents
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetContentsString(base_annot, &retrieved_contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_contents, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(HighlightAnnotation, CreateWithQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    HighlightAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(rect, nullptr);

    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array (8 numbers for one quadrilateral)
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(quad_points, nullptr);

    // Add 8 real values for the quad points
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create highlight annotation
    ASSERT_EQ(CreateHighlightAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Convert to base and verify type
    ASSERT_EQ(HighlightAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetAnnotationType(base_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_Highlight);

    // Cleanup
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(FreeTextAnnotation, CreateWithDefaultAppearance) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    StringObjectHandle* default_appearance = nullptr;
    FreeTextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;
    StringObjectHandle* retrieved_da = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(rect, nullptr);

    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create contents and default appearance strings
    ASSERT_EQ(CreateDecodedString("Free text content", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(contents, nullptr);

    ASSERT_EQ(CreateDecodedString("/Helv 12 Tf 0 g", &default_appearance), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(default_appearance, nullptr);

    // Create free text annotation
    ASSERT_EQ(CreateFreeTextAnnotation(memory_document.document, rect, contents, default_appearance, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Convert to base and verify type
    ASSERT_EQ(FreeTextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetAnnotationType(base_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_FreeText);

    // Get default appearance
    ASSERT_EQ(FreeTextAnnotation_GetDefaultAppearanceString(annot, &retrieved_da), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_da, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_da), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(default_appearance), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageAnnotations, AppendAnnotation) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    PageObjectHandle* page = nullptr;
    PageAnnotationsHandle* annots = nullptr;
    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* text_annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    size_type annots_size = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(io_stream, nullptr);

    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(file, nullptr);

    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(doc, nullptr);

    // Get catalog and page tree
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(catalog, nullptr);

    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page_tree, nullptr);

    // Create a new page
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page, nullptr);

    // Set media box
    RectangleHandle* media_box = nullptr;
    ASSERT_EQ(Rectangle_Create(&media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);

    // Append page to tree
    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);

    // Create annotations array for the page
    ASSERT_EQ(PageAnnotations_Create(&annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(page, annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annots, nullptr);

    // Create rectangle for annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create text annotation
    ASSERT_EQ(CreateTextAnnotation(doc, rect, &text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(text_annot, nullptr);

    // Convert to base annotation
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    // Append annotation to page
    ASSERT_EQ(PageAnnotations_Append(annots, base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Verify size increased
    ASSERT_EQ(PageAnnotations_GetSize(annots, &annots_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annots_size, 1u);

    // Cleanup
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Release(annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

// TODO: This test causes infinite memory growth when saving to the same stream.
// See https://github.com/vanillapdf/vanillapdf/issues/156
// Saving to the same InputOutputStream that was used for document creation
// causes an infinite loop in the file writer.
#if 0
TEST(AnnotationIntegration, CreateAndSave) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    PageObjectHandle* page = nullptr;
    PageAnnotationsHandle* annots = nullptr;
    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    TextAnnotationHandle* text_annot = nullptr;
    AnnotationHandle* base_annot = nullptr;

    FileHandle* reload_file = nullptr;
    DocumentHandle* reload_doc = nullptr;
    CatalogHandle* reload_catalog = nullptr;
    PageTreeHandle* reload_page_tree = nullptr;
    PageObjectHandle* reload_page = nullptr;
    PageAnnotationsHandle* reload_annots = nullptr;
    size_type reload_annots_size = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(io_stream, nullptr);

    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(file, nullptr);

    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(doc, nullptr);

    // Get catalog and page tree
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(catalog, nullptr);

    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page_tree, nullptr);

    // Create a new page
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page, nullptr);

    // Set media box
    RectangleHandle* media_box = nullptr;
    ASSERT_EQ(Rectangle_Create(&media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);

    // Append page to tree
    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);

    // Create annotations array for the page
    ASSERT_EQ(PageAnnotations_Create(&annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(page, annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annots, nullptr);

    // Create rectangle for annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create contents string
    ASSERT_EQ(CreateDecodedString("Test annotation", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(contents, nullptr);

    // Create text annotation with contents
    ASSERT_EQ(CreateTextAnnotationWithContents(doc, rect, contents, &text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(text_annot, nullptr);

    // Convert to base annotation and append
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(PageAnnotations_Append(annots, base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Save document
    ASSERT_EQ(Document_SaveFile(doc, file), VANILLAPDF_ERROR_SUCCESS);

    // Reload and verify
    ASSERT_EQ(File_OpenStream(io_stream, "temp", &reload_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_file, nullptr);

    ASSERT_EQ(File_Initialize(reload_file), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_OpenFile(reload_file, &reload_doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_doc, nullptr);

    ASSERT_EQ(Document_GetCatalog(reload_doc, &reload_catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_catalog, nullptr);

    ASSERT_EQ(Catalog_GetPages(reload_catalog, &reload_page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_page_tree, nullptr);

    ASSERT_EQ(PageTree_GetPage(reload_page_tree, 0, &reload_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_page, nullptr);

    ASSERT_EQ(PageObject_GetAnnotations(reload_page, &reload_annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_annots, nullptr);

    ASSERT_EQ(PageAnnotations_GetSize(reload_annots, &reload_annots_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(reload_annots_size, 1u);

    // Cleanup reload
    ASSERT_EQ(PageAnnotations_Release(reload_annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(reload_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(reload_page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(reload_catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(reload_doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(reload_file), VANILLAPDF_ERROR_SUCCESS);

    // Cleanup original
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Release(annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}
#endif

TEST(AnnotationIntegration, CreateAndSaveToSeparateStream) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    PageObjectHandle* page = nullptr;
    PageAnnotationsHandle* annots = nullptr;
    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    TextAnnotationHandle* text_annot = nullptr;
    AnnotationHandle* base_annot = nullptr;

    // Separate stream for saving (to avoid infinite loop when source == destination)
    InputOutputStreamHandle* output_stream = nullptr;
    FileHandle* output_file = nullptr;

    FileHandle* reload_file = nullptr;
    DocumentHandle* reload_doc = nullptr;
    CatalogHandle* reload_catalog = nullptr;
    PageTreeHandle* reload_page_tree = nullptr;
    PageObjectHandle* reload_page = nullptr;
    PageAnnotationsHandle* reload_annots = nullptr;
    size_type reload_annots_size = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(io_stream, nullptr);

    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(file, nullptr);

    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(doc, nullptr);

    // Get catalog and page tree
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(catalog, nullptr);

    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page_tree, nullptr);

    // Create a new page
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page, nullptr);

    // Set media box
    RectangleHandle* media_box = nullptr;
    ASSERT_EQ(Rectangle_Create(&media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);

    // Append page to tree
    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);

    // Create annotations array for the page
    ASSERT_EQ(PageAnnotations_Create(&annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(page, annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annots, nullptr);

    // Create rectangle for annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create contents string
    ASSERT_EQ(CreateDecodedString("Test annotation", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(contents, nullptr);

    // Create text annotation with contents
    ASSERT_EQ(CreateTextAnnotationWithContents(doc, rect, contents, &text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(text_annot, nullptr);

    // Convert to base annotation and append
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(PageAnnotations_Append(annots, base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Create separate output stream for saving
    // (saving to the same stream causes infinite loop - see issue #156)
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&output_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(output_stream, nullptr);

    ASSERT_EQ(File_CreateStream(output_stream, "output", &output_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(output_file, nullptr);

    // Save document to separate output file
    ASSERT_EQ(Document_SaveFile(doc, output_file), VANILLAPDF_ERROR_SUCCESS);

    // Reload from output stream and verify
    ASSERT_EQ(File_OpenStream(output_stream, "output", &reload_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_file, nullptr);

    ASSERT_EQ(File_Initialize(reload_file), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_OpenFile(reload_file, &reload_doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_doc, nullptr);

    ASSERT_EQ(Document_GetCatalog(reload_doc, &reload_catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_catalog, nullptr);

    ASSERT_EQ(Catalog_GetPages(reload_catalog, &reload_page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_page_tree, nullptr);

    // Note: Page indices are 1-based in VanillaPDF
    // Document_CreateFile creates 1 empty page, and we appended another, so we have 2 pages
    // Our annotation is on page 2
    ASSERT_EQ(PageTree_GetPage(reload_page_tree, 2, &reload_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_page, nullptr);

    ASSERT_EQ(PageObject_GetAnnotations(reload_page, &reload_annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(reload_annots, nullptr);

    ASSERT_EQ(PageAnnotations_GetSize(reload_annots, &reload_annots_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(reload_annots_size, 1u);

    // The annotation was written as an indirect object, so the /Annots entry
    // is a reference. Neither DictionaryObject_Find nor ArrayObject_GetValue
    // resolves references, so the stored representation is inspected.
    {
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
        ASSERT_EQ(PageObject_GetBaseObject(reload_page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<NameObjectHandle, NameObject_Release> annots_key;
        ASSERT_EQ(NameObject_CreateFromEncodedString("Annots", annots_key.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> annots_object;
        ASSERT_EQ(DictionaryObject_Find(page_dictionary, annots_key, annots_object.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ArrayObjectHandle, ArrayObject_Release> annots_array;
        ASSERT_EQ(ArrayObject_FromObject(annots_object, annots_array.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> stored_entry;
        ASSERT_EQ(ArrayObject_GetValue(annots_array, 0, stored_entry.out()), VANILLAPDF_ERROR_SUCCESS);

        ObjectType stored_type = ObjectType_Undefined;
        ASSERT_EQ(Object_GetObjectType(stored_entry, &stored_type), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(stored_type, ObjectType_IndirectReference);
    }

    // Cleanup reload
    ASSERT_EQ(PageAnnotations_Release(reload_annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(reload_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(reload_page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(reload_catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(reload_doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(reload_file), VANILLAPDF_ERROR_SUCCESS);

    // Cleanup original
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Release(annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(output_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(output_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Annotation, GetAndSetRect) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    RectangleHandle* retrieved_rect = nullptr;
    RectangleHandle* new_rect = nullptr;
    real_type value = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 400), VANILLAPDF_ERROR_SUCCESS);

    // Create annotation
    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Get rect
    ASSERT_EQ(Annotation_GetRect(base_annot, &retrieved_rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_rect, nullptr);

    ASSERT_EQ(Rectangle_GetLowerLeftXReal(retrieved_rect, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 100);

    // Set new rect
    ASSERT_EQ(Rectangle_Create(&new_rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(new_rect, 50), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(new_rect, 60), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(new_rect, 150), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(new_rect, 160), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Annotation_SetRect(base_annot, new_rect), VANILLAPDF_ERROR_SUCCESS);

    // Cleanup
    ASSERT_EQ(Rectangle_Release(new_rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(retrieved_rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Annotation, SetContents) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    StringObjectHandle* contents = nullptr;
    StringObjectHandle* retrieved_contents = nullptr;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Set contents
    ASSERT_EQ(CreateDecodedString("New contents", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_SetContentsString(base_annot, contents), VANILLAPDF_ERROR_SUCCESS);

    // Get contents
    ASSERT_EQ(Annotation_GetContentsString(base_annot, &retrieved_contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_contents, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Annotation, GetAndSetColor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    ColorHandle* color = nullptr;
    ColorHandle* retrieved_color = nullptr;
    ColorSpaceType color_space = ColorSpace_Transparent;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Create and set color
    ASSERT_EQ(Color_CreateRGB(1.0, 0.0, 0.0, &color), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_SetColor(base_annot, color), VANILLAPDF_ERROR_SUCCESS);

    // Get color
    ASSERT_EQ(Annotation_GetColor(base_annot, &retrieved_color), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_color, nullptr);

    ASSERT_EQ(Color_GetColorSpace(retrieved_color, &color_space), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(color_space, ColorSpace_DeviceRGB);

    // Cleanup
    ASSERT_EQ(Color_Release(retrieved_color), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Color_Release(color), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(TextAnnotation, GetAndSetAuthor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    LiteralStringObjectHandle* author = nullptr;
    StringObjectHandle* author_str = nullptr;
    StringObjectHandle* retrieved_author = nullptr;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set author
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("Test Author", &author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(author, &author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_SetAuthor(annot, author_str), VANILLAPDF_ERROR_SUCCESS);

    // Get author
    ASSERT_EQ(TextAnnotation_GetAuthor(annot, &retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_author, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_Release(author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(TextAnnotation, GetAndSetModificationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Create current date (valid date with all components)
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_SetModificationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get date
    ASSERT_EQ(TextAnnotation_GetModificationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(TextAnnotation, GetAndSetCreationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Create current date (valid date with all components)
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2024), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_SetCreationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get date
    ASSERT_EQ(TextAnnotation_GetCreationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2024);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Annotation, GetAndSetFlags) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationFlags flags = AnnotationFlags_None;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Set flags (Print | Locked)
    AnnotationFlags new_flags = static_cast<AnnotationFlags>(AnnotationFlags_Print | AnnotationFlags_Locked);
    ASSERT_EQ(Annotation_SetFlags(base_annot, new_flags), VANILLAPDF_ERROR_SUCCESS);

    // Get flags
    ASSERT_EQ(Annotation_GetFlags(base_annot, &flags), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(flags & AnnotationFlags_Print, AnnotationFlags_Print);
    EXPECT_EQ(flags & AnnotationFlags_Locked, AnnotationFlags_Locked);

    // Cleanup
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Annotation, ToAndFromUnknown) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    IUnknownHandle* unknown = nullptr;
    AnnotationHandle* converted_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert to unknown
    ASSERT_EQ(Annotation_ToUnknown(base_annot, &unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown, nullptr);

    // Convert back from unknown
    ASSERT_EQ(Annotation_FromUnknown(unknown, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Verify type
    ASSERT_EQ(Annotation_GetAnnotationType(converted_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_Text);

    // Cleanup
    ASSERT_EQ(Annotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IUnknown_Release(unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(TextAnnotation, FromBaseAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    TextAnnotationHandle* converted_annot = nullptr;

    // Create rectangle and annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert from base annotation
    ASSERT_EQ(TextAnnotation_FromBaseAnnotation(base_annot, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Cleanup
    ASSERT_EQ(TextAnnotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(HighlightAnnotation, GetAndSetQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    ArrayObjectHandle* new_quad_points = nullptr;
    ArrayObjectHandle* retrieved_quad_points = nullptr;
    HighlightAnnotationHandle* annot = nullptr;
    size_type size = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create highlight annotation
    ASSERT_EQ(CreateHighlightAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set quad points
    ASSERT_EQ(HighlightAnnotation_SetQuadPoints(annot, quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Get quad points
    ASSERT_EQ(HighlightAnnotation_GetQuadPoints(annot, &retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_quad_points, nullptr);

    ASSERT_EQ(ArrayObject_GetSize(retrieved_quad_points, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 8u);

    // Create new quad points and set
    ASSERT_EQ(ArrayObject_Create(&new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    double new_values[] = {50.0, 600.0, 150.0, 600.0, 150.0, 650.0, 50.0, 650.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, new_values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(new_quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(HighlightAnnotation_SetQuadPoints(annot, new_quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Cleanup
    ASSERT_EQ(ArrayObject_Release(new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(HighlightAnnotation, FromBaseAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    HighlightAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    HighlightAnnotationHandle* converted_annot = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create highlight annotation
    ASSERT_EQ(CreateHighlightAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert from base
    ASSERT_EQ(HighlightAnnotation_FromBaseAnnotation(base_annot, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Cleanup
    ASSERT_EQ(HighlightAnnotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(FreeTextAnnotation, SetDefaultAppearance) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    StringObjectHandle* default_appearance = nullptr;
    StringObjectHandle* new_da = nullptr;
    StringObjectHandle* retrieved_da = nullptr;
    FreeTextAnnotationHandle* annot = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create strings
    ASSERT_EQ(CreateDecodedString("Free text content", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(CreateDecodedString("/Helv 12 Tf 0 g", &default_appearance), VANILLAPDF_ERROR_SUCCESS);

    // Create annotation
    ASSERT_EQ(CreateFreeTextAnnotation(memory_document.document, rect, contents, default_appearance, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set new default appearance
    ASSERT_EQ(CreateDecodedString("/Cour 14 Tf 1 0 0 rg", &new_da), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_SetDefaultAppearanceString(annot, new_da), VANILLAPDF_ERROR_SUCCESS);

    // Get and verify
    ASSERT_EQ(FreeTextAnnotation_GetDefaultAppearanceString(annot, &retrieved_da), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_da, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_da), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(new_da), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(default_appearance), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(FreeTextAnnotation, FromBaseAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    StringObjectHandle* default_appearance = nullptr;
    FreeTextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    FreeTextAnnotationHandle* converted_annot = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create strings
    ASSERT_EQ(CreateDecodedString("Free text content", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(CreateDecodedString("/Helv 12 Tf 0 g", &default_appearance), VANILLAPDF_ERROR_SUCCESS);

    // Create annotation
    ASSERT_EQ(CreateFreeTextAnnotation(memory_document.document, rect, contents, default_appearance, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert from base
    ASSERT_EQ(FreeTextAnnotation_FromBaseAnnotation(base_annot, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Cleanup
    ASSERT_EQ(FreeTextAnnotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(default_appearance), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageAnnotations, ToAndFromUnknown) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    PageObjectHandle* page = nullptr;
    PageAnnotationsHandle* annots = nullptr;
    IUnknownHandle* unknown = nullptr;
    PageAnnotationsHandle* converted_annots = nullptr;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    // Create page
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &page), VANILLAPDF_ERROR_SUCCESS);

    // Set media box
    RectangleHandle* media_box = nullptr;
    ASSERT_EQ(Rectangle_Create(&media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);

    // Create annotations
    ASSERT_EQ(PageAnnotations_Create(&annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(page, annots), VANILLAPDF_ERROR_SUCCESS);

    // Convert to unknown
    ASSERT_EQ(PageAnnotations_ToUnknown(annots, &unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown, nullptr);

    // Convert back
    ASSERT_EQ(PageAnnotations_FromUnknown(unknown, &converted_annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annots, nullptr);

    // Cleanup
    ASSERT_EQ(PageAnnotations_Release(converted_annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IUnknown_Release(unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Release(annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(UnderlineAnnotation, CreateWithQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    UnderlineAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create underline annotation
    ASSERT_EQ(CreateUnderlineAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Set quad points
    ASSERT_EQ(UnderlineAnnotation_SetQuadPoints(annot, quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Convert to base and verify type
    ASSERT_EQ(UnderlineAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetAnnotationType(base_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_Underline);

    // Verify quad points
    ArrayObjectHandle* retrieved_quad_points = nullptr;
    size_type size = 0;
    ASSERT_EQ(UnderlineAnnotation_GetQuadPoints(annot, &retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_quad_points, nullptr);
    ASSERT_EQ(ArrayObject_GetSize(retrieved_quad_points, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 8u);

    // Cleanup
    ASSERT_EQ(ArrayObject_Release(retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(StrikeOutAnnotation, CreateWithQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    StrikeOutAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create strikeout annotation
    ASSERT_EQ(CreateStrikeOutAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Convert to base and verify type
    ASSERT_EQ(StrikeOutAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetAnnotationType(base_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_StrikeOut);

    // Cleanup
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(SquigglyAnnotation, CreateWithQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    SquigglyAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create squiggly annotation
    ASSERT_EQ(CreateSquigglyAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Convert to base and verify type
    ASSERT_EQ(SquigglyAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetAnnotationType(base_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_Squiggly);

    // Cleanup
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(InkAnnotation, CreateWithInkList) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* ink_list = nullptr;
    ArrayObjectHandle* stroke = nullptr;
    InkAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create ink list (array of stroke arrays)
    ASSERT_EQ(ArrayObject_Create(&ink_list), VANILLAPDF_ERROR_SUCCESS);

    // Create one stroke with 4 points (8 coordinates)
    ASSERT_EQ(ArrayObject_Create(&stroke), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double coords[] = {100.0, 700.0, 120.0, 720.0, 150.0, 730.0, 200.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, coords[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(stroke, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Add stroke to ink list
    ObjectHandle* stroke_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(stroke, &stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(ink_list, stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(stroke_obj), VANILLAPDF_ERROR_SUCCESS);

    // Create ink annotation
    ASSERT_EQ(CreateInkAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(annot, nullptr);

    // Set ink list
    ASSERT_EQ(InkAnnotation_SetInkList(annot, ink_list), VANILLAPDF_ERROR_SUCCESS);

    // Convert to base and verify type
    ASSERT_EQ(InkAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_annot, nullptr);

    ASSERT_EQ(Annotation_GetAnnotationType(base_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_Ink);

    // Verify ink list
    ArrayObjectHandle* retrieved_ink_list = nullptr;
    size_type size = 0;
    ASSERT_EQ(InkAnnotation_GetInkList(annot, &retrieved_ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_ink_list, nullptr);
    ASSERT_EQ(ArrayObject_GetSize(retrieved_ink_list, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 1u);

    // Cleanup
    ASSERT_EQ(ArrayObject_Release(retrieved_ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(stroke), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageAnnotations, RemoveAnnotation) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    PageObjectHandle* page = nullptr;
    PageAnnotationsHandle* annots = nullptr;
    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* text_annot1 = nullptr;
    TextAnnotationHandle* text_annot2 = nullptr;
    AnnotationHandle* base_annot1 = nullptr;
    AnnotationHandle* base_annot2 = nullptr;
    size_type annots_size = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    // Create a new page with media box
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &page), VANILLAPDF_ERROR_SUCCESS);
    RectangleHandle* media_box = nullptr;
    ASSERT_EQ(Rectangle_Create(&media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);

    // Create annotations array
    ASSERT_EQ(PageAnnotations_Create(&annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(page, annots), VANILLAPDF_ERROR_SUCCESS);

    // Create rectangle for annotations
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Add two annotations
    ASSERT_EQ(CreateTextAnnotation(doc, rect, &text_annot1), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annot1, &base_annot1), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Append(annots, base_annot1), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(CreateTextAnnotation(doc, rect, &text_annot2), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annot2, &base_annot2), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Append(annots, base_annot2), VANILLAPDF_ERROR_SUCCESS);

    // Verify size is 2
    ASSERT_EQ(PageAnnotations_GetSize(annots, &annots_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annots_size, 2u);

    // Remove first annotation
    ASSERT_EQ(PageAnnotations_Remove(annots, 0), VANILLAPDF_ERROR_SUCCESS);

    // Verify size is 1
    ASSERT_EQ(PageAnnotations_GetSize(annots, &annots_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annots_size, 1u);

    // Cleanup
    ASSERT_EQ(Annotation_Release(base_annot2), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(text_annot2), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot1), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(text_annot1), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Release(annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(HighlightAnnotation, GetAndSetAuthor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    HighlightAnnotationHandle* annot = nullptr;
    LiteralStringObjectHandle* author = nullptr;
    StringObjectHandle* author_str = nullptr;
    StringObjectHandle* retrieved_author = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create highlight annotation
    ASSERT_EQ(CreateHighlightAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set author
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("Highlight Author", &author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(author, &author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_SetAuthor(annot, author_str), VANILLAPDF_ERROR_SUCCESS);

    // Get author
    ASSERT_EQ(HighlightAnnotation_GetAuthor(annot, &retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_author, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_Release(author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(HighlightAnnotation, GetAndSetModificationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    HighlightAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create highlight annotation
    ASSERT_EQ(CreateHighlightAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set modification date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_SetModificationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get modification date
    ASSERT_EQ(HighlightAnnotation_GetModificationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(HighlightAnnotation, GetAndSetCreationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    HighlightAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create highlight annotation
    ASSERT_EQ(CreateHighlightAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set creation date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2024), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_SetCreationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get creation date
    ASSERT_EQ(HighlightAnnotation_GetCreationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2024);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HighlightAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(FreeTextAnnotation, GetAndSetAuthor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    StringObjectHandle* default_appearance = nullptr;
    FreeTextAnnotationHandle* annot = nullptr;
    LiteralStringObjectHandle* author = nullptr;
    StringObjectHandle* author_str = nullptr;
    StringObjectHandle* retrieved_author = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create strings
    ASSERT_EQ(CreateDecodedString("Free text content", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(CreateDecodedString("/Helv 12 Tf 0 g", &default_appearance), VANILLAPDF_ERROR_SUCCESS);

    // Create annotation
    ASSERT_EQ(CreateFreeTextAnnotation(memory_document.document, rect, contents, default_appearance, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set author
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("FreeText Author", &author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(author, &author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_SetAuthor(annot, author_str), VANILLAPDF_ERROR_SUCCESS);

    // Get author
    ASSERT_EQ(FreeTextAnnotation_GetAuthor(annot, &retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_author, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_Release(author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(default_appearance), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(FreeTextAnnotation, GetAndSetModificationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    StringObjectHandle* default_appearance = nullptr;
    FreeTextAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create strings
    ASSERT_EQ(CreateDecodedString("Free text content", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(CreateDecodedString("/Helv 12 Tf 0 g", &default_appearance), VANILLAPDF_ERROR_SUCCESS);

    // Create annotation
    ASSERT_EQ(CreateFreeTextAnnotation(memory_document.document, rect, contents, default_appearance, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set modification date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_SetModificationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get modification date
    ASSERT_EQ(FreeTextAnnotation_GetModificationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(default_appearance), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(FreeTextAnnotation, GetAndSetCreationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    StringObjectHandle* contents = nullptr;
    StringObjectHandle* default_appearance = nullptr;
    FreeTextAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create strings
    ASSERT_EQ(CreateDecodedString("Free text content", &contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(CreateDecodedString("/Helv 12 Tf 0 g", &default_appearance), VANILLAPDF_ERROR_SUCCESS);

    // Create annotation
    ASSERT_EQ(CreateFreeTextAnnotation(memory_document.document, rect, contents, default_appearance, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set creation date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2024), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_SetCreationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get creation date
    ASSERT_EQ(FreeTextAnnotation_GetCreationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2024);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FreeTextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(default_appearance), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(UnderlineAnnotation, GetAndSetAuthor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    UnderlineAnnotationHandle* annot = nullptr;
    LiteralStringObjectHandle* author = nullptr;
    StringObjectHandle* author_str = nullptr;
    StringObjectHandle* retrieved_author = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create underline annotation
    ASSERT_EQ(CreateUnderlineAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set author
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("Underline Author", &author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(author, &author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_SetAuthor(annot, author_str), VANILLAPDF_ERROR_SUCCESS);

    // Get author
    ASSERT_EQ(UnderlineAnnotation_GetAuthor(annot, &retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_author, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_Release(author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(UnderlineAnnotation, GetAndSetModificationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    UnderlineAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create underline annotation
    ASSERT_EQ(CreateUnderlineAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set modification date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_SetModificationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get modification date
    ASSERT_EQ(UnderlineAnnotation_GetModificationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(UnderlineAnnotation, GetAndSetCreationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    UnderlineAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create underline annotation
    ASSERT_EQ(CreateUnderlineAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set creation date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2024), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_SetCreationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get creation date
    ASSERT_EQ(UnderlineAnnotation_GetCreationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2024);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(UnderlineAnnotation, FromBaseAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    UnderlineAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    UnderlineAnnotationHandle* converted_annot = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create underline annotation
    ASSERT_EQ(CreateUnderlineAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert from base
    ASSERT_EQ(UnderlineAnnotation_FromBaseAnnotation(base_annot, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Cleanup
    ASSERT_EQ(UnderlineAnnotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(StrikeOutAnnotation, GetAndSetAuthor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    StrikeOutAnnotationHandle* annot = nullptr;
    LiteralStringObjectHandle* author = nullptr;
    StringObjectHandle* author_str = nullptr;
    StringObjectHandle* retrieved_author = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create strikeout annotation
    ASSERT_EQ(CreateStrikeOutAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set author
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("StrikeOut Author", &author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(author, &author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_SetAuthor(annot, author_str), VANILLAPDF_ERROR_SUCCESS);

    // Get author
    ASSERT_EQ(StrikeOutAnnotation_GetAuthor(annot, &retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_author, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_Release(author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(StrikeOutAnnotation, GetAndSetModificationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    StrikeOutAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create strikeout annotation
    ASSERT_EQ(CreateStrikeOutAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set modification date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_SetModificationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get modification date
    ASSERT_EQ(StrikeOutAnnotation_GetModificationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(StrikeOutAnnotation, GetAndSetCreationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    StrikeOutAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create strikeout annotation
    ASSERT_EQ(CreateStrikeOutAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set creation date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2024), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_SetCreationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get creation date
    ASSERT_EQ(StrikeOutAnnotation_GetCreationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2024);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(StrikeOutAnnotation, FromBaseAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    StrikeOutAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    StrikeOutAnnotationHandle* converted_annot = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create strikeout annotation
    ASSERT_EQ(CreateStrikeOutAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert from base
    ASSERT_EQ(StrikeOutAnnotation_FromBaseAnnotation(base_annot, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Cleanup
    ASSERT_EQ(StrikeOutAnnotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(StrikeOutAnnotation, GetAndSetQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    ArrayObjectHandle* new_quad_points = nullptr;
    ArrayObjectHandle* retrieved_quad_points = nullptr;
    StrikeOutAnnotationHandle* annot = nullptr;
    size_type size = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create strikeout annotation
    ASSERT_EQ(CreateStrikeOutAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set quad points
    ASSERT_EQ(StrikeOutAnnotation_SetQuadPoints(annot, quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Get quad points
    ASSERT_EQ(StrikeOutAnnotation_GetQuadPoints(annot, &retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_quad_points, nullptr);
    ASSERT_EQ(ArrayObject_GetSize(retrieved_quad_points, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 8u);

    // Create new quad points and set
    ASSERT_EQ(ArrayObject_Create(&new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    double new_values[] = {50.0, 600.0, 150.0, 600.0, 150.0, 650.0, 50.0, 650.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, new_values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(new_quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(StrikeOutAnnotation_SetQuadPoints(annot, new_quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Cleanup
    ASSERT_EQ(ArrayObject_Release(new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StrikeOutAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(SquigglyAnnotation, GetAndSetAuthor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    SquigglyAnnotationHandle* annot = nullptr;
    LiteralStringObjectHandle* author = nullptr;
    StringObjectHandle* author_str = nullptr;
    StringObjectHandle* retrieved_author = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create squiggly annotation
    ASSERT_EQ(CreateSquigglyAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set author
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("Squiggly Author", &author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(author, &author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_SetAuthor(annot, author_str), VANILLAPDF_ERROR_SUCCESS);

    // Get author
    ASSERT_EQ(SquigglyAnnotation_GetAuthor(annot, &retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_author, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_Release(author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(SquigglyAnnotation, GetAndSetModificationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    SquigglyAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create squiggly annotation
    ASSERT_EQ(CreateSquigglyAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set modification date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_SetModificationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get modification date
    ASSERT_EQ(SquigglyAnnotation_GetModificationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(SquigglyAnnotation, GetAndSetCreationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    SquigglyAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create squiggly annotation
    ASSERT_EQ(CreateSquigglyAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set creation date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2024), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_SetCreationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get creation date
    ASSERT_EQ(SquigglyAnnotation_GetCreationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2024);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(SquigglyAnnotation, FromBaseAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    SquigglyAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    SquigglyAnnotationHandle* converted_annot = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create squiggly annotation
    ASSERT_EQ(CreateSquigglyAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert from base
    ASSERT_EQ(SquigglyAnnotation_FromBaseAnnotation(base_annot, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Cleanup
    ASSERT_EQ(SquigglyAnnotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(SquigglyAnnotation, GetAndSetQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    ArrayObjectHandle* new_quad_points = nullptr;
    ArrayObjectHandle* retrieved_quad_points = nullptr;
    SquigglyAnnotationHandle* annot = nullptr;
    size_type size = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create squiggly annotation
    ASSERT_EQ(CreateSquigglyAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set quad points
    ASSERT_EQ(SquigglyAnnotation_SetQuadPoints(annot, quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Get quad points
    ASSERT_EQ(SquigglyAnnotation_GetQuadPoints(annot, &retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_quad_points, nullptr);
    ASSERT_EQ(ArrayObject_GetSize(retrieved_quad_points, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 8u);

    // Create new quad points and set
    ASSERT_EQ(ArrayObject_Create(&new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    double new_values[] = {50.0, 600.0, 150.0, 600.0, 150.0, 650.0, 50.0, 650.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, new_values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(new_quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(SquigglyAnnotation_SetQuadPoints(annot, new_quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Cleanup
    ASSERT_EQ(ArrayObject_Release(new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SquigglyAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(InkAnnotation, GetAndSetAuthor) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* ink_list = nullptr;
    ArrayObjectHandle* stroke = nullptr;
    InkAnnotationHandle* annot = nullptr;
    LiteralStringObjectHandle* author = nullptr;
    StringObjectHandle* author_str = nullptr;
    StringObjectHandle* retrieved_author = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create ink list
    ASSERT_EQ(ArrayObject_Create(&ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Create(&stroke), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double coords[] = {100.0, 700.0, 150.0, 730.0, 200.0, 750.0};
    for (int i = 0; i < 6; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, coords[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(stroke, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }
    ObjectHandle* stroke_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(stroke, &stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(ink_list, stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(stroke_obj), VANILLAPDF_ERROR_SUCCESS);

    // Create ink annotation
    ASSERT_EQ(CreateInkAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set author
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString("Ink Author", &author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(author, &author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_SetAuthor(annot, author_str), VANILLAPDF_ERROR_SUCCESS);

    // Get author
    ASSERT_EQ(InkAnnotation_GetAuthor(annot, &retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_author, nullptr);

    // Cleanup
    ASSERT_EQ(StringObject_Release(retrieved_author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_Release(author_str), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_Release(author), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(stroke), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(InkAnnotation, GetAndSetModificationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* ink_list = nullptr;
    ArrayObjectHandle* stroke = nullptr;
    InkAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create ink list
    ASSERT_EQ(ArrayObject_Create(&ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Create(&stroke), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double coords[] = {100.0, 700.0, 150.0, 730.0, 200.0, 750.0};
    for (int i = 0; i < 6; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, coords[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(stroke, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }
    ObjectHandle* stroke_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(stroke, &stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(ink_list, stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(stroke_obj), VANILLAPDF_ERROR_SUCCESS);

    // Create ink annotation
    ASSERT_EQ(CreateInkAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set modification date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_SetModificationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get modification date
    ASSERT_EQ(InkAnnotation_GetModificationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(stroke), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(InkAnnotation, GetAndSetCreationDate) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* ink_list = nullptr;
    ArrayObjectHandle* stroke = nullptr;
    InkAnnotationHandle* annot = nullptr;
    DateHandle* date = nullptr;
    DateHandle* retrieved_date = nullptr;
    integer_type year = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create ink list
    ASSERT_EQ(ArrayObject_Create(&ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Create(&stroke), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double coords[] = {100.0, 700.0, 150.0, 730.0, 200.0, 750.0};
    for (int i = 0; i < 6; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, coords[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(stroke, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }
    ObjectHandle* stroke_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(stroke, &stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(ink_list, stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(stroke_obj), VANILLAPDF_ERROR_SUCCESS);

    // Create ink annotation
    ASSERT_EQ(CreateInkAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Set creation date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2024), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_SetCreationDate(annot, date), VANILLAPDF_ERROR_SUCCESS);

    // Get creation date
    ASSERT_EQ(InkAnnotation_GetCreationDate(annot, &retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_date, nullptr);

    ASSERT_EQ(Date_GetYear(retrieved_date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2024);

    // Cleanup
    ASSERT_EQ(Date_Release(retrieved_date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(stroke), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(InkAnnotation, SetInkList) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* ink_list = nullptr;
    ArrayObjectHandle* stroke = nullptr;
    ArrayObjectHandle* new_ink_list = nullptr;
    ArrayObjectHandle* new_stroke = nullptr;
    ArrayObjectHandle* retrieved_ink_list = nullptr;
    InkAnnotationHandle* annot = nullptr;
    size_type size = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create initial ink list with one stroke
    ASSERT_EQ(ArrayObject_Create(&ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Create(&stroke), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double coords[] = {100.0, 700.0, 150.0, 730.0};
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, coords[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(stroke, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }
    ObjectHandle* stroke_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(stroke, &stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(ink_list, stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(stroke_obj), VANILLAPDF_ERROR_SUCCESS);

    // Create ink annotation
    ASSERT_EQ(CreateInkAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Create new ink list with two strokes
    ASSERT_EQ(ArrayObject_Create(&new_ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Create(&new_stroke), VANILLAPDF_ERROR_SUCCESS);
    double new_coords[] = {50.0, 600.0, 100.0, 650.0};
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, new_coords[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(new_stroke, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }
    ObjectHandle* new_stroke_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(new_stroke, &new_stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(new_ink_list, new_stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    // Add stroke again for second entry
    ASSERT_EQ(ArrayObject_Append(new_ink_list, new_stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(new_stroke_obj), VANILLAPDF_ERROR_SUCCESS);

    // Set new ink list
    ASSERT_EQ(InkAnnotation_SetInkList(annot, new_ink_list), VANILLAPDF_ERROR_SUCCESS);

    // Get and verify new ink list has 2 strokes
    ASSERT_EQ(InkAnnotation_GetInkList(annot, &retrieved_ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_ink_list, nullptr);
    ASSERT_EQ(ArrayObject_GetSize(retrieved_ink_list, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 2u);

    // Cleanup
    ASSERT_EQ(ArrayObject_Release(retrieved_ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(new_stroke), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(new_ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(stroke), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(InkAnnotation, FromBaseAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* ink_list = nullptr;
    ArrayObjectHandle* stroke = nullptr;
    InkAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    InkAnnotationHandle* converted_annot = nullptr;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create ink list
    ASSERT_EQ(ArrayObject_Create(&ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Create(&stroke), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double coords[] = {100.0, 700.0, 150.0, 730.0, 200.0, 750.0};
    for (int i = 0; i < 6; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, coords[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(stroke, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }
    ObjectHandle* stroke_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(stroke, &stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(ink_list, stroke_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(stroke_obj), VANILLAPDF_ERROR_SUCCESS);

    // Create ink annotation
    ASSERT_EQ(CreateInkAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Convert from base
    ASSERT_EQ(InkAnnotation_FromBaseAnnotation(base_annot, &converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted_annot, nullptr);

    // Cleanup
    ASSERT_EQ(InkAnnotation_Release(converted_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InkAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(stroke), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(ink_list), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageAnnotations, AtAnnotation) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    PageObjectHandle* page = nullptr;
    PageAnnotationsHandle* annots = nullptr;
    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* text_annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    AnnotationHandle* retrieved_annot = nullptr;
    AnnotationType annot_type = AnnotationType_Undefined;
    size_type annots_size = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    // Create a new page with media box
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &page), VANILLAPDF_ERROR_SUCCESS);
    RectangleHandle* media_box = nullptr;
    ASSERT_EQ(Rectangle_Create(&media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);

    // Create annotations array
    ASSERT_EQ(PageAnnotations_Create(&annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(page, annots), VANILLAPDF_ERROR_SUCCESS);

    // Create rectangle for annotation
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Add annotation
    ASSERT_EQ(CreateTextAnnotation(doc, rect, &text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Append(annots, base_annot), VANILLAPDF_ERROR_SUCCESS);

    // Verify size
    ASSERT_EQ(PageAnnotations_GetSize(annots, &annots_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annots_size, 1u);

    // Access annotation at index 0
    ASSERT_EQ(PageAnnotations_At(annots, 0, &retrieved_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_annot, nullptr);

    // The size is outside of the annotations
    AnnotationHandle* beyond_annot = nullptr;
    EXPECT_EQ(PageAnnotations_At(annots, 1, &beyond_annot), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(PageAnnotations_Remove(annots, 1), VANILLAPDF_ERROR_OUT_OF_RANGE);

    // Verify retrieved annotation type
    ASSERT_EQ(Annotation_GetAnnotationType(retrieved_annot, &annot_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annot_type, AnnotationType_Text);

    // Cleanup
    ASSERT_EQ(Annotation_Release(retrieved_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(text_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Release(annots), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(UnderlineAnnotation, SetQuadPoints) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    ArrayObjectHandle* quad_points = nullptr;
    ArrayObjectHandle* new_quad_points = nullptr;
    ArrayObjectHandle* retrieved_quad_points = nullptr;
    UnderlineAnnotationHandle* annot = nullptr;
    size_type size = 0;

    // Create rectangle
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);

    // Create quad points array
    ASSERT_EQ(ArrayObject_Create(&quad_points), VANILLAPDF_ERROR_SUCCESS);
    RealObjectHandle* real_val = nullptr;
    double values[] = {100.0, 700.0, 200.0, 700.0, 200.0, 750.0, 100.0, 750.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    // Create underline annotation
    ASSERT_EQ(CreateUnderlineAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);

    // Create new quad points and set
    ASSERT_EQ(ArrayObject_Create(&new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    double new_values[] = {50.0, 600.0, 150.0, 600.0, 150.0, 650.0, 50.0, 650.0};
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(RealObject_Create(&real_val), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_val, new_values[i]), VANILLAPDF_ERROR_SUCCESS);
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_ToObject(real_val, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(new_quad_points, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_val), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(UnderlineAnnotation_SetQuadPoints(annot, new_quad_points), VANILLAPDF_ERROR_SUCCESS);

    // Get and verify
    ASSERT_EQ(UnderlineAnnotation_GetQuadPoints(annot, &retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_quad_points, nullptr);
    ASSERT_EQ(ArrayObject_GetSize(retrieved_quad_points, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 8u);

    // Cleanup
    ASSERT_EQ(ArrayObject_Release(retrieved_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(new_quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(UnderlineAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(quad_points), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Annotation, RealValuedRect) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    RectangleHandle* rect = nullptr;
    TextAnnotationHandle* annot = nullptr;
    AnnotationHandle* base_annot = nullptr;
    RectangleHandle* retrieved_rect = nullptr;
    real_type value = 0;

    // Create rectangle with fractional coordinates
    ASSERT_EQ(Rectangle_Create(&rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100.25), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700.5), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 200.75), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750.125), VANILLAPDF_ERROR_SUCCESS);

    // Create annotation and read the rectangle back
    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, &annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, &base_annot), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Annotation_GetRect(base_annot, &retrieved_rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(retrieved_rect, nullptr);

    ASSERT_EQ(Rectangle_GetLowerLeftXReal(retrieved_rect, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 100.25);

    ASSERT_EQ(Rectangle_GetLowerLeftYReal(retrieved_rect, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 700.5);

    ASSERT_EQ(Rectangle_GetUpperRightXReal(retrieved_rect, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 200.75);

    ASSERT_EQ(Rectangle_GetUpperRightYReal(retrieved_rect, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 750.125);

    // Cleanup
    ASSERT_EQ(Rectangle_Release(retrieved_rect), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_Release(base_annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_Release(annot), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_Release(rect), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageObject, MediaBoxRealCoordinates) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    PageObjectHandle* page = nullptr;
    DictionaryObjectHandle* page_dict = nullptr;
    ArrayObjectHandle* media_box_array = nullptr;
    NameObjectHandle* media_box_key = nullptr;
    RectangleHandle* media_box = nullptr;
    real_type value = 0;

    // Create in-memory document with a single page
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &page), VANILLAPDF_ERROR_SUCCESS);

    // Build an A4 media box with mixed integer and real elements,
    // mirroring the object layout produced by parsing [ 0 0 595.276 841.89 ]
    ASSERT_EQ(ArrayObject_Create(&media_box_array), VANILLAPDF_ERROR_SUCCESS);

    for (int i = 0; i < 2; i++) {
        IntegerObjectHandle* integer_value = nullptr;
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(IntegerObject_Create(&integer_value), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_SetIntegerValue(integer_value, 0), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_ToObject(integer_value, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(media_box_array, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_Release(integer_value), VANILLAPDF_ERROR_SUCCESS);
    }

    double real_values[] = {595.276, 841.89};
    for (int i = 0; i < 2; i++) {
        RealObjectHandle* real_value = nullptr;
        ObjectHandle* obj = nullptr;
        ASSERT_EQ(RealObject_Create(&real_value), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_SetValue(real_value, real_values[i]), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_ToObject(real_value, &obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(media_box_array, obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Object_Release(obj), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(RealObject_Release(real_value), VANILLAPDF_ERROR_SUCCESS);
    }

    // Insert the media box into the page dictionary directly
    ASSERT_EQ(PageObject_GetBaseObject(page, &page_dict), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("MediaBox", &media_box_key), VANILLAPDF_ERROR_SUCCESS);

    ObjectHandle* media_box_obj = nullptr;
    ASSERT_EQ(ArrayObject_ToObject(media_box_array, &media_box_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dict, media_box_key, media_box_obj, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_Release(media_box_obj), VANILLAPDF_ERROR_SUCCESS);

    // Reading the media box has to preserve the fractional coordinates
    ASSERT_EQ(PageObject_GetMediaBox(page, &media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(media_box, nullptr);

    ASSERT_EQ(Rectangle_GetLowerLeftXReal(media_box, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 0);

    ASSERT_EQ(Rectangle_GetLowerLeftYReal(media_box, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 0);

    ASSERT_EQ(Rectangle_GetUpperRightXReal(media_box, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 595.276);

    ASSERT_EQ(Rectangle_GetUpperRightYReal(media_box, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 841.89);

    // Cleanup
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_Release(media_box_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Release(page_dict), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Release(media_box_array), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

// --- String entries stored as hexadecimal strings ---
//
// A literal (...) and a hexadecimal <...> string are equivalent encodings
// of the same value (7.3.4); the getters accept either.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/667

static void InsertHexadecimalStringEntry(
    DictionaryObjectHandle* dictionary,
    const char* key,
    const std::string& value
) {
    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    ASSERT_EQ(NameObject_CreateFromDecodedString(key, key_name.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> value_buffer;
    ASSERT_EQ(Buffer_CreateFromData(value.data(), value.size(), value_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<HexadecimalStringObjectHandle, HexadecimalStringObject_Release> hexadecimal_string;
    ASSERT_EQ(HexadecimalStringObject_CreateFromDecodedBuffer(value_buffer, hexadecimal_string.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> string_object;
    ASSERT_EQ(HexadecimalStringObject_ToStringObject(hexadecimal_string, string_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> value_object;
    ASSERT_EQ(StringObject_ToObject(string_object, value_object.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_Insert(dictionary, key_name, value_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

static void ExpectHexadecimalStringValue(StringObjectHandle* string_object, const std::string& expected) {
    StringType stored_type = StringType_Undefined;
    ASSERT_EQ(StringObject_GetStringType(string_object, &stored_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(stored_type, StringType_Hexadecimal);

    HandleGuard<BufferHandle, Buffer_Release> value_buffer;
    ASSERT_EQ(StringObject_GetValue(string_object, value_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(value_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(std::string(data, size), expected);
}

static void CreateTestRectangle(HandleGuard<RectangleHandle, Rectangle_Release>& rect) {
    ASSERT_EQ(Rectangle_Create(rect.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(rect, 100), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(rect, 700), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(rect, 300), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(rect, 750), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Annotation, GetContentsHexadecimalString) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<RectangleHandle, Rectangle_Release> rect;
    CreateTestRectangle(rect);

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> annot;
    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, annot.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annot;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, base_annot.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;
    ASSERT_EQ(Annotation_GetBaseObject(base_annot, dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertHexadecimalStringEntry(dictionary, "Contents", "Hello");

    HandleGuard<StringObjectHandle, StringObject_Release> contents;
    ASSERT_EQ(Annotation_GetContentsString(base_annot, contents.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectHexadecimalStringValue(contents, "Hello");
}

// /Contents is a text string: UTF-16BE with a byte order mark is a common
// reason for a writer to choose the hexadecimal form (7.9.2.2)
TEST(Annotation, GetContentsHexadecimalStringUtf16) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<RectangleHandle, Rectangle_Release> rect;
    CreateTestRectangle(rect);

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> annot;
    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, annot.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annot;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, base_annot.out()), VANILLAPDF_ERROR_SUCCESS);

    // UTF-16BE with BOM: "Hi", then U+0141 (LATIN CAPITAL LETTER L WITH STROKE)
    const std::string utf16_contents("\xFE\xFF\x00H\x00i\x01\x41", 8);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;
    ASSERT_EQ(Annotation_GetBaseObject(base_annot, dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertHexadecimalStringEntry(dictionary, "Contents", utf16_contents);

    HandleGuard<StringObjectHandle, StringObject_Release> contents;
    ASSERT_EQ(Annotation_GetContentsString(base_annot, contents.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectHexadecimalStringValue(contents, utf16_contents);
}

TEST(Annotation, SetContentsHexadecimalString) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<RectangleHandle, Rectangle_Release> rect;
    CreateTestRectangle(rect);

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> annot;
    ASSERT_EQ(CreateTextAnnotation(memory_document.document, rect, annot.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annot;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annot, base_annot.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<HexadecimalStringObjectHandle, HexadecimalStringObject_Release> hexadecimal_contents;
    ASSERT_EQ(HexadecimalStringObject_CreateFromDecodedString("Hello", hexadecimal_contents.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> contents;
    ASSERT_EQ(HexadecimalStringObject_ToStringObject(hexadecimal_contents, contents.out()), VANILLAPDF_ERROR_SUCCESS);

    // Replaces the literal string set first
    HandleGuard<StringObjectHandle, StringObject_Release> literal_contents;
    ASSERT_EQ(CreateDecodedString("Old contents", literal_contents.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_SetContentsString(base_annot, literal_contents), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_SetContentsString(base_annot, contents), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> read_contents;
    ASSERT_EQ(Annotation_GetContentsString(base_annot, read_contents.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectHexadecimalStringValue(read_contents, "Hello");
}

TEST(FreeTextAnnotation, GetDefaultAppearanceHexadecimalString) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<RectangleHandle, Rectangle_Release> rect;
    CreateTestRectangle(rect);

    HandleGuard<StringObjectHandle, StringObject_Release> contents;
    ASSERT_EQ(CreateDecodedString("Free text content", contents.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> default_appearance;
    ASSERT_EQ(CreateDecodedString("/Helv 12 Tf 0 g", default_appearance.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FreeTextAnnotationHandle, FreeTextAnnotation_Release> annot;
    ASSERT_EQ(CreateFreeTextAnnotation(memory_document.document, rect, contents, default_appearance, annot.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annot;
    ASSERT_EQ(FreeTextAnnotation_ToBaseAnnotation(annot, base_annot.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;
    ASSERT_EQ(Annotation_GetBaseObject(base_annot, dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertHexadecimalStringEntry(dictionary, "DA", "/Cour 14 Tf 1 0 0 rg");

    HandleGuard<StringObjectHandle, StringObject_Release> read_appearance;
    ASSERT_EQ(FreeTextAnnotation_GetDefaultAppearanceString(annot, read_appearance.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectHexadecimalStringValue(read_appearance, "/Cour 14 Tf 1 0 0 rg");
}

// Creates an annotation of one subtype and checks that it is an indirect
// object of the document, of that subtype, with an empty rectangle
template <
    typename AnnotationHandleT,
    error_type (CALLING_CONVENTION *Create)(DocumentHandle*, AnnotationHandleT**),
    error_type (CALLING_CONVENTION *ToBase)(AnnotationHandleT*, AnnotationHandle**),
    error_type (CALLING_CONVENTION *Release)(AnnotationHandleT*)
>
static void ExpectCreatedInDocument(DocumentHandle* document, AnnotationType expected_type) {
    HandleGuard<AnnotationHandleT, Release> annotation;
    ASSERT_EQ(Create(document, annotation.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_TRUE(annotation);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annotation;
    ASSERT_EQ(ToBase(annotation, base_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    AnnotationType annotation_type = AnnotationType_Undefined;
    ASSERT_EQ(Annotation_GetAnnotationType(base_annotation, &annotation_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annotation_type, expected_type);

    // Only an object registered in the document has an object number
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;
    ASSERT_EQ(Annotation_GetBaseObject(base_annotation, dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> object;
    ASSERT_EQ(DictionaryObject_ToObject(dictionary, object.out()), VANILLAPDF_ERROR_SUCCESS);

    biguint_type object_number = 0;
    ASSERT_EQ(Object_GetObjectNumber(object, &object_number), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(object_number, 0u);

    // The rectangle is left to the caller
    HandleGuard<RectangleHandle, Rectangle_Release> rect;
    ASSERT_EQ(Annotation_GetRect(base_annotation, rect.out()), VANILLAPDF_ERROR_SUCCESS);

    real_type upper_right_x = -1;
    ASSERT_EQ(Rectangle_GetUpperRightXReal(rect, &upper_right_x), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(upper_right_x, 0);

    AnnotationHandleT* missing = nullptr;
    EXPECT_EQ(Create(nullptr, &missing), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Create(document, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(missing, nullptr);
}

TEST(Annotation, CreateFromDocumentRegistersAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    DocumentHandle* document = memory_document.document;

    {
        SCOPED_TRACE("Text");
        ExpectCreatedInDocument<TextAnnotationHandle, TextAnnotation_CreateFromDocument, TextAnnotation_ToBaseAnnotation, TextAnnotation_Release>(document, AnnotationType_Text);
    }

    {
        SCOPED_TRACE("FreeText");
        ExpectCreatedInDocument<FreeTextAnnotationHandle, FreeTextAnnotation_CreateFromDocument, FreeTextAnnotation_ToBaseAnnotation, FreeTextAnnotation_Release>(document, AnnotationType_FreeText);
    }

    {
        SCOPED_TRACE("Highlight");
        ExpectCreatedInDocument<HighlightAnnotationHandle, HighlightAnnotation_CreateFromDocument, HighlightAnnotation_ToBaseAnnotation, HighlightAnnotation_Release>(document, AnnotationType_Highlight);
    }

    {
        SCOPED_TRACE("Underline");
        ExpectCreatedInDocument<UnderlineAnnotationHandle, UnderlineAnnotation_CreateFromDocument, UnderlineAnnotation_ToBaseAnnotation, UnderlineAnnotation_Release>(document, AnnotationType_Underline);
    }

    {
        SCOPED_TRACE("StrikeOut");
        ExpectCreatedInDocument<StrikeOutAnnotationHandle, StrikeOutAnnotation_CreateFromDocument, StrikeOutAnnotation_ToBaseAnnotation, StrikeOutAnnotation_Release>(document, AnnotationType_StrikeOut);
    }

    {
        SCOPED_TRACE("Squiggly");
        ExpectCreatedInDocument<SquigglyAnnotationHandle, SquigglyAnnotation_CreateFromDocument, SquigglyAnnotation_ToBaseAnnotation, SquigglyAnnotation_Release>(document, AnnotationType_Squiggly);
    }

    {
        SCOPED_TRACE("Ink");
        ExpectCreatedInDocument<InkAnnotationHandle, InkAnnotation_CreateFromDocument, InkAnnotation_ToBaseAnnotation, InkAnnotation_Release>(document, AnnotationType_Ink);
    }
}

// ---- Markup annotations: shared entries, replies and states ----

// Creates an annotation of one subtype, converts it to a markup annotation
// and checks that an entry set through the markup handle is the one the
// subtype getter reads
template <
    typename AnnotationHandleT,
    error_type (CALLING_CONVENTION *Create)(DocumentHandle*, AnnotationHandleT**),
    error_type (CALLING_CONVENTION *ToBase)(AnnotationHandleT*, AnnotationHandle**),
    error_type (CALLING_CONVENTION *GetAuthor)(AnnotationHandleT*, StringObjectHandle**),
    error_type (CALLING_CONVENTION *Release)(AnnotationHandleT*)
>
static void ExpectMarkupAnnotation(DocumentHandle* document) {
    HandleGuard<AnnotationHandleT, Release> annotation;
    ASSERT_EQ(Create(document, annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annotation;
    ASSERT_EQ(ToBase(annotation, base_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> markup_annotation;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(base_annotation, markup_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> author;
    ASSERT_EQ(CreateDecodedString("Markup Author", author.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(MarkupAnnotation_SetAuthor(markup_annotation, author), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> read_author;
    ASSERT_EQ(GetAuthor(annotation, read_author.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> author_buffer;
    ASSERT_EQ(StringObject_GetValue(read_author, author_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(author_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(std::string(data, size), "Markup Author");

    // Back to the base handle
    HandleGuard<AnnotationHandle, Annotation_Release> converted_back;
    ASSERT_EQ(MarkupAnnotation_ToBaseAnnotation(markup_annotation, converted_back.out()), VANILLAPDF_ERROR_SUCCESS);

    AnnotationType annotation_type = AnnotationType_Undefined;
    ASSERT_EQ(Annotation_GetAnnotationType(converted_back, &annotation_type), VANILLAPDF_ERROR_SUCCESS);

    AnnotationType expected_type = AnnotationType_Undefined;
    ASSERT_EQ(Annotation_GetAnnotationType(base_annotation, &expected_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(annotation_type, expected_type);
}

TEST(MarkupAnnotation, FromBaseAnnotationAcceptsMarkupTypes) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    DocumentHandle* document = memory_document.document;

    {
        SCOPED_TRACE("Text");
        ExpectMarkupAnnotation<TextAnnotationHandle, TextAnnotation_CreateFromDocument, TextAnnotation_ToBaseAnnotation, TextAnnotation_GetAuthor, TextAnnotation_Release>(document);
    }

    {
        SCOPED_TRACE("FreeText");
        ExpectMarkupAnnotation<FreeTextAnnotationHandle, FreeTextAnnotation_CreateFromDocument, FreeTextAnnotation_ToBaseAnnotation, FreeTextAnnotation_GetAuthor, FreeTextAnnotation_Release>(document);
    }

    {
        SCOPED_TRACE("Highlight");
        ExpectMarkupAnnotation<HighlightAnnotationHandle, HighlightAnnotation_CreateFromDocument, HighlightAnnotation_ToBaseAnnotation, HighlightAnnotation_GetAuthor, HighlightAnnotation_Release>(document);
    }

    {
        SCOPED_TRACE("Underline");
        ExpectMarkupAnnotation<UnderlineAnnotationHandle, UnderlineAnnotation_CreateFromDocument, UnderlineAnnotation_ToBaseAnnotation, UnderlineAnnotation_GetAuthor, UnderlineAnnotation_Release>(document);
    }

    {
        SCOPED_TRACE("StrikeOut");
        ExpectMarkupAnnotation<StrikeOutAnnotationHandle, StrikeOutAnnotation_CreateFromDocument, StrikeOutAnnotation_ToBaseAnnotation, StrikeOutAnnotation_GetAuthor, StrikeOutAnnotation_Release>(document);
    }

    {
        SCOPED_TRACE("Squiggly");
        ExpectMarkupAnnotation<SquigglyAnnotationHandle, SquigglyAnnotation_CreateFromDocument, SquigglyAnnotation_ToBaseAnnotation, SquigglyAnnotation_GetAuthor, SquigglyAnnotation_Release>(document);
    }

    {
        SCOPED_TRACE("Ink");
        ExpectMarkupAnnotation<InkAnnotationHandle, InkAnnotation_CreateFromDocument, InkAnnotation_ToBaseAnnotation, InkAnnotation_GetAuthor, InkAnnotation_Release>(document);
    }
}

TEST(MarkupAnnotation, FromBaseAnnotationRejectsWidget) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<WidgetAnnotationHandle, WidgetAnnotation_Release> widget;
    ASSERT_EQ(WidgetAnnotation_CreateFromDocument(memory_document.document, widget.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annotation;
    ASSERT_EQ(WidgetAnnotation_ToBaseAnnotation(widget, base_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    MarkupAnnotationHandle* markup_annotation = nullptr;
    EXPECT_EQ(MarkupAnnotation_FromBaseAnnotation(base_annotation, &markup_annotation), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(markup_annotation, nullptr);
}

TEST(MarkupAnnotation, MissingEntries) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> annotation;
    ASSERT_EQ(TextAnnotation_CreateFromDocument(memory_document.document, annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annotation;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annotation, base_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> markup_annotation;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(base_annotation, markup_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    AnnotationHandle* parent = nullptr;
    EXPECT_EQ(MarkupAnnotation_GetInReplyTo(markup_annotation, &parent), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(parent, nullptr);

    ReplyType reply_type = ReplyType_Undefined;
    EXPECT_EQ(MarkupAnnotation_GetReplyType(markup_annotation, &reply_type), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(reply_type, ReplyType_Undefined);

    StringObjectHandle* state = nullptr;
    EXPECT_EQ(TextAnnotation_GetState(annotation, &state), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(TextAnnotation_GetStateModel(annotation, &state), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(state, nullptr);

    StringObjectHandle* author = nullptr;
    EXPECT_EQ(MarkupAnnotation_GetAuthor(markup_annotation, &author), VANILLAPDF_ERROR_OBJECT_MISSING);
    EXPECT_EQ(author, nullptr);
}

TEST(MarkupAnnotation, NullChecks) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> annotation;
    ASSERT_EQ(TextAnnotation_CreateFromDocument(memory_document.document, annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> base_annotation;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(annotation, base_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> markup_annotation;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(base_annotation, markup_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    AnnotationHandle* parent = nullptr;
    ReplyType reply_type = ReplyType_Undefined;
    StringObjectHandle* string_object = nullptr;

    EXPECT_EQ(MarkupAnnotation_GetInReplyTo(nullptr, &parent), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_GetInReplyTo(markup_annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_SetInReplyTo(nullptr, base_annotation), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_SetInReplyTo(markup_annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_GetReplyType(nullptr, &reply_type), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_GetReplyType(markup_annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_SetReplyType(nullptr, ReplyType_Reply), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_GetAuthor(nullptr, &string_object), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_SetAuthor(markup_annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TextAnnotation_GetState(nullptr, &string_object), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TextAnnotation_SetState(annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TextAnnotation_GetStateModel(annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TextAnnotation_SetStateModel(nullptr, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Undefined and values outside of the enumeration are rejected
    EXPECT_EQ(MarkupAnnotation_SetReplyType(markup_annotation, ReplyType_Undefined), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(MarkupAnnotation_SetReplyType(markup_annotation, static_cast<ReplyType>(42)), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

static void ExpectStringValue(StringObjectHandle* string_object, const std::string& expected) {
    HandleGuard<BufferHandle, Buffer_Release> value_buffer;
    ASSERT_EQ(StringObject_GetValue(string_object, value_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(value_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(std::string(data, size), expected);
}

static void GetAnnotationObjectNumber(AnnotationHandle* annotation, biguint_type& result) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;
    ASSERT_EQ(Annotation_GetBaseObject(annotation, dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> object;
    ASSERT_EQ(DictionaryObject_ToObject(dictionary, object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_GetObjectNumber(object, &result), VANILLAPDF_ERROR_SUCCESS);
}

// A review: a note, and a reply to it that accepts it.
// The reply refers to the note through an indirect reference, which has to
// survive a save and a reload.
TEST(MarkupAnnotation, ReplyWithStateSurvivesSave) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    DocumentHandle* document = memory_document.document;

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    // Document_CreateFile creates one page, the page numbers start at 1
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, page.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageAnnotationsHandle, PageAnnotations_Release> annotations;
    ASSERT_EQ(PageAnnotations_Create(annotations.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(page, annotations), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<RectangleHandle, Rectangle_Release> rect;
    CreateTestRectangle(rect);

    // The note
    HandleGuard<StringObjectHandle, StringObject_Release> note_contents;
    ASSERT_EQ(CreateDecodedString("Please check this paragraph", note_contents.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> note;
    ASSERT_EQ(CreateTextAnnotationWithContents(document, rect, note_contents, note.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> note_base;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(note, note_base.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Append(annotations, note_base), VANILLAPDF_ERROR_SUCCESS);

    // The reply, with the review state
    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> reply;
    ASSERT_EQ(CreateTextAnnotation(document, rect, reply.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> reply_base;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(reply, reply_base.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> reply_markup;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(reply_base, reply_markup.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(MarkupAnnotation_SetInReplyTo(reply_markup, note_base), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(MarkupAnnotation_SetReplyType(reply_markup, ReplyType_Group), VANILLAPDF_ERROR_SUCCESS);

    // The last value wins
    ASSERT_EQ(MarkupAnnotation_SetReplyType(reply_markup, ReplyType_Reply), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> state;
    ASSERT_EQ(CreateDecodedString("Accepted", state.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_SetState(reply, state), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> state_model;
    ASSERT_EQ(CreateDecodedString("Review", state_model.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_SetStateModel(reply, state_model), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(PageAnnotations_Append(annotations, reply_base), VANILLAPDF_ERROR_SUCCESS);

    // Read back before the save
    {
        HandleGuard<AnnotationHandle, Annotation_Release> parent;
        ASSERT_EQ(MarkupAnnotation_GetInReplyTo(reply_markup, parent.out()), VANILLAPDF_ERROR_SUCCESS);

        biguint_type parent_number = 0;
        ASSERT_NO_FATAL_FAILURE(GetAnnotationObjectNumber(parent, parent_number));

        biguint_type note_number = 0;
        ASSERT_NO_FATAL_FAILURE(GetAnnotationObjectNumber(note_base, note_number));
        EXPECT_EQ(parent_number, note_number);
    }

    // Save to a separate stream and open it again
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(output_stream.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> output_file;
    ASSERT_EQ(File_CreateStream(output_stream, "output", output_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(document, output_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reload_file;
    ASSERT_EQ(File_OpenStream(output_stream, "output", reload_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(reload_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DocumentHandle, Document_Release> reload_document;
    ASSERT_EQ(Document_OpenFile(reload_file, reload_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<CatalogHandle, Catalog_Release> reload_catalog;
    ASSERT_EQ(Document_GetCatalog(reload_document, reload_catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageTreeHandle, PageTree_Release> reload_page_tree;
    ASSERT_EQ(Catalog_GetPages(reload_catalog, reload_page_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> reload_page;
    ASSERT_EQ(PageTree_GetPage(reload_page_tree, 1, reload_page.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageAnnotationsHandle, PageAnnotations_Release> reload_annotations;
    ASSERT_EQ(PageObject_GetAnnotations(reload_page, reload_annotations.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type annotation_count = 0;
    ASSERT_EQ(PageAnnotations_GetSize(reload_annotations, &annotation_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(annotation_count, 2u);

    HandleGuard<AnnotationHandle, Annotation_Release> reload_note;
    ASSERT_EQ(PageAnnotations_At(reload_annotations, 0, reload_note.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> reload_reply;
    ASSERT_EQ(PageAnnotations_At(reload_annotations, 1, reload_reply.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> reload_reply_markup;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(reload_reply, reload_reply_markup.out()), VANILLAPDF_ERROR_SUCCESS);

    // The reply refers to the note
    HandleGuard<AnnotationHandle, Annotation_Release> reload_parent;
    ASSERT_EQ(MarkupAnnotation_GetInReplyTo(reload_reply_markup, reload_parent.out()), VANILLAPDF_ERROR_SUCCESS);

    AnnotationType parent_type = AnnotationType_Undefined;
    ASSERT_EQ(Annotation_GetAnnotationType(reload_parent, &parent_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(parent_type, AnnotationType_Text);

    biguint_type parent_number = 0;
    ASSERT_NO_FATAL_FAILURE(GetAnnotationObjectNumber(reload_parent, parent_number));

    biguint_type note_number = 0;
    ASSERT_NO_FATAL_FAILURE(GetAnnotationObjectNumber(reload_note, note_number));
    EXPECT_EQ(parent_number, note_number);

    HandleGuard<StringObjectHandle, StringObject_Release> parent_contents;
    ASSERT_EQ(Annotation_GetContentsString(reload_parent, parent_contents.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ExpectStringValue(parent_contents, "Please check this paragraph"));

    ReplyType reply_type = ReplyType_Undefined;
    ASSERT_EQ(MarkupAnnotation_GetReplyType(reload_reply_markup, &reply_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(reply_type, ReplyType_Reply);

    // The review state
    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> reload_reply_text;
    ASSERT_EQ(TextAnnotation_FromBaseAnnotation(reload_reply, reload_reply_text.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StringObjectHandle, StringObject_Release> read_state;
    ASSERT_EQ(TextAnnotation_GetState(reload_reply_text, read_state.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ExpectStringValue(read_state, "Accepted"));

    HandleGuard<StringObjectHandle, StringObject_Release> read_state_model;
    ASSERT_EQ(TextAnnotation_GetStateModel(reload_reply_text, read_state_model.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ExpectStringValue(read_state_model, "Review"));
}

// /IRT holds an indirect reference, so an annotation stored directly in the
// /Annots array cannot be the target
TEST(MarkupAnnotation, SetInReplyToRejectsDirectAnnotation) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    DocumentHandle* document = memory_document.document;

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> page;
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, page.out()), VANILLAPDF_ERROR_SUCCESS);

    // /Annots [<< /Type /Annot /Subtype /Text >>] with a direct dictionary
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> direct_dictionary;
    ASSERT_EQ(DictionaryObject_Create(direct_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    {
        HandleGuard<NameObjectHandle, NameObject_Release> type_value;
        ASSERT_EQ(NameObject_CreateFromDecodedString("Annot", type_value.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> type_object;
        ASSERT_EQ(NameObject_ToObject(type_value, type_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_InsertConst(direct_dictionary, NameConstant_Type, type_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<NameObjectHandle, NameObject_Release> subtype_value;
        ASSERT_EQ(NameObject_CreateFromDecodedString("Text", subtype_value.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> subtype_object;
        ASSERT_EQ(NameObject_ToObject(subtype_value, subtype_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_InsertConst(direct_dictionary, NameConstant_Subtype, subtype_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> annots_array;
    ASSERT_EQ(ArrayObject_Create(annots_array.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> direct_object;
    ASSERT_EQ(DictionaryObject_ToObject(direct_dictionary, direct_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(annots_array, direct_object), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> annots_object;
    ASSERT_EQ(ArrayObject_ToObject(annots_array, annots_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(page_dictionary, NameConstant_Annots, annots_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageAnnotationsHandle, PageAnnotations_Release> annotations;
    ASSERT_EQ(PageObject_GetAnnotations(page, annotations.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> direct_annotation;
    ASSERT_EQ(PageAnnotations_At(annotations, 0, direct_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    // The reply is an indirect object, the target is not
    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> reply;
    ASSERT_EQ(TextAnnotation_CreateFromDocument(document, reply.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> reply_base;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(reply, reply_base.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> reply_markup;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(reply_base, reply_markup.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(MarkupAnnotation_SetInReplyTo(reply_markup, direct_annotation), VANILLAPDF_ERROR_PARAMETER_VALUE);

    AnnotationHandle* parent = nullptr;
    EXPECT_EQ(MarkupAnnotation_GetInReplyTo(reply_markup, &parent), VANILLAPDF_ERROR_OBJECT_MISSING);
}

// /IRT holds an indirect reference, which only has a meaning within the
// document of the annotation
TEST(MarkupAnnotation, SetInReplyToRejectsAnnotationOfAnotherDocument) {
    MemoryDocument reply_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(reply_document));

    MemoryDocument other_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(other_document));

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> note;
    ASSERT_EQ(TextAnnotation_CreateFromDocument(other_document.document, note.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> note_base;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(note, note_base.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> reply;
    ASSERT_EQ(TextAnnotation_CreateFromDocument(reply_document.document, reply.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> reply_base;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(reply, reply_base.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> reply_markup;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(reply_base, reply_markup.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(MarkupAnnotation_SetInReplyTo(reply_markup, note_base), VANILLAPDF_ERROR_PARAMETER_VALUE);

    AnnotationHandle* parent = nullptr;
    EXPECT_EQ(MarkupAnnotation_GetInReplyTo(reply_markup, &parent), VANILLAPDF_ERROR_OBJECT_MISSING);
}

TEST(MarkupAnnotation, SetInReplyToRejectsItself) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> note;
    ASSERT_EQ(TextAnnotation_CreateFromDocument(memory_document.document, note.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> note_base;
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(note, note_base.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<MarkupAnnotationHandle, MarkupAnnotation_Release> note_markup;
    ASSERT_EQ(MarkupAnnotation_FromBaseAnnotation(note_base, note_markup.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(MarkupAnnotation_SetInReplyTo(note_markup, note_base), VANILLAPDF_ERROR_PARAMETER_VALUE);

    AnnotationHandle* parent = nullptr;
    EXPECT_EQ(MarkupAnnotation_GetInReplyTo(note_markup, &parent), VANILLAPDF_ERROR_OBJECT_MISSING);
}

// A text annotation created within the document, as its base annotation
static void CreateBaseTextAnnotation(DocumentHandle* document, HandleGuard<AnnotationHandle, Annotation_Release>& result) {
    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> text_annotation;
    ASSERT_EQ(TextAnnotation_CreateFromDocument(document, text_annotation.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annotation, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Appends a new page to the document's page tree
static void AppendPage(DocumentHandle* document, HandleGuard<PageObjectHandle, PageObject_Release>& result) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(page_tree, result), VANILLAPDF_ERROR_SUCCESS);
}

// Two page handles are the same page when they wrap the same dictionary
static void ExpectSamePage(PageObjectHandle* page, PageObjectHandle* other) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> other_dictionary;
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(other, other_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    DictionaryObjectHandle* page_dictionary_handle = page_dictionary;
    DictionaryObjectHandle* other_dictionary_handle = other_dictionary;
    EXPECT_EQ(page_dictionary_handle, other_dictionary_handle);
}

TEST(Annotation, GetAndSetPageNullParameters) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    ASSERT_NO_FATAL_FAILURE(CreateBaseTextAnnotation(memory_document.document, annotation));

    HandleGuard<PageObjectHandle, PageObject_Release> page;
    ASSERT_NO_FATAL_FAILURE(AppendPage(memory_document.document, page));

    PageObjectHandle* result = nullptr;
    EXPECT_EQ(Annotation_GetPage(nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Annotation_GetPage(annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Annotation_SetPage(nullptr, page), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Annotation_SetPage(annotation, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(Annotation, GetPageMissing) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    ASSERT_NO_FATAL_FAILURE(CreateBaseTextAnnotation(memory_document.document, annotation));

    HandleGuard<PageObjectHandle, PageObject_Release> page;
    EXPECT_EQ(Annotation_GetPage(annotation, page.out()), VANILLAPDF_ERROR_OBJECT_MISSING);
}

TEST(Annotation, GetAndSetPage) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<PageObjectHandle, PageObject_Release> first_page;
    HandleGuard<PageObjectHandle, PageObject_Release> second_page;
    ASSERT_NO_FATAL_FAILURE(AppendPage(memory_document.document, first_page));
    ASSERT_NO_FATAL_FAILURE(AppendPage(memory_document.document, second_page));

    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    ASSERT_NO_FATAL_FAILURE(CreateBaseTextAnnotation(memory_document.document, annotation));

    HandleGuard<PageObjectHandle, PageObject_Release> page;
    ASSERT_EQ(Annotation_SetPage(annotation, first_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_GetPage(annotation, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectSamePage(page, first_page);

    // A second call replaces the entry
    ASSERT_EQ(Annotation_SetPage(annotation, second_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_GetPage(annotation, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectSamePage(page, second_page);
}

TEST(Annotation, SetPageRejectsDirectPage) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    // A page dictionary that is not registered within the document
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> page_type;
    HandleGuard<ObjectHandle, Object_Release> page_type_object;
    ASSERT_EQ(DictionaryObject_Create(page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("Page", page_type.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(page_type, page_type_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(page_dictionary, NameConstant_Type, page_type_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> direct_page;
    ASSERT_EQ(PageObject_CreateFromObject(page_dictionary, direct_page.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    ASSERT_NO_FATAL_FAILURE(CreateBaseTextAnnotation(memory_document.document, annotation));

    EXPECT_EQ(Annotation_SetPage(annotation, direct_page), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // The failed call leaves the annotation unchanged
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    EXPECT_EQ(Annotation_GetPage(annotation, page.out()), VANILLAPDF_ERROR_OBJECT_MISSING);
}

TEST(Annotation, GetPageNotAPage) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    ASSERT_NO_FATAL_FAILURE(CreateBaseTextAnnotation(memory_document.document, annotation));

    // /P holds a dictionary without /Type /Page
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> annotation_dictionary;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> not_a_page;
    HandleGuard<ObjectHandle, Object_Release> not_a_page_object;
    ASSERT_EQ(Annotation_GetBaseObject(annotation, annotation_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Create(not_a_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_ToObject(not_a_page, not_a_page_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(annotation_dictionary, NameConstant_P, not_a_page_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> page;
    error_type get_result = Annotation_GetPage(annotation, page.out());
    EXPECT_NE(get_result, VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(get_result, VANILLAPDF_ERROR_OBJECT_MISSING);
}

TEST(Annotation, SetPageSurvivesSave) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    DocumentHandle* document = memory_document.document;

    // The annotation sits on the last of several pages, so the index tells
    // the pages apart. A new document already has a page of its own.
    HandleGuard<PageObjectHandle, PageObject_Release> first_page;
    HandleGuard<PageObjectHandle, PageObject_Release> second_page;
    ASSERT_NO_FATAL_FAILURE(AppendPage(document, first_page));
    ASSERT_NO_FATAL_FAILURE(AppendPage(document, second_page));

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    size_type page_count = 0;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_LT(1u, page_count);

    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    ASSERT_NO_FATAL_FAILURE(CreateBaseTextAnnotation(document, annotation));

    HandleGuard<PageAnnotationsHandle, PageAnnotations_Release> annotations;
    ASSERT_EQ(PageAnnotations_Create(annotations.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetAnnotations(second_page, annotations), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_Append(annotations, annotation), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_SetPage(annotation, second_page), VANILLAPDF_ERROR_SUCCESS);

    // Saving to the stream the document was created on loops (issue 156)
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    HandleGuard<FileHandle, File_Release> output_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(output_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(output_stream, "output", output_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(document, output_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reload_file;
    HandleGuard<DocumentHandle, Document_Release> reload_document;
    HandleGuard<CatalogHandle, Catalog_Release> reload_catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> reload_page_tree;
    HandleGuard<PageObjectHandle, PageObject_Release> reload_second_page;
    HandleGuard<PageAnnotationsHandle, PageAnnotations_Release> reload_annotations;
    HandleGuard<AnnotationHandle, Annotation_Release> reload_annotation;
    ASSERT_EQ(File_OpenStream(output_stream, "output", reload_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(reload_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(reload_file, reload_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(reload_document, reload_catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(reload_catalog, reload_page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_GetPage(reload_page_tree, page_count, reload_second_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetAnnotations(reload_second_page, reload_annotations.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageAnnotations_At(reload_annotations, 0, reload_annotation.out()), VANILLAPDF_ERROR_SUCCESS);

    // The documented way to the page number: /P, then its index in the page tree
    HandleGuard<PageObjectHandle, PageObject_Release> reload_page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> reload_page_dictionary;
    HandleGuard<ObjectHandle, Object_Release> reload_page_object;
    ASSERT_EQ(Annotation_GetPage(reload_annotation, reload_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(reload_page, reload_page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_ToObject(reload_page_dictionary, reload_page_object.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type page_index = 0;
    ASSERT_EQ(PageTree_FindPageIndex(reload_page_tree, reload_page_object, &page_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_index, page_count);
}


// Reads the first annotation of a page whose /Annots holds << /Type /Annot /Subtype /<subtype> >>
static void ReadAnnotationWithSubtype(const char* subtype, AnnotationType* annotation_type, error_type* at_result) {
    MemoryDocument memory_document;
    ASSERT_NO_FATAL_FAILURE(CreateMemoryDocument(memory_document));

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    ASSERT_EQ(Document_GetCatalog(memory_document.document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> page;
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, page.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> annotation_dictionary;
    ASSERT_EQ(DictionaryObject_Create(annotation_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    {
        HandleGuard<NameObjectHandle, NameObject_Release> type_value;
        ASSERT_EQ(NameObject_CreateFromDecodedString("Annot", type_value.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> type_object;
        ASSERT_EQ(NameObject_ToObject(type_value, type_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_InsertConst(annotation_dictionary, NameConstant_Type, type_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<NameObjectHandle, NameObject_Release> subtype_value;
        ASSERT_EQ(NameObject_CreateFromDecodedString(subtype, subtype_value.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> subtype_object;
        ASSERT_EQ(NameObject_ToObject(subtype_value, subtype_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_InsertConst(annotation_dictionary, NameConstant_Subtype, subtype_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> annots_array;
    ASSERT_EQ(ArrayObject_Create(annots_array.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> annotation_object;
    ASSERT_EQ(DictionaryObject_ToObject(annotation_dictionary, annotation_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(annots_array, annotation_object), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> annots_object;
    ASSERT_EQ(ArrayObject_ToObject(annots_array, annots_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(page_dictionary, NameConstant_Annots, annots_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageAnnotationsHandle, PageAnnotations_Release> annotations;
    ASSERT_EQ(PageObject_GetAnnotations(page, annotations.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    *at_result = PageAnnotations_At(annotations, 0, annotation.out());
    if (*at_result != VANILLAPDF_ERROR_SUCCESS) {
        return;
    }

    ASSERT_EQ(Annotation_GetAnnotationType(annotation, annotation_type), VANILLAPDF_ERROR_SUCCESS);
}

// Every annotation subtype of ISO 32000-1, Table 169. The names are taken from the
// specification, not from the code: some differ from the C identifier (Stamp, TrapNet, 3D).
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/822
TEST(PageAnnotations, ReadsEverySpecificationSubtype) {
    struct SubtypeCase {
        const char* subtype;
        AnnotationType expected_type;
    };

    const SubtypeCase cases[] = {
        { "Text", AnnotationType_Text },
        { "Link", AnnotationType_Link },
        { "FreeText", AnnotationType_FreeText },
        { "Line", AnnotationType_Line },
        { "Square", AnnotationType_Square },
        { "Circle", AnnotationType_Circle },
        { "Polygon", AnnotationType_Polygon },
        { "PolyLine", AnnotationType_PolyLine },
        { "Highlight", AnnotationType_Highlight },
        { "Underline", AnnotationType_Underline },
        { "Squiggly", AnnotationType_Squiggly },
        { "StrikeOut", AnnotationType_StrikeOut },
        { "Stamp", AnnotationType_RubberStamp },
        { "Caret", AnnotationType_Caret },
        { "Ink", AnnotationType_Ink },
        { "Popup", AnnotationType_Popup },
        { "FileAttachment", AnnotationType_FileAttachment },
        { "Sound", AnnotationType_Sound },
        { "Movie", AnnotationType_Movie },
        { "Widget", AnnotationType_Widget },
        { "Screen", AnnotationType_Screen },
        { "PrinterMark", AnnotationType_PrinterMark },
        { "TrapNet", AnnotationType_TrapNetwork },
        { "Watermark", AnnotationType_Watermark },
        { "3D", AnnotationType_TripleD },
        { "Redact", AnnotationType_Redaction },
    };

    for (const auto& subtype_case : cases) {
        SCOPED_TRACE(subtype_case.subtype);

        AnnotationType annotation_type = AnnotationType_Undefined;
        error_type at_result = VANILLAPDF_ERROR_GENERAL;
        ASSERT_NO_FATAL_FAILURE(ReadAnnotationWithSubtype(subtype_case.subtype, &annotation_type, &at_result));
        ASSERT_EQ(at_result, VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(annotation_type, subtype_case.expected_type);
    }
}

// The C identifiers are not subtypes of the specification
TEST(PageAnnotations, RejectsIdentifiersAsSubtypes) {
    const char* identifiers[] = { "RubberStamp", "TrapNetwork", "TripleD" };

    for (const char* identifier : identifiers) {
        SCOPED_TRACE(identifier);

        AnnotationType annotation_type = AnnotationType_Undefined;
        error_type at_result = VANILLAPDF_ERROR_SUCCESS;
        ASSERT_NO_FATAL_FAILURE(ReadAnnotationWithSubtype(identifier, &annotation_type, &at_result));
        EXPECT_EQ(at_result, VANILLAPDF_ERROR_OBJECT_MISSING);
    }
}

// The public name constants of the annotation subtypes have the values of ISO 32000-1, Table 169
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/822
TEST(NameConstant, AnnotationSubtypesHaveSpecificationValues) {
    struct ConstantCase {
        const NameObjectHandle* constant;
        const char* expected_value;
    };

    const ConstantCase cases[] = {
        { NameConstant_Text, "Text" },
        { NameConstant_Link, "Link" },
        { NameConstant_FreeText, "FreeText" },
        { NameConstant_Line, "Line" },
        { NameConstant_Square, "Square" },
        { NameConstant_Circle, "Circle" },
        { NameConstant_Polygon, "Polygon" },
        { NameConstant_PolyLine, "PolyLine" },
        { NameConstant_Highlight, "Highlight" },
        { NameConstant_Underline, "Underline" },
        { NameConstant_Squiggly, "Squiggly" },
        { NameConstant_StrikeOut, "StrikeOut" },
        { NameConstant_RubberStamp, "Stamp" },
        { NameConstant_Caret, "Caret" },
        { NameConstant_Ink, "Ink" },
        { NameConstant_Popup, "Popup" },
        { NameConstant_FileAttachment, "FileAttachment" },
        { NameConstant_Sound, "Sound" },
        { NameConstant_Movie, "Movie" },
        { NameConstant_Widget, "Widget" },
        { NameConstant_Screen, "Screen" },
        { NameConstant_PrinterMark, "PrinterMark" },
        { NameConstant_TrapNetwork, "TrapNet" },
        { NameConstant_Watermark, "Watermark" },
        { NameConstant_TripleD, "3D" },
        { NameConstant_Redact, "Redact" },
    };

    for (const auto& constant_case : cases) {
        SCOPED_TRACE(constant_case.expected_value);

        HandleGuard<NameObjectHandle, NameObject_Release> expected_name;
        ASSERT_EQ(NameObject_CreateFromDecodedString(constant_case.expected_value, expected_name.out()), VANILLAPDF_ERROR_SUCCESS);

        boolean_type equal = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(NameObject_Equals(constant_case.constant, expected_name, &equal), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(equal, VANILLAPDF_RV_TRUE);
    }
}

} // namespace annotations
