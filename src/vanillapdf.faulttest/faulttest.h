#ifndef _VANILLAPDF_FAULTTEST_H
#define _VANILLAPDF_FAULTTEST_H

#include "vanillapdf/c_vanillapdf_api.h"

// TESTING ONLY. This project is built only with VANILLAPDF_ENABLE_FAULT_INJECTION,
// the interface lives in src/vanillapdf/testing/include and is never installed
#include "vanillapdf/testing/c_fault_injection.h"

#include <gtest/gtest.h>

// Initializes the library once for the test program, and for every child
// process of a death test, which runs the program again
class FaultTestEnvironment : public ::testing::Environment {
public:
    void SetUp() override;
    void TearDown() override;
};

#endif /* _VANILLAPDF_FAULTTEST_H */
