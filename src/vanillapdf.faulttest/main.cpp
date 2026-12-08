#include "faulttest.h"
#include "handle_guard.h"
#include "corpus_sweep.h"
#include "sweep.h"

#include <CLI/CLI.hpp>

#ifdef _WIN32
#include <crtdbg.h>
#include <stdlib.h>
#endif

#include <iostream>
#include <string>

void FaultTestEnvironment::SetUp() {
    HandleGuard<CryptoSettingsHandle, CryptoSettings_Release> crypto_settings;
    ASSERT_EQ(CryptoSettings_Create(crypto_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(CryptoUtils_Initialize(crypto_settings), VANILLAPDF_ERROR_SUCCESS);

#ifdef VANILLAPDF_ENABLE_LICENSING

    // Incremental save and encryption are licensed features
    boolean_type is_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(LicenseInfo_SetLicenseFile(VANILLAPDF_FAULTTEST_LICENSE_FILE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LicenseInfo_IsValid(&is_valid), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(is_valid, VANILLAPDF_RV_TRUE);
#endif // VANILLAPDF_ENABLE_LICENSING
}

void FaultTestEnvironment::TearDown() {
    ASSERT_EQ(Logging_Shutdown(), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(CryptoUtils_Cleanup(), VANILLAPDF_ERROR_SUCCESS);
}

int main(int argc, char *argv[]) {
#ifdef _WIN32
    // A failed assert or abort() prints to stderr and ends the process, instead of
    // a dialog that waits for a click. The death test then fails that hit
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif

    fault_injection::CorpusDocument document;
    bigint_type offset = 0;

    CLI::App app("Fault injection sweeps of Vanilla.PDF, for testing only. "
        "Without --document, runs the tests of a generated document. "
        "With --document, also runs CorpusSweep.<point> for that document. "
        "The gtest options (--gtest_filter and others) are accepted as well", "vanillapdf.faulttest");

    // gtest handles --help as well, see below
    app.set_help_flag();

    auto document_option = app.add_option("--document", document.path, "PDF document to sweep")->check(CLI::ExistingFile);
    app.add_option("--password", document.password, "User or owner password")->needs(document_option);
    app.add_option("--certificate", document.certificate, "PKCS#12 file for a certificate encrypted document")->needs(document_option)->check(CLI::ExistingFile);
    app.add_flag("--skip-process", document.skip_process, "Do not read every object")->needs(document_option);
    app.add_flag("--skip-save", document.skip_save, "Do not save")->needs(document_option);
    app.add_flag("--skip-incremental-save", document.skip_incremental_save, "Do not save incrementally")->needs(document_option);

    // The weekly workflow passes the week number, so that over the weeks every hit gets its turn
    app.add_option("--offset", offset, "Moves the hits a sweep over more hits than it runs samples")
        ->envname("VANILLAPDF_FAULTTEST_OFFSET")
        ->check(CLI::NonNegativeNumber);

    // gtest prints its own options after these
    for (int i = 1; i < argc; ++i) {
        std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            std::cout << app.help() << std::endl;
            break;
        }
    }

    // Owned by gtest after AddGlobalTestEnvironment
    auto test_environment = new FaultTestEnvironment();

    // Removes the gtest options and leaves the others in argv. The child
    // process of a death test gets the original command line, so it
    // registers the same tests
    ::testing::InitGoogleTest(&argc, argv);
    ::testing::AddGlobalTestEnvironment(test_environment);

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError& e) {
        return app.exit(e);
    }

    fault_injection::SetSweepOffset(offset);

    if (!document.path.empty()) {
        fault_injection::RegisterCorpusSweeps(document);
    }

    return RUN_ALL_TESTS();
}
