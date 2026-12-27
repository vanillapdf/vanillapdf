#ifndef _VANILLAPDF_TOOLS_H
#define _VANILLAPDF_TOOLS_H

#include "vanillapdf/c_vanillapdf_api.h"

#include "handle_guard.h"

#include <CLI/CLI.hpp>

#include <memory>
#include <string>
#include <vector>

#include <stdio.h>

#if defined(VANILLAPDF_HAVE_CRTDBG)
    #define _CRTDBG_MAP_ALLOC
    #include <crtdbg.h>
#endif /* VANILLAPDF_HAVE_CRTDBG */

constexpr int VANILLAPDF_TOOLS_ERROR_SUCCESS = 0;
constexpr int VANILLAPDF_TOOLS_ERROR_INVALID_PARAMETERS = 1;
constexpr int VANILLAPDF_TOOLS_ERROR_HEAP_CORRUPTION = 2;
constexpr int VANILLAPDF_TOOLS_ERROR_FAILURE = 255;

// Each command registers its CLI11 subcommand with the application. The
// subcommand callback runs the command and stores its result in exit_code,
// which main returns once parsing has finished.
void register_merge(CLI::App& app, int& exit_code);
void register_filter(CLI::App& app, int& exit_code);
void register_extract(CLI::App& app, int& exit_code);
void register_extract_object(CLI::App& app, int& exit_code);
void register_print_object(CLI::App& app, int& exit_code);
void register_sign(CLI::App& app, int& exit_code);
void register_sign_custom(CLI::App& app, int& exit_code);
void register_sign_observer(CLI::App& app, int& exit_code);
void register_encrypt(CLI::App& app, int& exit_code);
void register_decrypt(CLI::App& app, int& exit_code);
void register_write_custom(CLI::App& app, int& exit_code);
void register_read(CLI::App& app, int& exit_code);
void register_resave(CLI::App& app, int& exit_code);
void register_incremental(CLI::App& app, int& exit_code);
void register_remove_page(CLI::App& app, int& exit_code);
void register_verify(CLI::App& app, int& exit_code);
void register_validate(CLI::App& app, int& exit_code);
void register_generate(CLI::App& app, int& exit_code);
void register_stress_load(CLI::App& app, int& exit_code);

// Some parameters to functions are unused
#define UNUSED(x) (void)(x)

// Every handle is owned by a HandleGuard, so returning early here releases
// everything acquired so far - no cleanup block is needed at the call site.
//
// A failed call is not asserted: the input file decides whether a call fails,
// and a malformed file is not a programming error. The tool reports the
// failure the same way in every configuration.
#define RETURN_ERROR_IF_NOT_SUCCESS(fn) \
do { \
    error_type __result__ = (fn); \
    if (VANILLAPDF_ERROR_SUCCESS != __result__) \
    { \
        printf("Function call \"%s\" has failed with result %u { %s:%d }\n", \
        #fn, __result__, __FILE__, __LINE__); \
        return VANILLAPDF_TOOLS_ERROR_FAILURE; \
    } \
} while(0)

#endif /* _VANILLAPDF_TOOLS_H */
