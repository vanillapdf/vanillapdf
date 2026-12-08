#include "unittest.h"
#include "handle_guard.h"

// TESTING ONLY. This file is built only with VANILLAPDF_ENABLE_FAULT_INJECTION,
// the interface lives in src/vanillapdf/testing/include and is never installed
#include "vanillapdf/testing/c_fault_injection.h"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#if defined(_WIN32)
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif

    #include <windows.h>
    #include <dbghelp.h>

    #pragma comment(lib, "dbghelp.lib")
#endif /* _WIN32 */

namespace fault_injection {

using BufferGuard = HandleGuard<BufferHandle, Buffer_Release>;
using StreamGuard = HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>;
using FileGuard = HandleGuard<FileHandle, File_Release>;
using DocumentGuard = HandleGuard<DocumentHandle, Document_Release>;
using CatalogGuard = HandleGuard<CatalogHandle, Catalog_Release>;
using PageTreeGuard = HandleGuard<PageTreeHandle, PageTree_Release>;
using PageObjectGuard = HandleGuard<PageObjectHandle, PageObject_Release>;
using RectangleGuard = HandleGuard<RectangleHandle, Rectangle_Release>;

// A sweep over more hits than this samples them evenly
const bigint_type MAX_SWEEP_RUNS = 200;

static bigint_type GetActiveObjectCount() {
    bigint_type result = 0;
    EXPECT_EQ(ObjectDiagnostics_GetActiveObjectCount(&result), VANILLAPDF_ERROR_SUCCESS);
    return result;
}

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

class FaultInjectionTest : public ::testing::Test {
protected:
    void SetUp() override {

        // Logging off, like the other tests. Each run opens and releases several
        // files, and every sweep runs about a thousand times, so the information
        // lines would bury the result. A sweep run turns the warnings back on in
        // its own process, see RunSweepHit
        ASSERT_EQ(Logging_GetSeverity(&m_logging_severity), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Logging_SetSeverity(LoggingSeverity_Off), VANILLAPDF_ERROR_SUCCESS);

        ASSERT_NO_FATAL_FAILURE(CreateDocumentData(m_data.out()));

        // Warm up, so that the objects the library creates once and keeps
        // are not reported as leaks of the first run. Its result is what
        // every run that succeeds must read
        ASSERT_EQ(RoundTrip(m_data, &m_page_count), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_GT(m_page_count, 0u);

        ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);
    }

    void TearDown() override {
        EXPECT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(Logging_SetSeverity(m_logging_severity), VANILLAPDF_ERROR_SUCCESS);
    }

    BufferGuard m_data;
    size_type m_page_count = 0;
    LoggingSeverity m_logging_severity = LoggingSeverity_Undefined;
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

static std::string GetPointName(FaultInjectionPointType point) {
    switch (point) {
        case FaultInjectionPoint_Allocation:
            return "Allocation";
        case FaultInjectionPoint_StreamRead:
            return "StreamRead";
        case FaultInjectionPoint_StreamWrite:
            return "StreamWrite";
        case FaultInjectionPoint_StreamSeek:
            return "StreamSeek";
        default:
            return "Undefined";
    }
}

// Exit codes of a sweep run. A crash, an abort or std::terminate end the run
// with codes of their own, which the sweep reports the same way
const int SWEEP_RUN_REPORTED_ERROR = 0;
const int SWEEP_RUN_RECOVERED = 1;
const int SWEEP_RUN_NO_FAULT = 10;
const int SWEEP_RUN_WRONG_RESULT = 11;
const int SWEEP_RUN_OBJECTS_LEFT = 12;

// The longest list of hits printed for one kind of problem
const size_t MAX_PRINTED_HITS = 20;

#if defined(_WIN32)

// Prints the frames of the current call stack that are in this repository,
// with file and line from the debug information
static void PrintStackTrace() {
    auto process = GetCurrentProcess();

    static bool symbols_initialized = false;
    if (!symbols_initialized) {
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        SymInitialize(process, nullptr, TRUE);
        symbols_initialized = true;
    }

    void* frames[64] = {};
    auto frame_count = CaptureStackBackTrace(0, 64, frames, nullptr);

    char symbol_storage[sizeof(SYMBOL_INFO) + 256] = {};
    auto symbol = reinterpret_cast<SYMBOL_INFO*>(symbol_storage);

    for (USHORT i = 0; i < frame_count; ++i) {
        auto address = reinterpret_cast<DWORD64>(frames[i]);

        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;

        DWORD64 symbol_displacement = 0;
        if (!SymFromAddr(process, address, &symbol_displacement, symbol)) {
            continue;
        }

        IMAGEHLP_LINE64 line = {};
        line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

        DWORD line_displacement = 0;
        if (!SymGetLineFromAddr64(process, address, &line_displacement, &line)) {
            continue;
        }

        std::string file_name = line.FileName;
        bool is_project_file = (file_name.find("\\src\\vanillapdf") != std::string::npos);
        if (!is_project_file) {
            continue;
        }

        std::cerr << "    at " << symbol->Name << " (" << file_name << ":" << line.LineNumber << ")" << std::endl;
    }
}

#else

static void PrintStackTrace() {
}

#endif /* _WIN32 */

// Receives the log of the library in a sweep run, and prints where the
// fault was injected. The callback runs inside the fault point, so the
// call stack still leads to it
static void CALLING_CONVENTION LogInjectedFault(void*, LoggingSeverity, string_type payload, size_type length) {
    std::string message(payload, length);
    if (message.find("Injected fault") == std::string::npos) {
        return;
    }

    std::cerr << message << std::endl;
    PrintStackTrace();
}

static void CALLING_CONVENTION FlushNothing(void*) {
}

// Tells std::terminate apart from other aborts, and names the exception
// that caused it, such as the one an injected fault threw from a destructor
[[noreturn]] static void TerminateWithException() {
    std::cerr << "std::terminate";

    auto exception = std::current_exception();
    if (exception) {
        try {
            std::rethrow_exception(exception);
        } catch (const std::exception& e) {
            std::cerr << " with exception: " << e.what();
        } catch (...) {
            std::cerr << " with an unknown exception";
        }
    }

    std::cerr << std::endl;
    std::abort();
}

// Runs in the child process of a death test, so that a crash ends this run only.
// Never returns, the exit code tells the parent how the run went
[[noreturn]] static void RunSweepHit(BufferHandle* data, FaultInjectionPointType point, bigint_type hit, size_type expected_page_count) {
    std::set_terminate(TerminateWithException);
    Logging_SetCallbackLogger(LogInjectedFault, FlushNothing, nullptr);

    // The fixture turned logging off. The callback needs the line of the
    // injected fault, which an allocation logs as a warning, and prints only
    // that line, so the other warnings and errors stay quiet
    Logging_SetSeverity(LoggingSeverity_Warning);

    auto objects_before = GetActiveObjectCount();

    // Created before the fault point is armed, so that it can be read after the run
    InputOutputStreamHandle* saved_stream = nullptr;
    InputOutputStream_CreateFromMemory(&saved_stream);

    FaultInjection_Reset();
    FaultInjection_SetFailHit(point, hit);

    size_type page_count = 0;
    auto result = SaveRoundTrip(data, saved_stream, &page_count);

    bigint_type failure_count = 0;
    FaultInjection_GetFailureCount(point, &failure_count);
    FaultInjection_Reset();

    // A save that reported success must have written a document that can be read
    size_type saved_page_count = 0;
    error_type saved_result = VANILLAPDF_ERROR_SUCCESS;
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        saved_result = ReadSavedDocument(saved_stream, &saved_page_count);
    }

    InputOutputStream_Release(saved_stream);

    auto objects_after = GetActiveObjectCount();

    // The run is deterministic up to the failing hit, so the fault always comes
    if (failure_count != 1) {
        std::cerr << "The fault was not injected" << std::endl;
        std::exit(SWEEP_RUN_NO_FAULT);
    }

    if (result == VANILLAPDF_ERROR_SUCCESS && page_count != expected_page_count) {
        std::cerr << "Read " << page_count << " pages instead of " << expected_page_count << std::endl;
        std::exit(SWEEP_RUN_WRONG_RESULT);
    }

    if (saved_result != VANILLAPDF_ERROR_SUCCESS) {
        std::cerr << "The save succeeded, but the saved document cannot be read, error " << saved_result << std::endl;
        std::exit(SWEEP_RUN_WRONG_RESULT);
    }

    if (result == VANILLAPDF_ERROR_SUCCESS && saved_page_count != expected_page_count) {
        std::cerr << "The save succeeded, but the saved document has " << saved_page_count << " pages instead of " << expected_page_count << std::endl;
        std::exit(SWEEP_RUN_WRONG_RESULT);
    }

    if (objects_after != objects_before) {
        std::cerr << (objects_after - objects_before) << " objects left alive" << std::endl;
        std::exit(SWEEP_RUN_OBJECTS_LEFT);
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        std::exit(SWEEP_RUN_RECOVERED);
    }

    std::exit(SWEEP_RUN_REPORTED_ERROR);
}

// Fails every hit of the point during a round trip in turn. Each run must
// either succeed with the right result or report an error, and must leave
// no object behind. Each run is a separate process, so a crash, an assertion
// or std::terminate fails that run only and the sweep goes on. The summary
// lists the hits of every kind of problem it has found
class FaultInjectionSweep : public FaultInjectionTest,
    public ::testing::WithParamInterface<FaultInjectionPointType> {
};

TEST_P(FaultInjectionSweep, RoundTrip) {
    auto point = GetParam();

    // Counted the same way as a sweep run, with the destination created first
    StreamGuard saved_stream;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);

    size_type page_count = 0;
    ASSERT_EQ(SaveRoundTrip(m_data, saved_stream, &page_count), VANILLAPDF_ERROR_SUCCESS);

    bigint_type hit_count = 0;
    ASSERT_EQ(FaultInjection_GetHitCount(point, &hit_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GT(hit_count, 0);

    ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);

    auto step = std::max<bigint_type>(1, hit_count / MAX_SWEEP_RUNS);

    int reported_runs = 0;
    int recovered_runs = 0;

    // Exit status of a failed run, and the hits that ended with it
    std::map<int, std::vector<bigint_type>> problem_hits;

    for (bigint_type hit = 1; hit <= hit_count; hit += step) {
        SCOPED_TRACE("Hit " + std::to_string(hit) + " of " + std::to_string(hit_count));

        // Evaluated in this process, with the exit status of the run
        auto accept_run = [&](int exit_status) {
            auto reported_error = ::testing::ExitedWithCode(SWEEP_RUN_REPORTED_ERROR);
            if (reported_error(exit_status)) {
                reported_runs += 1;
                return true;
            }

            auto recovered = ::testing::ExitedWithCode(SWEEP_RUN_RECOVERED);
            if (recovered(exit_status)) {
                recovered_runs += 1;
                return true;
            }

            problem_hits[exit_status].push_back(hit);
            return false;
        };

        EXPECT_EXIT(RunSweepHit(m_data, point, hit, m_page_count), accept_run, "");
    }

    int problem_runs = 0;
    for (const auto& problem : problem_hits) {
        problem_runs += static_cast<int>(problem.second.size());
    }

    std::cout << GetPointName(point) << ": " << hit_count << " hits, "
        << (reported_runs + recovered_runs + problem_runs) << " runs, "
        << reported_runs << " reported an error, "
        << recovered_runs << " recovered, "
        << problem_runs << " failed" << std::endl;

    for (const auto& problem : problem_hits) {
        const auto& hits = problem.second;

        std::cout << "  exit status " << problem.first
            << " (0x" << std::hex << static_cast<unsigned int>(problem.first) << std::dec << ")"
            << " in " << hits.size() << " runs, hits";

        auto printed = std::min(hits.size(), MAX_PRINTED_HITS);
        for (size_t i = 0; i < printed; ++i) {
            std::cout << " " << hits[i];
        }

        if (printed < hits.size()) {
            std::cout << " ...";
        }

        std::cout << std::endl;
    }
}

INSTANTIATE_TEST_SUITE_P(
    FaultPoints,
    FaultInjectionSweep,
    ::testing::Values(
        FaultInjectionPoint_Allocation,
        FaultInjectionPoint_StreamRead,
        FaultInjectionPoint_StreamWrite,
        FaultInjectionPoint_StreamSeek
    ),
    [](const ::testing::TestParamInfo<FaultInjectionPointType>& info) {
        return GetPointName(info.param);
    }
);

} // fault_injection
