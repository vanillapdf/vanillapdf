#include "sweep.h"

#include <string>

namespace fault_injection {

// A one page document, written by the library itself. It is saved into a
// separate stream, saving into the stream the document was created in loops
// forever, see https://github.com/vanillapdf/vanillapdf/issues/156
static void CreateDocumentData(BufferHandle** result) {
    StreamGuard stream;
    FileGuard file;
    StreamGuard destination_stream;
    FileGuard destination_file;
    DocumentGuard document;
    CatalogGuard catalog;
    PageTreeGuard page_tree;
    PageObjectGuard page;
    RectangleGuard media_box;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(stream, "fault_injection_source", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, page.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Rectangle_Create(media_box.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_stream, "fault_injection_data", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(document, destination_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Flush(destination_stream), VANILLAPDF_ERROR_SUCCESS);

    offset_type length = 0;
    ASSERT_EQ(InputOutputStream_GetOutputPosition(destination_stream, &length), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GT(length, 0);

    ASSERT_EQ(InputOutputStream_SetInputPosition(destination_stream, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_ReadBuffer(destination_stream, length, result), VANILLAPDF_ERROR_SUCCESS);
}

// What an application does with a document: open it, read it and save it
// into the destination stream. Returns the first error, and the page count
// it read when it succeeded
static error_type SaveRoundTrip(BufferHandle* data, InputOutputStreamHandle* destination_stream, size_type* page_count) {
    StreamGuard source_stream;
    FileGuard source_file;
    DocumentGuard document;
    CatalogGuard catalog;
    PageTreeGuard page_tree;
    FileGuard destination_file;

    error_type result = InputOutputStream_CreateFromMemory(source_stream.out());
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = InputOutputStream_WriteBuffer(source_stream, data);
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = File_OpenStream(source_stream, "fault_injection_source", source_file.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = File_Initialize(source_file);
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Document_OpenFile(source_file, document.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Document_GetCatalog(document, catalog.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Catalog_GetPages(catalog, page_tree.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = PageTree_GetPageCount(page_tree, page_count);
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = File_CreateStream(destination_stream, "fault_injection_destination", destination_file.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Document_SaveFile(document, destination_file);
    }

    return result;
}

// The round trip into a memory stream that is discarded
static error_type RoundTrip(BufferHandle* data, size_type* page_count) {
    StreamGuard destination_stream;

    error_type result = InputOutputStream_CreateFromMemory(destination_stream.out());
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = SaveRoundTrip(data, destination_stream, page_count);
    }

    return result;
}

// Opens the document a round trip has saved, and reads its page count
static error_type ReadSavedDocument(InputOutputStreamHandle* saved_stream, size_type* page_count) {
    FileGuard file;
    DocumentGuard document;
    CatalogGuard catalog;
    PageTreeGuard page_tree;

    error_type result = File_OpenStream(saved_stream, "fault_injection_saved", file.out());
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = File_Initialize(file);
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Document_OpenFile(file, document.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Document_GetCatalog(document, catalog.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Catalog_GetPages(catalog, page_tree.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = PageTree_GetPageCount(page_tree, page_count);
    }

    return result;
}

class FaultInjectionTest : public SweepTest {
protected:
    void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(SweepTest::SetUp());
        ASSERT_NO_FATAL_FAILURE(CreateDocumentData(m_data.out()));

        // Warm up, so that the objects the library creates once and keeps
        // are not reported as leaks of the first run. Its result is what
        // every run that succeeds must read
        ASSERT_EQ(RoundTrip(m_data, &m_page_count), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_GT(m_page_count, 0u);

        ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);
    }

    BufferGuard m_data;
    size_type m_page_count = 0;
};

TEST_F(FaultInjectionTest, InvalidParameters) {
    EXPECT_EQ(FaultInjection_SetFailHit(FaultInjectionPoint_Undefined, 1), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(FaultInjection_SetFailHit(FaultInjectionPoint_Allocation, -1), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamRead, 1.5, 0.0, 0), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamRead, 0.0, -0.1, 0), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamRead, 0.0, 0.5, -1), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(FaultInjection_GetHitCount(FaultInjectionPoint_StreamRead, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST_F(FaultInjectionTest, CountsHitsWithoutFailing) {
    size_type page_count = 0;
    ASSERT_EQ(RoundTrip(m_data, &page_count), VANILLAPDF_ERROR_SUCCESS);

    for (auto point : { FaultInjectionPoint_Allocation, FaultInjectionPoint_StreamRead, FaultInjectionPoint_StreamWrite, FaultInjectionPoint_StreamSeek }) {
        bigint_type hit_count = 0;
        bigint_type failure_count = 0;
        ASSERT_EQ(FaultInjection_GetHitCount(point, &hit_count), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_GetFailureCount(point, &failure_count), VANILLAPDF_ERROR_SUCCESS);

        EXPECT_GT(hit_count, 0) << "Point " << point;
        EXPECT_EQ(failure_count, 0) << "Point " << point;
    }
}

TEST_F(FaultInjectionTest, DelaysDoNotFail) {
    ASSERT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamSeek, 0.0, 1.0, 1), VANILLAPDF_ERROR_SUCCESS);

    size_type page_count = 0;
    ASSERT_EQ(RoundTrip(m_data, &page_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_count, m_page_count);

    bigint_type failure_count = 0;
    ASSERT_EQ(FaultInjection_GetFailureCount(FaultInjectionPoint_StreamSeek, &failure_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(failure_count, 0);
}

TEST_F(FaultInjectionTest, SameSeedFailsSameHits) {
    error_type results[2] = {};
    bigint_type failure_counts[2] = {};

    for (int run = 0; run < 2; ++run) {
        ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_SetSeed(42), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamRead, 0.01, 0.0, 0), VANILLAPDF_ERROR_SUCCESS);

        size_type page_count = 0;
        results[run] = RoundTrip(m_data, &page_count);
        ASSERT_EQ(FaultInjection_GetFailureCount(FaultInjectionPoint_StreamRead, &failure_counts[run]), VANILLAPDF_ERROR_SUCCESS);
    }

    EXPECT_EQ(results[0], results[1]);
    EXPECT_EQ(failure_counts[0], failure_counts[1]);
}

TEST_F(FaultInjectionTest, RandomFaultsDoNotLeak) {
    for (biguint_type seed = 1; seed <= 50; ++seed) {
        SCOPED_TRACE("Seed " + std::to_string(seed));

        auto objects_before = GetActiveObjectCount();

        ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_SetSeed(seed), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_Allocation, 0.002, 0.0, 0), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamRead, 0.001, 0.0, 0), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamWrite, 0.002, 0.0, 0), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FaultInjection_SetProbabilities(FaultInjectionPoint_StreamSeek, 0.01, 0.0, 0), VANILLAPDF_ERROR_SUCCESS);

        size_type page_count = 0;
        auto result = RoundTrip(m_data, &page_count);

        ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            EXPECT_EQ(page_count, m_page_count);
        }

        auto objects_after = GetActiveObjectCount();
        EXPECT_EQ(objects_after, objects_before);
    }
}

// The round trip of the generated document, saved into a stream that is read after the run
class GeneratedDocumentScenario : public SweepScenario {
public:
    explicit GeneratedDocumentScenario(BufferHandle* data) : m_data(data) {
    }

    error_type Prepare() override {
        return InputOutputStream_CreateFromMemory(m_saved_stream.out());
    }

    error_type Run(size_type* page_count) override {
        return SaveRoundTrip(m_data, m_saved_stream, page_count);
    }

    error_type CheckSaved(size_type* page_count) override {
        return ReadSavedDocument(m_saved_stream, page_count);
    }

    void Release() override {
        m_saved_stream.reset();
    }

private:
    BufferHandle* m_data = nullptr;
    StreamGuard m_saved_stream;
};

// Fails every hit of a round trip of the generated document in turn, see SweepPoint
class FaultInjectionSweep : public FaultInjectionTest,
    public ::testing::WithParamInterface<FaultInjectionPointType> {
};

TEST_P(FaultInjectionSweep, RoundTrip) {
    GeneratedDocumentScenario scenario(m_data);
    SweepPoint(scenario, GetParam(), m_page_count);
}

INSTANTIATE_TEST_SUITE_P(
    FaultPoints,
    FaultInjectionSweep,
    ::testing::ValuesIn(SWEEP_POINTS),
    [](const ::testing::TestParamInfo<FaultInjectionPointType>& info) {
        return GetPointName(info.param);
    }
);

} // fault_injection
