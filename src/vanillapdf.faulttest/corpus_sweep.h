#ifndef _VANILLAPDF_FAULTTEST_CORPUS_SWEEP_H
#define _VANILLAPDF_FAULTTEST_CORPUS_SWEEP_H

#include <string>

namespace fault_injection {

// A document on disk to sweep, from the command line of the test program
struct CorpusDocument {
    std::string path;
    std::string password;
    std::string certificate;

    // The steps the document does not support, like the skip list of the manifest
    bool skip_process = false;
    bool skip_save = false;
    bool skip_incremental_save = false;
};

// Registers the tests CorpusSweep.<point> for the document
void RegisterCorpusSweeps(const CorpusDocument& document);

} // fault_injection

#endif /* _VANILLAPDF_FAULTTEST_CORPUS_SWEEP_H */
