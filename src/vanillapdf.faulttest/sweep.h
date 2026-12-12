#ifndef _VANILLAPDF_FAULTTEST_SWEEP_H
#define _VANILLAPDF_FAULTTEST_SWEEP_H

#include "faulttest.h"
#include "handle_guard.h"

#include <string>

namespace fault_injection {

using BufferGuard = HandleGuard<BufferHandle, Buffer_Release>;
using StreamGuard = HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>;
using FileGuard = HandleGuard<FileHandle, File_Release>;
using DocumentGuard = HandleGuard<DocumentHandle, Document_Release>;
using CatalogGuard = HandleGuard<CatalogHandle, Catalog_Release>;
using PageTreeGuard = HandleGuard<PageTreeHandle, PageTree_Release>;
using PageObjectGuard = HandleGuard<PageObjectHandle, PageObject_Release>;
using RectangleGuard = HandleGuard<RectangleHandle, Rectangle_Release>;

// The fault points every sweep goes through, in this order
const FaultInjectionPointType SWEEP_POINTS[] = {
    FaultInjectionPoint_Allocation,
    FaultInjectionPoint_StreamRead,
    FaultInjectionPoint_StreamWrite,
    FaultInjectionPoint_StreamSeek
};

std::string GetPointName(FaultInjectionPointType point);

bigint_type GetActiveObjectCount();

// What a sweep fails hit by hit. A run happens in the child process of a death
// test, or in the test process itself for the warm up and for counting the hits:
//
// Prepare -> (point armed) Run -> (point disarmed) CheckSaved, when Run succeeded -> Release
class SweepScenario {
public:
    virtual ~SweepScenario() = default;

    // Creates what has to exist before the point is armed, such as the streams
    // a save writes into, so that they can be read after the run
    virtual error_type Prepare() = 0;

    // The operation under test. Returns the first error, and the page count it
    // read when it succeeded
    virtual error_type Run(size_type* page_count) = 0;

    // Opens what a successful run has saved, and reads its page count. Returns
    // success and leaves the page count as it is when the run saves nothing
    virtual error_type CheckSaved(size_type* page_count) = 0;

    // Releases what Prepare and Run created
    virtual void Release() = 0;

    // The step of the last Run or CheckSaved that failed, for the messages
    virtual std::string GetFailedStep() const {
        return std::string();
    }
};

// Turns the logging off for the test and disarms every point afterwards
class SweepTest : public ::testing::Test {
protected:
    void SetUp() override;
    void TearDown() override;

    LoggingSeverity m_logging_severity = LoggingSeverity_Undefined;
};

// Moves the hits a sampled sweep runs: from the hit 1 + offset % step. The
// option --offset of the program, the same in every child process
void SetSweepOffset(bigint_type offset);

// Runs the scenario once without faults, to warm up and to read the page count
// every successful run must read. Fails the test when the scenario fails
void WarmUpScenario(SweepScenario& scenario, size_type* page_count);

// Fails every hit of the point in the scenario in turn, each in its own
// process. Each run must either succeed with the right result or report an
// error, and must leave no object behind. A crash, an assertion or
// std::terminate fails that run only and the sweep goes on. The summary lists
// the hits of every kind of problem it has found
void SweepPoint(SweepScenario& scenario, FaultInjectionPointType point, size_type expected_page_count);

} // fault_injection

#endif /* _VANILLAPDF_FAULTTEST_SWEEP_H */
