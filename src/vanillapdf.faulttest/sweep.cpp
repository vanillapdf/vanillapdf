#include "sweep.h"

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

// A sweep over more hits than this samples them evenly
const bigint_type MAX_SWEEP_RUNS = 200;

// The longest list of hits printed for one kind of problem
const size_t MAX_PRINTED_HITS = 20;

// Moves the sampled hits of a sweep over more hits than MAX_SWEEP_RUNS, so that
// runs with different offsets fail different hits
static bigint_type s_sweep_offset = 0;

// Exit codes of a sweep run. A crash, an abort or std::terminate end the run
// with codes of their own, which the sweep reports the same way
const int SWEEP_RUN_REPORTED_ERROR = 0;
const int SWEEP_RUN_RECOVERED = 1;
const int SWEEP_RUN_NO_FAULT = 10;
const int SWEEP_RUN_WRONG_RESULT = 11;
const int SWEEP_RUN_OBJECTS_LEFT = 12;

std::string GetPointName(FaultInjectionPointType point) {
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

bigint_type GetActiveObjectCount() {
    bigint_type result = 0;
    EXPECT_EQ(ObjectDiagnostics_GetActiveObjectCount(&result), VANILLAPDF_ERROR_SUCCESS);
    return result;
}

void SweepTest::SetUp() {

    // Logging off, like the other tests. Each run opens and releases several
    // files, and every sweep runs hundreds of times, so the information lines
    // would bury the result. A sweep run turns the warnings back on in its own
    // process, see RunSweepHit
    ASSERT_EQ(Logging_GetSeverity(&m_logging_severity), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Logging_SetSeverity(LoggingSeverity_Off), VANILLAPDF_ERROR_SUCCESS);
}

void SweepTest::TearDown() {
    EXPECT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(Logging_SetSeverity(m_logging_severity), VANILLAPDF_ERROR_SUCCESS);
}

// The message the library stored with the last error of this thread
static std::string GetLastErrorMessage() {
    size_type length = 0;
    if (Errors_GetLastErrorMessageLength(&length) != VANILLAPDF_ERROR_SUCCESS || length == 0) {
        return std::string();
    }

    std::vector<char> message(length);
    if (Errors_GetLastErrorMessage(message.data(), length) != VANILLAPDF_ERROR_SUCCESS) {
        return std::string();
    }

    return std::string(message.data());
}

void WarmUpScenario(SweepScenario& scenario, size_type* page_count) {
    ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);

    // The objects the library creates once and keeps are created here, so
    // that they are not reported as leaks of the first run
    auto result = scenario.Prepare();
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = scenario.Run(page_count);
    }

    size_type saved_page_count = *page_count;
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = scenario.CheckSaved(&saved_page_count);
    }

    // Read before the release, which may store an error of its own
    std::string error_message;
    if (result != VANILLAPDF_ERROR_SUCCESS) {
        error_message = GetLastErrorMessage();
    }

    scenario.Release();

    ASSERT_EQ(result, VANILLAPDF_ERROR_SUCCESS) << "The scenario fails without any fault, step "
        << scenario.GetFailedStep() << ": " << error_message;
    ASSERT_GT(*page_count, 0u);
    ASSERT_EQ(saved_page_count, *page_count) << "The saved document has a different page count without any fault";
}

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
[[noreturn]] static void RunSweepHit(SweepScenario& scenario, FaultInjectionPointType point, bigint_type hit, size_type expected_page_count) {
    std::set_terminate(TerminateWithException);
    Logging_SetCallbackLogger(LogInjectedFault, FlushNothing, nullptr);

    // The fixture turned logging off. The callback needs the line of the
    // injected fault, which an allocation logs as a warning, and prints only
    // that line, so the other warnings and errors stay quiet
    Logging_SetSeverity(LoggingSeverity_Warning);

    auto objects_before = GetActiveObjectCount();

    // Created before the fault point is armed, so that it can be read after the run
    auto prepare_result = scenario.Prepare();
    if (prepare_result != VANILLAPDF_ERROR_SUCCESS) {
        std::cerr << "The scenario cannot be prepared, error " << prepare_result << std::endl;
        std::exit(SWEEP_RUN_WRONG_RESULT);
    }

    FaultInjection_Reset();
    FaultInjection_SetFailHit(point, hit);

    size_type page_count = 0;
    auto result = scenario.Run(&page_count);

    bigint_type failure_count = 0;
    FaultInjection_GetFailureCount(point, &failure_count);
    FaultInjection_Reset();

    // A save that reported success must have written a document that can be read
    size_type saved_page_count = expected_page_count;
    error_type saved_result = VANILLAPDF_ERROR_SUCCESS;
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        saved_result = scenario.CheckSaved(&saved_page_count);
    }

    scenario.Release();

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

void SetSweepOffset(bigint_type offset) {
    s_sweep_offset = offset;
}

void SweepPoint(SweepScenario& scenario, FaultInjectionPointType point, size_type expected_page_count) {

    // Counted the same way as a sweep run, with the scenario prepared first
    ASSERT_EQ(scenario.Prepare(), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);

    size_type page_count = 0;
    auto count_result = scenario.Run(&page_count);

    bigint_type hit_count = 0;
    ASSERT_EQ(FaultInjection_GetHitCount(point, &hit_count), VANILLAPDF_ERROR_SUCCESS);

    scenario.Release();

    ASSERT_EQ(count_result, VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GT(hit_count, 0);

    ASSERT_EQ(FaultInjection_Reset(), VANILLAPDF_ERROR_SUCCESS);

    auto step = std::max<bigint_type>(1, hit_count / MAX_SWEEP_RUNS);
    auto first_hit = 1 + (s_sweep_offset % step);

    int reported_runs = 0;
    int recovered_runs = 0;

    // Exit status of a failed run, and the hits that ended with it
    std::map<int, std::vector<bigint_type>> problem_hits;

    for (bigint_type hit = first_hit; hit <= hit_count; hit += step) {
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

        EXPECT_EXIT(RunSweepHit(scenario, point, hit, expected_page_count), accept_run, "");
    }

    int problem_runs = 0;
    for (const auto& problem : problem_hits) {
        problem_runs += static_cast<int>(problem.second.size());
    }

    std::cout << GetPointName(point) << ": " << hit_count << " hits, "
        << (reported_runs + recovered_runs + problem_runs) << " runs";

    // A sampled sweep names the hits it runs, and the offset that reproduces them
    if (1 < step) {
        std::cout << " (every " << step << ". hit from hit " << first_hit << ", "
            << "offset " << s_sweep_offset << ")";
    }

    std::cout << ", "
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

} // fault_injection
