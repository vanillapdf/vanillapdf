#ifndef _C_FAULT_INJECTION_H
#define _C_FAULT_INJECTION_H

/**
* \file c_fault_injection.h
* \brief TESTING ONLY, UNSTABLE: injection of failures and delays into the library
*
* This is not part of the public API of the library:
*   - It exists only in builds configured with VANILLAPDF_ENABLE_FAULT_INJECTION,
*     which define VANILLAPDF_HAVE_FAULT_INJECTION. Other builds do not contain
*     these functions at all.
*   - It is never installed, packaged or documented. It lives in the source tree
*     next to the library, in the testing folder, on purpose, and not in the
*     include folder of the public API.
*   - It can change or disappear in any release, without notice.
*
* The configuration is global for the process. Configure the points before
* the operation under test starts, not while other threads hit them: each
* function updates the state of a point in several steps, which a concurrent
* hit can observe half done. Never use this in production.
*/

#if !defined(VANILLAPDF_HAVE_FAULT_INJECTION)
    #error "c_fault_injection.h is for testing only and requires a build with VANILLAPDF_ENABLE_FAULT_INJECTION"
#endif /* VANILLAPDF_HAVE_FAULT_INJECTION */

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_values.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \brief TESTING ONLY, UNSTABLE: a place in the library where a fault can be injected
    */
    typedef enum {

        /**
        * \brief Undefined uninitialized default value, triggers error when used
        */
        FaultInjectionPoint_Undefined = 0,

        /**
        * \brief Allocation of an object, fails as out of memory
        */
        FaultInjectionPoint_Allocation,

        /**
        * \brief Read from an input stream, fails with \ref VANILLAPDF_ERROR_IO
        */
        FaultInjectionPoint_StreamRead,

        /**
        * \brief Write to an output stream, fails with \ref VANILLAPDF_ERROR_IO
        */
        FaultInjectionPoint_StreamWrite,

        /**
        * \brief Change of a stream position, fails with \ref VANILLAPDF_ERROR_IO
        */
        FaultInjectionPoint_StreamSeek
    } FaultInjectionPointType;

    /**
    * \brief TESTING ONLY, UNSTABLE: disarm every point and clear its counters
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_Reset(void);

    /**
    * \brief TESTING ONLY, UNSTABLE: fail exactly the hit-th hit of the point from now on
    *
    * Restarts the hit counter of the point. Value 0 turns off only this exact
    * hit failure, the probabilities of \ref FaultInjection_SetProbabilities
    * stay active. \ref FaultInjection_Reset disarms the point completely.
    * Failing every hit of an operation in turn is deterministic, see
    * \ref FaultInjection_GetHitCount.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_SetFailHit(FaultInjectionPointType point, bigint_type hit);

    /**
    * \brief TESTING ONLY, UNSTABLE: fail or delay each hit of the point with the given probabilities
    *
    * \param point The fault point
    * \param fail_probability Probability that a hit fails, from 0 to 1
    * \param delay_probability Probability that a hit is delayed, from 0 to 1
    * \param delay_microseconds Length of each delay
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_SetProbabilities(
        FaultInjectionPointType point,
        real_type fail_probability,
        real_type delay_probability,
        integer_type delay_microseconds
    );

    /**
    * \brief TESTING ONLY, UNSTABLE: restart the random generator from the seed
    *
    * A single threaded run with the same seed and probabilities fails the same hits.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_SetSeed(biguint_type seed);

    /**
    * \brief TESTING ONLY, UNSTABLE: the number of hits of the point since the last reset
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_GetHitCount(FaultInjectionPointType point, bigint_type* result);

    /**
    * \brief TESTING ONLY, UNSTABLE: the number of failures injected at the point since the last reset
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_GetFailureCount(FaultInjectionPointType point, bigint_type* result);

#ifdef __cplusplus
};
#endif

#endif /* _C_FAULT_INJECTION_H */
