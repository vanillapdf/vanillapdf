#include "corpus_sweep.h"
#include "sweep.h"

#include <iostream>
#include <string>

namespace fault_injection {

using XrefChainGuard = HandleGuard<XrefChainHandle, XrefChain_Release>;
using XrefChainIteratorGuard = HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release>;
using XrefGuard = HandleGuard<XrefHandle, Xref_Release>;
using XrefIteratorGuard = HandleGuard<XrefIteratorHandle, XrefIterator_Release>;
using XrefEntryGuard = HandleGuard<XrefEntryHandle, XrefEntry_Release>;
using XrefUsedEntryGuard = HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release>;
using XrefCompressedEntryGuard = HandleGuard<XrefCompressedEntryHandle, XrefCompressedEntry_Release>;
using ObjectGuard = HandleGuard<ObjectHandle, Object_Release>;
using StreamObjectGuard = HandleGuard<StreamObjectHandle, StreamObject_Release>;
using PKCS12KeyGuard = HandleGuard<PKCS12KeyHandle, PKCS12Key_Release>;
using EncryptionKeyGuard = HandleGuard<EncryptionKeyHandle, EncryptionKey_Release>;

// Reads the object, and decodes the body of a stream
static error_type ProcessObject(ObjectHandle* object) {
    ObjectType type = ObjectType_Undefined;
    error_type result = Object_GetObjectType(object, &type);
    if (result != VANILLAPDF_ERROR_SUCCESS || type != ObjectType_Stream) {
        return result;
    }

    StreamObjectGuard stream;
    BufferGuard body;

    result = StreamObject_FromObject(object, stream.out());
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = StreamObject_GetBody(stream, body.out());
    }

    return result;
}

static error_type ProcessEntry(XrefEntryHandle* entry) {
    XrefEntryType type = XrefEntryType_Null;
    error_type result = XrefEntry_GetType(entry, &type);
    if (result != VANILLAPDF_ERROR_SUCCESS) {
        return result;
    }

    ObjectGuard object;

    if (type == XrefEntryType_Used) {
        XrefUsedEntryGuard used_entry;

        result = XrefUsedEntry_FromEntry(entry, used_entry.out());
        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = XrefUsedEntry_GetReference(used_entry, object.out());
        }
    }

    if (type == XrefEntryType_Compressed) {
        XrefCompressedEntryGuard compressed_entry;

        result = XrefCompressedEntry_FromEntry(entry, compressed_entry.out());
        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = XrefCompressedEntry_GetReference(compressed_entry, object.out());
        }
    }

    // A free entry has no object
    if (result == VANILLAPDF_ERROR_SUCCESS && object) {
        result = ProcessObject(object);
    }

    return result;
}

static error_type ProcessXref(XrefHandle* xref) {
    XrefIteratorGuard iterator;

    error_type result = Xref_GetIterator(xref, iterator.out());

    while (result == VANILLAPDF_ERROR_SUCCESS) {
        boolean_type valid = VANILLAPDF_RV_FALSE;
        result = XrefIterator_IsValid(iterator, &valid);
        if (result != VANILLAPDF_ERROR_SUCCESS || valid != VANILLAPDF_RV_TRUE) {
            break;
        }

        XrefEntryGuard entry;
        result = XrefIterator_GetValue(iterator, entry.out());
        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = ProcessEntry(entry);
        }

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = XrefIterator_Next(iterator);
        }
    }

    return result;
}

// Reads every object of every xref section, like an application that shows
// or converts the whole document
static error_type ProcessFile(FileHandle* file) {
    XrefChainGuard chain;
    XrefChainIteratorGuard iterator;

    error_type result = File_XrefChain(file, chain.out());
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = XrefChain_GetIterator(chain, iterator.out());
    }

    while (result == VANILLAPDF_ERROR_SUCCESS) {
        boolean_type valid = VANILLAPDF_RV_FALSE;
        result = XrefChainIterator_IsValid(iterator, &valid);
        if (result != VANILLAPDF_ERROR_SUCCESS || valid != VANILLAPDF_RV_TRUE) {
            break;
        }

        XrefGuard xref;
        result = XrefChainIterator_GetValue(iterator, xref.out());
        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = ProcessXref(xref);
        }

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = XrefChainIterator_Next(iterator);
        }
    }

    return result;
}

static error_type GetPageCount(DocumentHandle* document, size_type* page_count) {
    CatalogGuard catalog;
    PageTreeGuard page_tree;

    error_type result = Document_GetCatalog(document, catalog.out());
    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = Catalog_GetPages(catalog, page_tree.out());
    }

    if (result == VANILLAPDF_ERROR_SUCCESS) {
        result = PageTree_GetPageCount(page_tree, page_count);
    }

    return result;
}

// Open, read, save and save incrementally a document from disk. The saved
// copies go into memory streams, which are opened again after the run
class CorpusScenario : public SweepScenario {
public:
    explicit CorpusScenario(const CorpusDocument& document) : m_document(document) {
    }

    error_type Prepare() override {
        error_type result = InputOutputStream_CreateFromMemory(m_saved_stream.out());
        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = InputOutputStream_CreateFromMemory(m_incremental_stream.out());
        }

        return result;
    }

    error_type Run(size_type* page_count) override {
        FileGuard file;
        DocumentGuard document;

        m_failed_step = "open";
        error_type result = File_Open(m_document.path.c_str(), file.out());
        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = OpenDocument(file, document.out());
        }

        if (result == VANILLAPDF_ERROR_SUCCESS && !m_document.skip_process) {
            m_failed_step = "process";
            result = ProcessFile(file);
        }

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            m_failed_step = "page count";
            result = GetPageCount(document, page_count);
        }

        if (result == VANILLAPDF_ERROR_SUCCESS && !m_document.skip_save) {
            FileGuard saved_file;

            m_failed_step = "save";
            result = File_CreateStream(m_saved_stream, "fault_injection_saved", saved_file.out());
            if (result == VANILLAPDF_ERROR_SUCCESS) {
                result = Document_SaveFile(document, saved_file);
            }
        }

        if (result == VANILLAPDF_ERROR_SUCCESS && !m_document.skip_incremental_save) {
            FileGuard incremental_file;

            m_failed_step = "incremental save";
            result = File_CreateStream(m_incremental_stream, "fault_injection_incremental", incremental_file.out());
            if (result == VANILLAPDF_ERROR_SUCCESS) {
                result = Document_SaveIncrementalFile(document, incremental_file);
            }
        }

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            m_failed_step.clear();
        }

        return result;
    }

    error_type CheckSaved(size_type* page_count) override {
        error_type result = VANILLAPDF_ERROR_SUCCESS;

        if (!m_document.skip_save) {
            m_failed_step = "read the saved copy";
            result = ReadSavedPageCount(m_saved_stream, "fault_injection_saved", page_count);
        }

        // Both copies must have the page count of the original. The caller
        // compares the first one, or the original when there is none
        if (result == VANILLAPDF_ERROR_SUCCESS && !m_document.skip_incremental_save) {
            size_type incremental_page_count = 0;
            m_failed_step = "read the incremental copy";
            result = ReadSavedPageCount(m_incremental_stream, "fault_injection_incremental", &incremental_page_count);

            if (result == VANILLAPDF_ERROR_SUCCESS && incremental_page_count != *page_count) {
                std::cerr << "The incremental save has " << incremental_page_count << " pages instead of " << *page_count << std::endl;
                result = VANILLAPDF_ERROR_GENERAL;
            }
        }

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            m_failed_step.clear();
        }

        return result;
    }

    void Release() override {
        m_saved_stream.reset();
        m_incremental_stream.reset();
    }

    std::string GetFailedStep() const override {
        return m_failed_step;
    }

private:

    // Initializes the file and applies the password or the certificate of the
    // document, which the saved copies need as well when they stay encrypted
    error_type OpenDocument(FileHandle* file, DocumentHandle** document) {
        error_type result = File_Initialize(file);

        boolean_type is_encrypted = VANILLAPDF_RV_FALSE;
        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = File_IsEncrypted(file, &is_encrypted);
        }

        if (result == VANILLAPDF_ERROR_SUCCESS && is_encrypted == VANILLAPDF_RV_TRUE && !m_document.password.empty()) {
            result = File_SetEncryptionPassword(file, m_document.password.c_str());
        }

        if (result == VANILLAPDF_ERROR_SUCCESS && is_encrypted == VANILLAPDF_RV_TRUE && !m_document.certificate.empty()) {
            PKCS12KeyGuard pkcs12_key;
            EncryptionKeyGuard encryption_key;

            result = PKCS12Key_CreateFromFile(m_document.certificate.c_str(), nullptr, pkcs12_key.out());
            if (result == VANILLAPDF_ERROR_SUCCESS) {
                result = PKCS12Key_ToEncryptionKey(pkcs12_key, encryption_key.out());
            }

            if (result == VANILLAPDF_ERROR_SUCCESS) {
                result = File_SetEncryptionKey(file, encryption_key);
            }
        }

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = Document_OpenFile(file, document);
        }

        return result;
    }

    error_type ReadSavedPageCount(InputOutputStreamHandle* stream, string_type name, size_type* page_count) {
        FileGuard file;
        DocumentGuard document;

        error_type result = File_OpenStream(stream, name, file.out());

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = OpenDocument(file, document.out());
        }

        if (result == VANILLAPDF_ERROR_SUCCESS) {
            result = GetPageCount(document, page_count);
        }

        return result;
    }

    CorpusDocument m_document;
    std::string m_failed_step;
    StreamGuard m_saved_stream;
    StreamGuard m_incremental_stream;
};

// One registered test: the sweep of one point over the document
class CorpusSweepTest : public SweepTest {
public:
    CorpusSweepTest(const CorpusDocument& document, FaultInjectionPointType point) : m_document(document), m_point(point) {
    }

    void TestBody() override {
        CorpusScenario scenario(m_document);

        size_type page_count = 0;
        ASSERT_NO_FATAL_FAILURE(WarmUpScenario(scenario, &page_count));

        SweepPoint(scenario, m_point, page_count);
    }

private:
    CorpusDocument m_document;
    FaultInjectionPointType m_point = FaultInjectionPoint_Undefined;
};

void RegisterCorpusSweeps(const CorpusDocument& document) {
    for (auto point : SWEEP_POINTS) {
        auto point_name = GetPointName(point);

        ::testing::RegisterTest("CorpusSweep", point_name.c_str(), nullptr, document.path.c_str(), __FILE__, __LINE__,
            [document, point]() -> SweepTest* {
                return new CorpusSweepTest(document, point);
            });
    }
}

} // fault_injection
