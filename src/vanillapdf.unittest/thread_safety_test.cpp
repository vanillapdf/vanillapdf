#include "unittest.h"
#include "handle_guard.h"
#include "test_data.h"

#include <thread>
#include <vector>
#include <atomic>
#include <string>

namespace thread_safety {

struct ThreadTestParams {
    int num_threads;
    int iterations_per_thread;
};

class DocumentOpenFileTest : public ::testing::TestWithParam<ThreadTestParams> {};

// Test that demonstrates the race condition in Document::OpenFile
// Multiple threads opening the same file should not cause "overriding" warnings
// or result in orphaned Document objects
TEST_P(DocumentOpenFileTest, ConcurrentOpenSameFile) {
    const auto& params = GetParam();
    const int NUM_THREADS = params.num_threads;
    const int ITERATIONS_PER_THREAD = params.iterations_per_thread;

    std::atomic<int> success_count{0};
    std::atomic<int> error_count{0};

    // Create a shared file that all threads will try to open as Document
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> shared_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "shared_test_file", shared_file.out()), VANILLAPDF_ERROR_SUCCESS);

    std::vector<std::thread> threads;
    std::vector<DocumentHandle*> documents(NUM_THREADS * ITERATIONS_PER_THREAD, nullptr);

    // Launch multiple threads that all try to open the same file as a Document
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&, t]() {
            for (int i = 0; i < ITERATIONS_PER_THREAD; ++i) {
                DocumentHandle* doc = nullptr;
                error_type result = Document_OpenFile(shared_file, &doc);

                if (result == VANILLAPDF_ERROR_SUCCESS && doc != nullptr) {
                    documents[t * ITERATIONS_PER_THREAD + i] = doc;
                    success_count++;
                } else {
                    error_count++;
                }
            }
        });
    }

    // Wait for all threads to complete
    for (auto& thread : threads) {
        thread.join();
    }

    // All calls should succeed
    EXPECT_EQ(success_count.load(), NUM_THREADS * ITERATIONS_PER_THREAD);
    EXPECT_EQ(error_count.load(), 0);

    // All returned documents should be the SAME document instance
    // (since they all opened the same file)
    DocumentHandle* first_doc = nullptr;
    for (auto* doc : documents) {
        if (doc != nullptr) {
            if (first_doc == nullptr) {
                first_doc = doc;
            } else {
                // All documents should be the same instance
                EXPECT_EQ(doc, first_doc) << "Race condition detected: different Document instances for same File";
            }
        }
    }

    // Cleanup - release all document handles
    // These are raw pointers stored in a vector by threads, so they can't use HandleGuard
    for (auto* doc : documents) {
        if (doc != nullptr) {
            Document_Release(doc);
        }
    }
}

// Regression test for concurrent open AND release of a document over one
// shared file.
//
// The sibling test above never releases a document while other threads are
// running - every handle is parked in a vector and released after the join - so
// the reference counter only ever climbs and never returns to zero during the
// concurrent phase. That is precisely the window this bug needs, which is why
// 50 threads x 2000 iterations could not reach it while an open/release cycle
// reaches it at 2 threads.
//
// The failure is a heap corruption, not an assertion: a document whose counter
// had already reached zero was revived by a weak reference upgrade, leaving two
// owners of storage that was being torn down. Both eventually delete it. It
// surfaces as the test host dying (STATUS_HEAP_CORRUPTION / FailFast) with no
// managed exception, usually while some unrelated test is in flight, so treat
// any hard crash of this binary as this test failing.
void OpenReleaseCycleWorker(
    FileHandle* shared_file,
    int iterations,
    std::atomic<int>& success_count,
    std::atomic<int>& error_count) {

    for (int i = 0; i < iterations; ++i) {
        DocumentHandle* doc = nullptr;
        if (Document_OpenFile(shared_file, &doc) != VANILLAPDF_ERROR_SUCCESS || doc == nullptr) {
            error_count.fetch_add(1);
            continue;
        }

        // Touch the document, so a revived instance is actually used
        // and not merely held
        CatalogHandle* catalog = nullptr;
        if (Document_GetCatalog(doc, &catalog) == VANILLAPDF_ERROR_SUCCESS) {
            Catalog_Release(catalog);
        }

        Document_Release(doc);
        success_count.fetch_add(1);
    }
}

TEST(DocumentOpenFileThreadSafety, ConcurrentOpenReleaseCycleSameFile) {
    constexpr int NUM_THREADS = 4;
    constexpr int ITERATIONS_PER_THREAD = 250;

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> shared_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "shared_open_release_cycle", shared_file.out()), VANILLAPDF_ERROR_SUCCESS);

    // One cycle up front, so the file materializes whatever it builds lazily on
    // first use - the xref chain among it. Those live as long as the file, well
    // past the count check below, and would otherwise read as a leak.
    std::atomic<int> warmup_success{0};
    std::atomic<int> warmup_errors{0};
    OpenReleaseCycleWorker(shared_file.get(), 1, warmup_success, warmup_errors);
    ASSERT_EQ(warmup_errors.load(), 0);

    bigint_type baseline_objects = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&baseline_objects), VANILLAPDF_ERROR_SUCCESS);

    std::atomic<int> success_count{0};
    std::atomic<int> error_count{0};

    std::vector<std::thread> threads;
    threads.reserve(NUM_THREADS);

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back(
            OpenReleaseCycleWorker,
            shared_file.get(),
            ITERATIONS_PER_THREAD,
            std::ref(success_count),
            std::ref(error_count));
    }

    for (auto& thread : threads) {
        thread.join();
    }

    EXPECT_EQ(error_count.load(), 0);
    EXPECT_EQ(success_count.load(), NUM_THREADS * ITERATIONS_PER_THREAD);

    // Deliberately no assertion that every open returned the same instance.
    // A document that legitimately reached zero references is dead, and the
    // next open has to build a fresh one - demanding identity here would be
    // asserting the resurrection this test exists to prevent.

    // Every document opened above has been released, so the live object count
    // has to be back where it started. A lower count means something was freed
    // twice, a higher one means a registry entry outlived its document.
    bigint_type remaining_objects = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&remaining_objects), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(remaining_objects, baseline_objects);
}

std::string ThreadTestParamsName(const ::testing::TestParamInfo<ThreadTestParams>& info) {
    return std::to_string(info.param.num_threads) + "threads_" +
           std::to_string(info.param.iterations_per_thread) + "iterations";
}

INSTANTIATE_TEST_SUITE_P(
    ThreadSafety,
    DocumentOpenFileTest,
    ::testing::Values(
        ThreadTestParams{50, 2000}
    ),
    ThreadTestParamsName
);

// Test concurrent open of different files (should work fine)
TEST(DocumentOpenFile, ConcurrentOpenDifferentFiles) {
    constexpr int NUM_THREADS = 10;

    std::atomic<int> success_count{0};
    std::atomic<int> error_count{0};

    // These use raw pointer vectors because they're populated in loops/threads
    std::vector<InputOutputStreamHandle*> streams(NUM_THREADS, nullptr);
    std::vector<FileHandle*> files(NUM_THREADS, nullptr);
    std::vector<DocumentHandle*> documents(NUM_THREADS, nullptr);

    // Create separate files for each thread
    for (int i = 0; i < NUM_THREADS; ++i) {
        ASSERT_EQ(InputOutputStream_CreateFromMemory(&streams[i]), VANILLAPDF_ERROR_SUCCESS);
        std::string filename = "test_file_" + std::to_string(i);
        ASSERT_EQ(File_CreateStream(streams[i], filename.c_str(), &files[i]), VANILLAPDF_ERROR_SUCCESS);
    }

    std::vector<std::thread> threads;

    // Launch threads that each open their own file
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&, t]() {
            DocumentHandle* doc = nullptr;
            error_type result = Document_OpenFile(files[t], &doc);

            if (result == VANILLAPDF_ERROR_SUCCESS && doc != nullptr) {
                documents[t] = doc;
                success_count++;
            } else {
                error_count++;
            }
        });
    }

    // Wait for all threads to complete
    for (auto& thread : threads) {
        thread.join();
    }

    // All calls should succeed
    EXPECT_EQ(success_count.load(), NUM_THREADS);
    EXPECT_EQ(error_count.load(), 0);

    // All documents should be different instances
    for (int i = 0; i < NUM_THREADS; ++i) {
        EXPECT_NE(documents[i], nullptr);
        for (int j = i + 1; j < NUM_THREADS; ++j) {
            EXPECT_NE(documents[i], documents[j]) << "Different files should have different Document instances";
        }
    }

    // Cleanup - raw pointer vectors require manual release
    for (int i = 0; i < NUM_THREADS; ++i) {
        if (documents[i] != nullptr) {
            ASSERT_EQ(Document_Release(documents[i]), VANILLAPDF_ERROR_SUCCESS);
        }
        ASSERT_EQ(File_Release(files[i]), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(InputOutputStream_Release(streams[i]), VANILLAPDF_ERROR_SUCCESS);
    }
}

// Test concurrent Append to a shared MixedArrayObject
TEST(ArrayObjectThreadSafety, ConcurrentAppend) {
    constexpr int NUM_THREADS = 8;
    constexpr int ITEMS_PER_THREAD = 500;

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> array;
    ASSERT_EQ(ArrayObject_Create(array.out()), VANILLAPDF_ERROR_SUCCESS);

    std::vector<std::thread> threads;
    std::atomic<int> error_count{0};

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < ITEMS_PER_THREAD; ++i) {
                IntegerObjectHandle* int_obj = nullptr;
                if (IntegerObject_Create(&int_obj) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count++;
                    continue;
                }

                ObjectHandle* obj = nullptr;
                if (IntegerObject_ToObject(int_obj, &obj) != VANILLAPDF_ERROR_SUCCESS) {
                    IntegerObject_Release(int_obj);
                    error_count++;
                    continue;
                }

                if (ArrayObject_Append(array, obj) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count++;
                }

                Object_Release(obj);
                IntegerObject_Release(int_obj);
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    EXPECT_EQ(error_count.load(), 0);

    size_type final_size = 0;
    ASSERT_EQ(ArrayObject_GetSize(array, &final_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(final_size, static_cast<size_type>(NUM_THREADS * ITEMS_PER_THREAD));
}

// Test concurrent reads while another thread appends
TEST(ArrayObjectThreadSafety, ConcurrentReadWrite) {
    constexpr int NUM_READERS = 4;
    constexpr int NUM_APPENDS = 1000;

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> array;
    ASSERT_EQ(ArrayObject_Create(array.out()), VANILLAPDF_ERROR_SUCCESS);

    // Pre-populate with one element so readers always have something
    {
        HandleGuard<IntegerObjectHandle, IntegerObject_Release> seed;
        ASSERT_EQ(IntegerObject_Create(seed.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> seed_obj;
        ASSERT_EQ(IntegerObject_ToObject(seed, seed_obj.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(array, seed_obj), VANILLAPDF_ERROR_SUCCESS);
    }

    std::atomic<bool> done{false};
    std::atomic<int> read_errors{0};
    std::atomic<int> write_errors{0};

    // Writer thread: continuously appends
    std::thread writer([&]() {
        for (int i = 0; i < NUM_APPENDS; ++i) {
            IntegerObjectHandle* int_obj = nullptr;
            if (IntegerObject_Create(&int_obj) != VANILLAPDF_ERROR_SUCCESS) {
                write_errors++;
                continue;
            }

            ObjectHandle* obj = nullptr;
            if (IntegerObject_ToObject(int_obj, &obj) != VANILLAPDF_ERROR_SUCCESS) {
                IntegerObject_Release(int_obj);
                write_errors++;
                continue;
            }

            if (ArrayObject_Append(array, obj) != VANILLAPDF_ERROR_SUCCESS) {
                write_errors++;
            }

            Object_Release(obj);
            IntegerObject_Release(int_obj);
        }
        done = true;
    });

    // Reader threads: continuously read size and first element
    std::vector<std::thread> readers;
    for (int t = 0; t < NUM_READERS; ++t) {
        readers.emplace_back([&]() {
            while (!done.load()) {
                size_type size = 0;
                if (ArrayObject_GetSize(array, &size) != VANILLAPDF_ERROR_SUCCESS) {
                    read_errors++;
                    continue;
                }

                if (size > 0) {
                    ObjectHandle* obj = nullptr;
                    if (ArrayObject_GetValue(array, 0, &obj) != VANILLAPDF_ERROR_SUCCESS) {
                        read_errors++;
                        continue;
                    }
                    Object_Release(obj);
                }
            }
        });
    }

    writer.join();
    for (auto& reader : readers) {
        reader.join();
    }

    EXPECT_EQ(read_errors.load(), 0);
    EXPECT_EQ(write_errors.load(), 0);

    size_type final_size = 0;
    ASSERT_EQ(ArrayObject_GetSize(array, &final_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(final_size, static_cast<size_type>(NUM_APPENDS + 1));
}

// Test concurrent Remove operations
TEST(ArrayObjectThreadSafety, ConcurrentRemove) {
    constexpr int INITIAL_SIZE = 2000;
    constexpr int NUM_THREADS = 4;

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> array;
    ASSERT_EQ(ArrayObject_Create(array.out()), VANILLAPDF_ERROR_SUCCESS);

    // Pre-populate
    for (int i = 0; i < INITIAL_SIZE; ++i) {
        HandleGuard<IntegerObjectHandle, IntegerObject_Release> int_obj;
        ASSERT_EQ(IntegerObject_Create(int_obj.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> obj;
        ASSERT_EQ(IntegerObject_ToObject(int_obj, obj.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(array, obj), VANILLAPDF_ERROR_SUCCESS);
    }

    std::atomic<int> success_count{0};
    std::atomic<int> expected_fail_count{0};

    std::vector<std::thread> threads;
    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&]() {
            // Each thread tries to remove from index 0 repeatedly
            for (int i = 0; i < INITIAL_SIZE / NUM_THREADS; ++i) {
                error_type result = ArrayObject_Remove(array, 0);
                if (result == VANILLAPDF_ERROR_SUCCESS) {
                    success_count++;
                } else {
                    // Expected: another thread may have already emptied the array
                    expected_fail_count++;
                }
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    // Total successful removes should not exceed initial size
    EXPECT_LE(success_count.load(), INITIAL_SIZE);

    size_type final_size = 0;
    ASSERT_EQ(ArrayObject_GetSize(array, &final_size), VANILLAPDF_ERROR_SUCCESS);

    // Remaining size + successful removes should equal initial size
    EXPECT_EQ(static_cast<int>(final_size) + success_count.load(), INITIAL_SIZE);
}

// Test concurrent reads while another thread inserts entries
TEST(DictionaryObjectThreadSafety, ConcurrentReadWrite) {
    constexpr int NUM_READERS = 4;
    constexpr int NUM_INSERTS = 1000;

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dict;
    ASSERT_EQ(DictionaryObject_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);

    // Pre-populate with one entry so readers always have something to find
    {
        HandleGuard<NameObjectHandle, NameObject_Release> seed_key;
        ASSERT_EQ(NameObject_CreateFromDecodedString("seed", seed_key.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<IntegerObjectHandle, IntegerObject_Release> seed_val;
        ASSERT_EQ(IntegerObject_Create(seed_val.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> seed_obj;
        ASSERT_EQ(IntegerObject_ToObject(seed_val, seed_obj.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_Insert(dict, seed_key, seed_obj, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);
    }

    std::atomic<bool> done{false};
    std::atomic<int> read_errors{0};
    std::atomic<int> write_errors{0};

    // Writer thread: continuously inserts entries with unique keys
    std::thread writer([&]() {
        for (int i = 0; i < NUM_INSERTS; ++i) {
            auto key_str = "key_" + std::to_string(i);

            NameObjectHandle* key = nullptr;
            if (NameObject_CreateFromDecodedString(key_str.c_str(), &key) != VANILLAPDF_ERROR_SUCCESS) {
                write_errors++;
                continue;
            }

            IntegerObjectHandle* int_obj = nullptr;
            if (IntegerObject_Create(&int_obj) != VANILLAPDF_ERROR_SUCCESS) {
                NameObject_Release(key);
                write_errors++;
                continue;
            }

            ObjectHandle* obj = nullptr;
            if (IntegerObject_ToObject(int_obj, &obj) != VANILLAPDF_ERROR_SUCCESS) {
                IntegerObject_Release(int_obj);
                NameObject_Release(key);
                write_errors++;
                continue;
            }

            if (DictionaryObject_Insert(dict, key, obj, VANILLAPDF_RV_FALSE) != VANILLAPDF_ERROR_SUCCESS) {
                write_errors++;
            }

            Object_Release(obj);
            IntegerObject_Release(int_obj);
            NameObject_Release(key);
        }
        done = true;
    });

    // Reader threads: continuously read size and check for the seed entry
    std::vector<std::thread> readers;
    for (int t = 0; t < NUM_READERS; ++t) {
        readers.emplace_back([&]() {
            while (!done.load()) {
                size_type size = 0;
                if (DictionaryObject_GetSize(dict, &size) != VANILLAPDF_ERROR_SUCCESS) {
                    read_errors++;
                    continue;
                }

                if (size > 0) {
                    NameObjectHandle* key = nullptr;
                    if (NameObject_CreateFromDecodedString("seed", &key) != VANILLAPDF_ERROR_SUCCESS) {
                        read_errors++;
                        continue;
                    }

                    boolean_type contains = VANILLAPDF_RV_FALSE;
                    if (DictionaryObject_Contains(dict, key, &contains) != VANILLAPDF_ERROR_SUCCESS) {
                        read_errors++;
                    }

                    NameObject_Release(key);
                }
            }
        });
    }

    writer.join();
    for (auto& reader : readers) {
        reader.join();
    }

    EXPECT_EQ(read_errors.load(), 0);
    EXPECT_EQ(write_errors.load(), 0);

    size_type final_size = 0;
    ASSERT_EQ(DictionaryObject_GetSize(dict, &final_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(final_size, static_cast<size_type>(NUM_INSERTS + 1));
}

// Reproduction for the reported native crash in a multi-threaded environment
// (last frame: LinkAnnotation_GetDestination). Resolving a named destination
// reaches Document::GetDocumentCatalog, which lazily initializes a cached
// Catalog (mutable m_catalog) with no synchronization.
//
// This test isolates that member: a freshly created document leaves m_catalog
// cold (CreateCatalog only inserts /Root into the trailer, it does not populate
// the cache), so the first concurrent Document_GetCatalog calls all hit the
// lazy-init path simultaneously. A correct implementation caches exactly one
// instance, so every concurrent call MUST return the same Catalog handle.
// The double-init race produces distinct Catalog instances (and races on the
// underlying Deferred<> pointer / refcount, which can also crash).
//
// Each document only races on its first access, so we repeat over many fresh
// documents to get many cold-cache windows, and use a spin barrier so all
// threads are released into the cold cache at the same moment.
TEST(CatalogThreadSafety, ConcurrentLazyInitReturnsSameInstance) {
    constexpr int NUM_DOCUMENTS = 500;
    constexpr int NUM_THREADS = 16;

    std::atomic<int> mismatch_count{0};
    std::atomic<int> error_count{0};

    for (int d = 0; d < NUM_DOCUMENTS; ++d) {
        HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
        HandleGuard<FileHandle, File_Release> file;
        HandleGuard<DocumentHandle, Document_Release> doc;

        ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(io_stream, "catalog_race", file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_CreateFile(file, doc.out()), VANILLAPDF_ERROR_SUCCESS);

        // Spin barrier so every thread hits the cold cache simultaneously
        std::atomic<int> ready{0};
        std::atomic<bool> go{false};

        std::vector<CatalogHandle*> catalogs(NUM_THREADS, nullptr);
        std::vector<std::thread> threads;

        for (int t = 0; t < NUM_THREADS; ++t) {
            threads.emplace_back([&, t]() {
                ready.fetch_add(1);
                while (!go.load()) { std::this_thread::yield(); }

                CatalogHandle* catalog = nullptr;
                if (Document_GetCatalog(doc, &catalog) == VANILLAPDF_ERROR_SUCCESS) {
                    catalogs[t] = catalog;
                } else {
                    error_count.fetch_add(1);
                }
            });
        }

        while (ready.load() < NUM_THREADS) { std::this_thread::yield(); }
        go.store(true);

        for (auto& thread : threads) {
            thread.join();
        }

        // Every thread must observe the same cached Catalog instance
        CatalogHandle* first = nullptr;
        for (auto* catalog : catalogs) {
            if (catalog == nullptr) {
                continue;
            }

            if (first == nullptr) {
                first = catalog;
            } else if (catalog != first) {
                mismatch_count.fetch_add(1);
            }
        }

        for (auto* catalog : catalogs) {
            if (catalog != nullptr) {
                Catalog_Release(catalog);
            }
        }
    }

    EXPECT_EQ(error_count.load(), 0);
    EXPECT_EQ(mismatch_count.load(), 0)
        << "Document::GetDocumentCatalog returned multiple Catalog instances under concurrency";
}

// FieldTree::AddRootChild holds the field-cache lock across the whole mutation,
// so concurrent appends on the same tree must never lose a field, and
// concurrent readers must never observe the append-only enumeration
// shrinking.
TEST(FieldTreeThreadSafety, ConcurrentAddRootChildKeepsEnumerationConsistent) {
    constexpr int NUM_WRITER_THREADS = 8;
    constexpr int FIELDS_PER_THREAD = 100;
    constexpr int NUM_READER_THREADS = 4;
    constexpr int TOTAL_FIELDS = NUM_WRITER_THREADS * FIELDS_PER_THREAD;

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> doc;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "form_addfield_race", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, doc.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InteractiveFormHandle, InteractiveForm_Release> form;
    ASSERT_EQ(InteractiveForm_CreateFromDocument(doc, form.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FieldTreeHandle, FieldTree_Release> tree;
    ASSERT_EQ(FieldTree_CreateFromDocument(doc, tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InteractiveForm_SetFieldTree(form, tree), VANILLAPDF_ERROR_SUCCESS);

    // Registering the field dictionaries allocates cross-reference entries,
    // which is not the subject here - prepare every field up front so the
    // threads race purely on AddRootChild against an empty hierarchy. Each field
    // needs a distinct name, since duplicates are rejected on write.
    std::vector<FieldHandle*> fields(TOTAL_FIELDS, nullptr);

    for (int i = 0; i < TOTAL_FIELDS; ++i) {
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> field_dictionary;
        ASSERT_EQ(DictionaryObject_Create(field_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

        std::string partial_name = "field" + std::to_string(i);

        HandleGuard<NameObjectHandle, NameObject_Release> name_key;
        HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name_literal;
        HandleGuard<StringObjectHandle, StringObject_Release> name_string;
        HandleGuard<ObjectHandle, Object_Release> name_object;
        ASSERT_EQ(NameObject_CreateFromDecodedString("T", name_key.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(partial_name.c_str(), name_literal.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(LiteralStringObject_ToStringObject(name_literal, name_string.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StringObject_ToObject(name_string, name_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_Insert(field_dictionary, name_key, name_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> dictionary_object;
        ASSERT_EQ(DictionaryObject_ToObject(field_dictionary, dictionary_object.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> entry;
        ASSERT_EQ(File_AllocateNewEntry(file, entry.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefUsedEntry_SetReference(entry, dictionary_object), VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(Field_CreateFromDictionary(field_dictionary, &fields[i]), VANILLAPDF_ERROR_SUCCESS);
    }

    // Spin barrier so the writers race the cold cache-build path
    std::atomic<int> ready{0};
    std::atomic<bool> go{false};
    std::atomic<int> writers_remaining{NUM_WRITER_THREADS};
    std::atomic<int> error_count{0};
    std::atomic<int> shrink_count{0};

    std::vector<std::thread> threads;
    threads.reserve(NUM_WRITER_THREADS + NUM_READER_THREADS);

    for (int t = 0; t < NUM_WRITER_THREADS; ++t) {
        threads.emplace_back([&, t]() {
            ready.fetch_add(1);
            while (!go.load()) { std::this_thread::yield(); }

            for (int i = 0; i < FIELDS_PER_THREAD; ++i) {
                if (FieldTree_AddRootChild(tree, fields[t * FIELDS_PER_THREAD + i]) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                }
            }

            writers_remaining.fetch_sub(1);
        });
    }

    for (int t = 0; t < NUM_READER_THREADS; ++t) {
        threads.emplace_back([&]() {
            ready.fetch_add(1);
            while (!go.load()) { std::this_thread::yield(); }

            size_type last_count = 0;
            while (writers_remaining.load() > 0) {
                size_type count = 0;
                if (FieldTree_GetFieldCount(tree, &count) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                    continue;
                }

                // Fields are only appended, so the enumeration never shrinks
                if (count < last_count) {
                    shrink_count.fetch_add(1);
                }
                last_count = count;

                // The observed count only grows, so the last index stays valid
                if (count > 0) {
                    FieldHandle* observed_field = nullptr;
                    if (FieldTree_GetField(tree, count - 1, &observed_field) != VANILLAPDF_ERROR_SUCCESS) {
                        error_count.fetch_add(1);
                    } else {
                        Field_Release(observed_field);
                    }
                }
            }
        });
    }

    while (ready.load() < NUM_WRITER_THREADS + NUM_READER_THREADS) { std::this_thread::yield(); }
    go.store(true);

    for (auto& thread : threads) {
        thread.join();
    }

    EXPECT_EQ(error_count.load(), 0);
    EXPECT_EQ(shrink_count.load(), 0)
        << "A concurrent reader observed the append-only field enumeration shrinking";

    size_type final_count = 0;
    ASSERT_EQ(FieldTree_GetFieldCount(tree, &final_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(final_count, static_cast<size_type>(TOTAL_FIELDS))
        << "Concurrent AddRootChild calls lost fields";

    for (auto* prepared_field : fields) {
        if (prepared_field != nullptr) {
            Field_Release(prepared_field);
        }
    }
}

// Give the document a few more pages, each carrying a content stream, so that
// the walk below has a real page pipeline to traverse rather than the single
// empty page Document_CreateFile leaves behind.
void AppendPagesWithContents(DocumentHandle* doc, PageTreeHandle* page_tree, int count) {
    for (int i = 0; i < count; ++i) {
        HandleGuard<PageObjectHandle, PageObject_Release> page;
        HandleGuard<PageContentsHandle, PageContents_Release> contents;

        ASSERT_EQ(PageObject_CreateFromDocument(doc, page.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(PageContents_CreateFromDocument(doc, contents.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(PageObject_SetContents(page, contents), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);
    }
}

// What one walking thread observed. The two handles are kept so the caller can
// compare instance identity across threads; everything else is released as the
// walk goes.
struct SemanticWalkObservation {
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    size_type page_count = 0;
    int errors = 0;
};

// Walk the chain a viewer actually follows to paint a page:
// document -> catalog -> page tree -> page -> contents -> instructions.
//
// Every level of it caches lazily, so a walk that starts on a cold document
// exercises Document::m_catalog, Catalog::m_pages, PageTree's flat page cache,
// PageObject::m_contents and PageContents::m_instructions in one pass.
void SemanticWalkWorker(DocumentHandle* doc, SemanticWalkObservation& observation) {
    if (Document_GetCatalog(doc, &observation.catalog) != VANILLAPDF_ERROR_SUCCESS) {
        observation.errors += 1;
        return;
    }

    if (Catalog_GetPages(observation.catalog, &observation.page_tree) != VANILLAPDF_ERROR_SUCCESS) {
        observation.errors += 1;
        return;
    }

    if (PageTree_GetPageCount(observation.page_tree, &observation.page_count) != VANILLAPDF_ERROR_SUCCESS) {
        observation.errors += 1;
        return;
    }

    // Pages are indexed from 1
    for (size_type at = 1; at <= observation.page_count; ++at) {
        PageObjectHandle* page = nullptr;
        if (PageTree_GetPage(observation.page_tree, at, &page) != VANILLAPDF_ERROR_SUCCESS) {
            observation.errors += 1;
            continue;
        }

        // The first page carries no contents, so a missing entry is expected
        // and only a hard failure below counts as an error
        PageContentsHandle* contents = nullptr;
        if (PageObject_GetContents(page, &contents) == VANILLAPDF_ERROR_SUCCESS) {
            ContentInstructionCollectionHandle* instructions = nullptr;
            if (PageContents_GetInstructionCollection(contents, &instructions) == VANILLAPDF_ERROR_SUCCESS) {
                size_type instruction_count = 0;
                if (ContentInstructionCollection_GetSize(instructions, &instruction_count) != VANILLAPDF_ERROR_SUCCESS) {
                    observation.errors += 1;
                }

                ContentInstructionCollection_Release(instructions);
            }

            PageContents_Release(contents);
        }

        PageObject_Release(page);
    }
}

// Regression test for lazy caches along the page pipeline, of which
// Catalog::Pages was the one still hand-rolled.
//
// Document::GetDocumentCatalog was moved onto CachedValue, but Catalog::Pages
// kept the older form - test the cache, build a PageTree, assign to the mutable
// member - which is unsafe under concurrent first access: two threads both see
// the empty cache, both construct, and both assign over the same refcounted
// member, racing on its pointer and reference count.
//
// Rather than poking that one accessor, this walks the whole chain a viewer
// follows to paint a page, so any level of it that caches unsafely shows up
// here. A correct implementation hands every thread the same cached Catalog and
// the same cached PageTree, and every thread agrees on the page count.
//
// Each document only races on its first access, so many fresh documents are
// used to get many cold-cache windows, with a spin barrier releasing all
// threads into the cold caches at the same moment.
TEST(SemanticLayerThreadSafety, ConcurrentPagePipelineWalkIsConsistent) {
    constexpr int NUM_DOCUMENTS = 250;
    constexpr int NUM_THREADS = 16;
    constexpr int EXTRA_PAGES = 3;

    std::atomic<int> catalog_mismatches{0};
    std::atomic<int> page_tree_mismatches{0};
    std::atomic<int> page_count_mismatches{0};
    std::atomic<int> error_count{0};

    bigint_type baseline_objects = 0;

    for (int d = 0; d < NUM_DOCUMENTS; ++d) {
        {
            HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
            HandleGuard<FileHandle, File_Release> file;

            ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(File_CreateStream(io_stream, "page_pipeline_race", file.out()), VANILLAPDF_ERROR_SUCCESS);

            // Build the pages through a document that is then dropped entirely.
            // Releasing only the handles would not help - the page tree is
            // cached on the catalog, and the catalog on the document, so the
            // caches stay warm for as long as that document lives.
            {
                HandleGuard<DocumentHandle, Document_Release> setup_doc;
                HandleGuard<CatalogHandle, Catalog_Release> setup_catalog;
                HandleGuard<PageTreeHandle, PageTree_Release> setup_pages;

                ASSERT_EQ(Document_CreateFile(file, setup_doc.out()), VANILLAPDF_ERROR_SUCCESS);
                ASSERT_EQ(Document_GetCatalog(setup_doc, setup_catalog.out()), VANILLAPDF_ERROR_SUCCESS);
                ASSERT_EQ(Catalog_GetPages(setup_catalog, setup_pages.out()), VANILLAPDF_ERROR_SUCCESS);

                AppendPagesWithContents(setup_doc, setup_pages, EXTRA_PAGES);
            }

            // Re-open the same file. The previous document is gone, so this is a
            // fresh one whose catalog and page tree caches are both cold.
            HandleGuard<DocumentHandle, Document_Release> doc;
            ASSERT_EQ(Document_OpenFile(file, doc.out()), VANILLAPDF_ERROR_SUCCESS);

            std::atomic<int> ready{0};
            std::atomic<bool> go{false};

            std::vector<SemanticWalkObservation> observations(NUM_THREADS);
            std::vector<std::thread> threads;

            for (int t = 0; t < NUM_THREADS; ++t) {
                threads.emplace_back([&, t]() {
                    ready.fetch_add(1);
                    while (!go.load()) { std::this_thread::yield(); }

                    SemanticWalkWorker(doc, observations[t]);
                });
            }

            while (ready.load() < NUM_THREADS) { std::this_thread::yield(); }
            go.store(true);

            for (auto& thread : threads) {
                thread.join();
            }

            const SemanticWalkObservation* first = nullptr;
            for (const auto& observation : observations) {
                error_count.fetch_add(observation.errors);

                if (observation.catalog == nullptr || observation.page_tree == nullptr) {
                    continue;
                }

                if (first == nullptr) {
                    first = &observation;
                    continue;
                }

                if (observation.catalog != first->catalog) {
                    catalog_mismatches.fetch_add(1);
                }

                if (observation.page_tree != first->page_tree) {
                    page_tree_mismatches.fetch_add(1);
                }

                if (observation.page_count != first->page_count) {
                    page_count_mismatches.fetch_add(1);
                }
            }

            for (const auto& observation : observations) {
                if (observation.page_tree != nullptr) {
                    PageTree_Release(observation.page_tree);
                }

                if (observation.catalog != nullptr) {
                    Catalog_Release(observation.catalog);
                }
            }
        }

        // Take the baseline once the first document has been built and torn
        // down, so anything allocated lazily on the way is already accounted for
        if (d == 0) {
            ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&baseline_objects), VANILLAPDF_ERROR_SUCCESS);
        }
    }

    EXPECT_EQ(error_count.load(), 0);
    EXPECT_EQ(catalog_mismatches.load(), 0)
        << "Document::GetDocumentCatalog returned multiple Catalog instances under concurrency";
    EXPECT_EQ(page_tree_mismatches.load(), 0)
        << "Catalog::Pages returned multiple PageTree instances under concurrency";
    EXPECT_EQ(page_count_mismatches.load(), 0)
        << "Threads disagreed on the page count, the page tree cache was built concurrently";

    // Every document and handle above has been released, so the live object
    // count has to be back where it started
    bigint_type remaining_objects = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&remaining_objects), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(remaining_objects, baseline_objects);
}

// Regression test for concurrent PageTree::Append on a tree that already has
// a Kids array (#529). Append grew the root Kids array and then refreshed the
// Count entries with no lock across the two steps, and the refresh iterated
// the Kids array directly. Another thread's append reallocating the array
// left those iterators dangling, which crashed the process with an access
// violation rather than merely producing a wrong count.
//
// Mutators now hold the page-cache lock for their whole body, so every append
// has to land and the final Count has to match, also after a save and reopen.
// Readers run alongside and check the append-only page count never shrinks.
//
// The pages are created up front on this thread. Allocating their
// cross-reference entries concurrently is a separate race in
// File::AllocateNewEntry and the xref tables, not the subject here.
TEST(PageTreeThreadSafety, ConcurrentAppendKeepsPageCountConsistent) {
    constexpr int NUM_DOCUMENTS = 10;
    constexpr int NUM_WRITER_THREADS = 8;
    constexpr int APPENDS_PER_THREAD = 25;
    constexpr int NUM_READER_THREADS = 2;
    constexpr int INITIAL_PAGES = 10;
    constexpr size_type EXPECTED_PAGES = INITIAL_PAGES + NUM_WRITER_THREADS * APPENDS_PER_THREAD;

    for (int d = 0; d < NUM_DOCUMENTS; ++d) {
        HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
        HandleGuard<FileHandle, File_Release> source_file;
        HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> existing_stream;
        HandleGuard<FileHandle, File_Release> saved_existing_file;

        ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(source_stream, "page_tree_source", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(InputOutputStream_CreateFromMemory(existing_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(existing_stream, "page_tree_existing", saved_existing_file.out()), VANILLAPDF_ERROR_SUCCESS);

        // Build an existing multi-page document and save it, so the threads
        // below race on a parsed tree whose root Kids array is already present
        {
            HandleGuard<DocumentHandle, Document_Release> setup_doc;
            HandleGuard<CatalogHandle, Catalog_Release> setup_catalog;
            HandleGuard<PageTreeHandle, PageTree_Release> setup_pages;

            ASSERT_EQ(Document_CreateFile(source_file, setup_doc.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(Document_GetCatalog(setup_doc, setup_catalog.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(Catalog_GetPages(setup_catalog, setup_pages.out()), VANILLAPDF_ERROR_SUCCESS);

            // Document_CreateFile already leaves one empty page behind
            for (int i = 1; i < INITIAL_PAGES; ++i) {
                HandleGuard<PageObjectHandle, PageObject_Release> page;
                ASSERT_EQ(PageObject_CreateFromDocument(setup_doc, page.out()), VANILLAPDF_ERROR_SUCCESS);
                ASSERT_EQ(PageTree_AppendPage(setup_pages, page), VANILLAPDF_ERROR_SUCCESS);
            }

            ASSERT_EQ(Document_SaveFile(setup_doc, saved_existing_file), VANILLAPDF_ERROR_SUCCESS);
        }

        HandleGuard<FileHandle, File_Release> existing_file;
        HandleGuard<DocumentHandle, Document_Release> doc;
        HandleGuard<CatalogHandle, Catalog_Release> catalog;
        HandleGuard<PageTreeHandle, PageTree_Release> pages;

        ASSERT_EQ(File_OpenStream(existing_stream, "page_tree_existing", existing_file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_Initialize(existing_file), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_OpenFile(existing_file, doc.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_GetCatalog(doc, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Catalog_GetPages(catalog, pages.out()), VANILLAPDF_ERROR_SUCCESS);

        size_type initial_count = 0;
        ASSERT_EQ(PageTree_GetPageCount(pages, &initial_count), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(initial_count, static_cast<size_type>(INITIAL_PAGES));

        std::vector<PageObjectHandle*> new_pages(NUM_WRITER_THREADS * APPENDS_PER_THREAD, nullptr);
        for (auto& new_page : new_pages) {
            ASSERT_EQ(PageObject_CreateFromDocument(doc, &new_page), VANILLAPDF_ERROR_SUCCESS);
        }

        // Spin barrier so all threads start mutating at the same moment
        std::atomic<int> ready = 0;
        std::atomic<bool> go = false;
        std::atomic<int> writers_remaining = NUM_WRITER_THREADS;
        std::atomic<int> error_count = 0;
        std::atomic<int> shrink_count = 0;

        std::vector<std::thread> threads;
        threads.reserve(NUM_WRITER_THREADS + NUM_READER_THREADS);

        for (int t = 0; t < NUM_WRITER_THREADS; ++t) {
            threads.emplace_back([&, t]() {
                ready.fetch_add(1);
                while (!go.load()) { std::this_thread::yield(); }

                for (int i = 0; i < APPENDS_PER_THREAD; ++i) {
                    auto page = new_pages[t * APPENDS_PER_THREAD + i];
                    if (PageTree_AppendPage(pages, page) != VANILLAPDF_ERROR_SUCCESS) {
                        error_count.fetch_add(1);
                    }
                }

                writers_remaining.fetch_sub(1);
            });
        }

        for (int t = 0; t < NUM_READER_THREADS; ++t) {
            threads.emplace_back([&]() {
                ready.fetch_add(1);
                while (!go.load()) { std::this_thread::yield(); }

                size_type last_count = 0;
                while (writers_remaining.load() > 0) {
                    size_type count = 0;
                    if (PageTree_GetPageCount(pages, &count) != VANILLAPDF_ERROR_SUCCESS) {
                        error_count.fetch_add(1);
                        continue;
                    }

                    // Pages are only appended, so the count never shrinks
                    if (count < last_count) {
                        shrink_count.fetch_add(1);
                    }
                    last_count = count;

                    // The observed count only grows, so the last page stays valid
                    PageObjectHandle* observed_page = nullptr;
                    if (PageTree_GetPage(pages, count, &observed_page) != VANILLAPDF_ERROR_SUCCESS) {
                        error_count.fetch_add(1);
                    } else {
                        PageObject_Release(observed_page);
                    }
                }
            });
        }

        while (ready.load() < NUM_WRITER_THREADS + NUM_READER_THREADS) { std::this_thread::yield(); }
        go.store(true);

        for (auto& thread : threads) {
            thread.join();
        }

        for (auto* new_page : new_pages) {
            if (new_page != nullptr) {
                PageObject_Release(new_page);
            }
        }

        EXPECT_EQ(error_count.load(), 0);
        EXPECT_EQ(shrink_count.load(), 0)
            << "A concurrent reader observed the append-only page count shrinking";

        size_type final_count = 0;
        ASSERT_EQ(PageTree_GetPageCount(pages, &final_count), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(final_count, EXPECTED_PAGES)
            << "Concurrent PageTree_AppendPage calls lost pages";

        // The count has to survive a save and reopen as well
        HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
        HandleGuard<FileHandle, File_Release> saved_file;
        ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(saved_stream, "page_tree_saved", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_SaveFile(doc, saved_file), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<FileHandle, File_Release> reloaded_file;
        HandleGuard<DocumentHandle, Document_Release> reloaded_doc;
        HandleGuard<CatalogHandle, Catalog_Release> reloaded_catalog;
        HandleGuard<PageTreeHandle, PageTree_Release> reloaded_pages;

        ASSERT_EQ(File_OpenStream(saved_stream, "page_tree_saved", reloaded_file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_Initialize(reloaded_file), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_OpenFile(reloaded_file, reloaded_doc.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_GetCatalog(reloaded_doc, reloaded_catalog.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Catalog_GetPages(reloaded_catalog, reloaded_pages.out()), VANILLAPDF_ERROR_SUCCESS);

        size_type reloaded_count = 0;
        ASSERT_EQ(PageTree_GetPageCount(reloaded_pages, &reloaded_count), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(reloaded_count, EXPECTED_PAGES)
            << "The page count did not survive a save and reopen";
    }
}

// Regression test for the shared input-stream cursor race in File::GetByteRange.
//
// A single PDF File is backed by one input stream with a single read cursor. Reading a
// signature's ByteRange (File::GetByteRange) seeks the cursor and then reads from it.
// If that seek+read is not performed atomically under the stream's exclusive lock, a
// second thread that is also reading the file (here: another signature validation, which
// is exactly the desktop-app scenario of validating signatures while the file is being
// used by another thread) moves the cursor in between, so the reader reconstructs the
// wrong signed bytes. The PKCS#7 digest then no longer matches and IsDocumentIntact
// becomes false intermittently (matching the observed CMS_SignerInfo_verify_content
// failures), even though the document on disk is perfectly intact.
//
// Note: this race is independent of the storage backend. Loading the whole file into
// memory does NOT avoid it, because the in-memory stream still exposes a single shared
// cursor - the fix is to make the seek+read atomic, not to change where the bytes live.
//
// Without the lock in File::GetByteRange this test fails (some validations report the
// document as not intact, or the verification call fails outright). With the lock it is
// deterministically stable.
TEST(GetByteRangeThreadSafety, ConcurrentSignatureValidationKeepsDocumentIntact) {
    constexpr int NUM_THREADS = 8;
    constexpr int ITERATIONS_PER_THREAD = 150;

    InputOutputStreamHandle* source_stream = nullptr;
    InputOutputStreamHandle* signed_stream = nullptr;
    FileHandle* source_file = nullptr;
    FileHandle* signed_file = nullptr;
    BufferHandle* pkcs12_buffer = nullptr;
    PKCS12KeyHandle* pkcs12_key = nullptr;
    SigningKeyHandle* signing_key = nullptr;
    DateHandle* signing_time = nullptr;
    DocumentSignatureSettingsHandle* signature_settings = nullptr;
    DocumentHandle* source_document = nullptr;
    DocumentHandle* signed_document = nullptr;
    CatalogHandle* catalog = nullptr;
    InteractiveFormHandle* acro_form = nullptr;
    FieldTreeHandle* field_tree = nullptr;
    FieldHandle* field = nullptr;
    SignatureFieldHandle* sig_field = nullptr;
    DigitalSignatureHandle* digital_signature = nullptr;
    TrustedCertificateStoreHandle* trust_store = nullptr;

    // Step 1: Create a simple PDF document in memory and sign it, producing a
    // self-contained signed PDF in the signed_stream (no external file needed).
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&source_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "memory_source.pdf", &source_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, &source_document), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                    SIGNING_CERTIFICATE_SIZE, &pkcs12_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, &pkcs12_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, &signing_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_CreateCurrent(&signing_time), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentSignatureSettings_Create(&signature_settings), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningKey(signature_settings, signing_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetDigest(signature_settings, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningTime(signature_settings, signing_time), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(&signed_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(signed_stream, "memory_signed.pdf", &signed_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Sign(source_document, signed_file, signature_settings), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_Release(source_document), VANILLAPDF_ERROR_SUCCESS);
    source_document = nullptr;
    ASSERT_EQ(File_Release(source_file), VANILLAPDF_ERROR_SUCCESS);
    source_file = nullptr;
    ASSERT_EQ(File_Release(signed_file), VANILLAPDF_ERROR_SUCCESS);
    signed_file = nullptr;

    // Step 2: Reopen the signed document and navigate to its digital signature.
    ASSERT_EQ(File_OpenStream(signed_stream, "memory_signed.pdf", &signed_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(signed_file, &signed_document), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_GetCatalog(signed_document, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetAcroForm(catalog, &acro_form), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InteractiveForm_GetFieldTree(acro_form, &field_tree), VANILLAPDF_ERROR_SUCCESS);

    size_type field_count = 0;
    ASSERT_EQ(FieldTree_GetFieldCount(field_tree, &field_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GT(field_count, 0);

    ASSERT_EQ(FieldTree_GetField(field_tree, 0, &field), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureField_FromField(field, &sig_field), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureField_GetValue(sig_field, &digital_signature), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(digital_signature, nullptr);

    ASSERT_EQ(TrustedCertificateStore_Create(&trust_store), VANILLAPDF_ERROR_SUCCESS);

    // Step 3: Single-threaded warm-up. This both proves the document is valid when
    // accessed serially and forces all lazily-loaded objects referenced during
    // verification to be initialized, so the concurrent phase below exercises the
    // ByteRange file reads rather than first-touch object parsing. It also seeds the
    // trust store with the (self-signed) signer certificate.
    {
        SignatureVerificationResultHandle* warmup = nullptr;
        ASSERT_EQ(DigitalSignatureExtensions_Verify(digital_signature, signed_document, trust_store,
                  nullptr, &warmup), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(warmup, nullptr);

        boolean_type warmup_intact = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(SignatureVerificationResult_IsDocumentIntact(warmup, &warmup_intact), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(warmup_intact, VANILLAPDF_RV_TRUE) << "Document must be intact when validated serially";

        BufferHandle* signer_cert = nullptr;
        ASSERT_EQ(SignatureVerificationResult_GetSignerCertificate(warmup, &signer_cert), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, signer_cert), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Buffer_Release(signer_cert), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SignatureVerificationResult_Release(warmup), VANILLAPDF_ERROR_SUCCESS);
    }

    // Step 4: Concurrent phase. Many threads validate the SAME signature on the SAME
    // document at the same time. Each validation reconstructs the signed bytes via
    // File::GetByteRange. The document never changes, so every validation must report
    // the document as intact. Any "not intact" result (or failed call) means a
    // concurrent validation corrupted the shared stream cursor of another.
    std::atomic<int> not_intact_count{0};
    std::atomic<int> verify_error_count{0};

    std::vector<std::thread> threads;
    threads.reserve(NUM_THREADS);

    for (int t = 0; t < NUM_THREADS; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < ITERATIONS_PER_THREAD; ++i) {
                SignatureVerificationResultHandle* result = nullptr;
                error_type rv = DigitalSignatureExtensions_Verify(
                    digital_signature, signed_document, trust_store, nullptr, &result);

                if (rv != VANILLAPDF_ERROR_SUCCESS || result == nullptr) {
                    verify_error_count++;
                    continue;
                }

                boolean_type is_intact = VANILLAPDF_RV_FALSE;
                if (SignatureVerificationResult_IsDocumentIntact(result, &is_intact) != VANILLAPDF_ERROR_SUCCESS
                    || is_intact != VANILLAPDF_RV_TRUE) {
                    not_intact_count++;
                }

                SignatureVerificationResult_Release(result);
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    EXPECT_EQ(not_intact_count.load(), 0)
        << "Concurrent signature validations corrupted the shared input cursor: "
        << "a perfectly intact document was reported as tampered.";
    EXPECT_EQ(verify_error_count.load(), 0)
        << "Concurrent signature validations failed outright due to the shared input cursor race.";

    // Cleanup
    if (digital_signature) DigitalSignature_Release(digital_signature);
    if (sig_field) SignatureField_Release(sig_field);
    if (field) Field_Release(field);
    if (field_tree) FieldTree_Release(field_tree);
    if (acro_form) InteractiveForm_Release(acro_form);
    if (catalog) Catalog_Release(catalog);
    if (trust_store) TrustedCertificateStore_Release(trust_store);
    if (signed_document) Document_Release(signed_document);
    if (signed_file) File_Release(signed_file);
    if (signature_settings) DocumentSignatureSettings_Release(signature_settings);
    if (signing_time) Date_Release(signing_time);
    if (signing_key) SigningKey_Release(signing_key);
    if (pkcs12_key) PKCS12Key_Release(pkcs12_key);
    if (pkcs12_buffer) Buffer_Release(pkcs12_buffer);
    if (signed_stream) InputOutputStream_Release(signed_stream);
    if (source_stream) InputOutputStream_Release(source_stream);
}

// Regression test for the Document create guard against a stale registry entry.
//
// Document::CreateFile guards on SemanticUtils::HasMappedDocument, which
// originally reported mere key-presence in the global File*-keyed document
// registry. The sibling open path (GetOrCreateDocument) additionally required
// found->second.IsActive(), so only the create path trusted dead entries.
//
// A stale, inactive entry is easy to produce: the Document constructor calls
// AddDocumentMapping BEFORE Initialize(), so opening a file that fails to
// initialize maps the File and then throws, and ~Document never runs to erase
// the entry. Once that File is released its address becomes free, and the next
// File the allocator hands out frequently reuses it. With a presence-only
// guard, Document_CreateFile for that brand-new File then wrongly fails with
// "the file instance was already opened".
//
// This does not require threads - it is a plain registry-consistency bug. It
// only surfaced through the Python binding once #40 let create/open/destroy
// overlap (previously the GIL serialized them), and it reproduced most easily
// on macOS whose allocator recycles freed addresses aggressively. The loop
// below reproduces it deterministically on any platform: each iteration seeds a
// stale entry via a failed open, frees the File, then immediately creates a new
// document whose File tends to land on the just-freed address.
TEST(DocumentCreateThreadSafety, StaleRegistryEntryDoesNotBlockCreate) {
    constexpr int ITERATIONS = 2000;

    for (int i = 0; i < ITERATIONS; ++i) {
        std::string name = "stale_registry_" + std::to_string(i);

        // Seed a stale, inactive registry entry: opening an empty stream as a
        // document maps the File (Document ctor) and then fails in Initialize(),
        // so the entry is never erased. Releasing the File frees its address
        // while the dead entry lingers in the registry.
        {
            HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
            HandleGuard<FileHandle, File_Release> file;

            ASSERT_EQ(InputOutputStream_CreateFromMemory(stream.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(File_OpenStream(stream, name.c_str(), file.out()), VANILLAPDF_ERROR_SUCCESS);

            DocumentHandle* doc = nullptr;
            error_type rv = Document_OpenFile(file, &doc);
            ASSERT_NE(rv, VANILLAPDF_ERROR_SUCCESS)
                << "empty file was expected to fail initialization and seed a stale registry entry";

            if (doc != nullptr) {
                Document_Release(doc);
            }
        }

        // Create a real document. Its fresh File frequently reuses the address
        // just freed above, colliding with the stale entry. The create guard
        // must treat that dead entry as absent; a presence-only guard reports
        // the fresh file as already opened.
        {
            HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
            HandleGuard<FileHandle, File_Release> file;
            HandleGuard<DocumentHandle, Document_Release> doc;

            ASSERT_EQ(InputOutputStream_CreateFromMemory(stream.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(File_CreateStream(stream, name.c_str(), file.out()), VANILLAPDF_ERROR_SUCCESS);

            error_type rv = Document_CreateFile(file, doc.out());
            ASSERT_EQ(rv, VANILLAPDF_ERROR_SUCCESS)
                << "iteration " << i << ": a stale registry entry blocked a valid "
                << "Document_CreateFile - the create guard is not liveness-aware";
        }
    }
}

// Positive counterpart to the guard: creating a second document for a file that
// already has a LIVE document must fail. This exercises the create guard's
// active-entry path - HasMappedDocument finds a present, IsActive() entry and
// reports the file as already opened - whereas StaleRegistryEntryDoesNotBlockCreate
// above covers the present-but-inactive case.
TEST(DocumentCreateThreadSafety, CreateOnAlreadyOpenFileFails) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> doc;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(stream, "already_open", file.out()), VANILLAPDF_ERROR_SUCCESS);

    // First create registers a live document mapping for the file.
    ASSERT_EQ(Document_CreateFile(file, doc.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(doc.get(), nullptr);

    // While that document is still alive, a second create on the same file must
    // be rejected - the registry already holds an active entry for it.
    HandleGuard<DocumentHandle, Document_Release> second_doc;
    error_type rv = Document_CreateFile(file, second_doc.out());
    EXPECT_NE(rv, VANILLAPDF_ERROR_SUCCESS)
        << "creating a second document for an already-open file must fail";
    EXPECT_EQ(second_doc.get(), nullptr);
}

// Creates a document with streams whose /Length is an indirect reference
// to a separate integer object, and saves it into the given memory stream.
// The stream lengths match the bodies, so the writer keeps them indirect.
static void SaveDocumentWithIndirectStreamLengths(
    int stream_count,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "indirect_length_source", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);

    // The writer saves only reachable objects, so the streams are listed in the page dictionary
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> pages;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, pages.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(pages, page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> stream_array;
    HandleGuard<ObjectHandle, Object_Release> stream_array_object;
    HandleGuard<NameObjectHandle, NameObject_Release> stream_array_key;

    ASSERT_EQ(ArrayObject_Create(stream_array.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_ToObject(stream_array, stream_array_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("TestStreams", stream_array_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, stream_array_key, stream_array_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> length_key;
    ASSERT_EQ(NameObject_CreateFromEncodedString("Length", length_key.out()), VANILLAPDF_ERROR_SUCCESS);

    for (int i = 0; i < stream_count; ++i) {
        std::string contents = "BT /F1 12 Tf 72 712 Td (Stream number " + std::to_string(i) + ") Tj ET";

        // The length is a separate indirect object
        HandleGuard<IntegerObjectHandle, IntegerObject_Release> length;
        HandleGuard<ObjectHandle, Object_Release> length_object;
        HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> length_entry;

        ASSERT_EQ(IntegerObject_Create(length.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_SetIntegerValue(length, contents.size()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_ToObject(length, length_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_AllocateNewEntry(file, length_entry.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefUsedEntry_SetReference(length_entry, length_object), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> length_reference;
        HandleGuard<ObjectHandle, Object_Release> length_reference_object;

        ASSERT_EQ(IndirectReferenceObject_Create(length_reference.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(length_reference, length_object), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_ToObject(length_reference, length_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);

        // The stream refers to its length indirectly
        HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
        HandleGuard<BufferHandle, Buffer_Release> body;
        HandleGuard<ObjectHandle, Object_Release> stream_object;
        HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> stream_entry;

        ASSERT_EQ(StreamObject_Create(stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Buffer_CreateFromData(contents.data(), contents.size(), body.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StreamObject_SetBody(stream, body), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_Insert(stream_header, length_key, length_reference_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StreamObject_ToObject(stream, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_AllocateNewEntry(file, stream_entry.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefUsedEntry_SetReference(stream_entry, stream_object), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> stream_reference;
        HandleGuard<ObjectHandle, Object_Release> stream_reference_object;

        ASSERT_EQ(IndirectReferenceObject_Create(stream_reference.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(stream_reference, stream_object), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_ToObject(stream_reference, stream_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(ArrayObject_Append(stream_array, stream_reference_object), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<FileHandle, File_Release> saved_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_io_stream, "indirect_length_saved", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(document, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

// Collects the used entries of every xref section of an initialized file,
// without loading the objects they refer to. Returns false on any error.
static bool CollectUsedEntries(
    FileHandle* file,
    std::vector<HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release>>& entries
) {
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> chain_iterator;

    if (File_XrefChain(file, chain.out()) != VANILLAPDF_ERROR_SUCCESS
        || XrefChain_GetIterator(chain, chain_iterator.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    while (true) {
        boolean_type chain_valid = VANILLAPDF_RV_FALSE;
        if (XrefChainIterator_IsValid(chain_iterator, &chain_valid) != VANILLAPDF_ERROR_SUCCESS) {
            return false;
        }

        if (chain_valid != VANILLAPDF_RV_TRUE) {
            return true;
        }

        HandleGuard<XrefHandle, Xref_Release> xref;
        HandleGuard<XrefIteratorHandle, XrefIterator_Release> xref_iterator;

        if (XrefChainIterator_GetValue(chain_iterator, xref.out()) != VANILLAPDF_ERROR_SUCCESS
            || Xref_GetIterator(xref, xref_iterator.out()) != VANILLAPDF_ERROR_SUCCESS) {
            return false;
        }

        while (true) {
            boolean_type xref_valid = VANILLAPDF_RV_FALSE;
            if (XrefIterator_IsValid(xref_iterator, &xref_valid) != VANILLAPDF_ERROR_SUCCESS) {
                return false;
            }

            if (xref_valid != VANILLAPDF_RV_TRUE) {
                break;
            }

            HandleGuard<XrefEntryHandle, XrefEntry_Release> entry;
            XrefEntryType entry_type = XrefEntryType_Null;

            if (XrefIterator_GetValue(xref_iterator, entry.out()) != VANILLAPDF_ERROR_SUCCESS
                || XrefEntry_GetType(entry, &entry_type) != VANILLAPDF_ERROR_SUCCESS) {
                return false;
            }

            if (entry_type == XrefEntryType_Used) {
                HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> used_entry;
                if (XrefUsedEntry_FromEntry(entry, used_entry.out()) != VANILLAPDF_ERROR_SUCCESS) {
                    return false;
                }

                entries.push_back(std::move(used_entry));
            }

            if (XrefIterator_Next(xref_iterator) != VANILLAPDF_ERROR_SUCCESS) {
                return false;
            }
        }

        if (XrefChainIterator_Next(chain_iterator) != VANILLAPDF_ERROR_SUCCESS) {
            return false;
        }
    }
}

// Regression test for the deadlock in XrefUsedEntry::Initialize.
//
// Initialize took the lock of the entry first and the input stream lock second.
// While it holds the input stream lock it parses the object. A stream with an
// indirect /Length resolves the length while it is parsed, which initializes a
// second entry and takes the lock of that entry. That is the opposite order:
//
//   Thread 1: Initialize(stream) -> input stream lock -> /Length -> lock of length entry
//   Thread 2: Initialize(length) -> lock of length entry -> input stream lock
//
// Initialize now takes the input stream lock first, the same order as parsing.
//
// Both threads load every object of a freshly opened file, in opposite orders,
// so that one of them parses a stream while the other initializes its length.
// Reaching the assertions at all is the point of the case, a regression
// deadlocks rather than fails.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/696
TEST(XrefEntryThreadSafety, ConcurrentInitializeWithIndirectStreamLength) {
    constexpr int STREAM_COUNT = 64;
    constexpr int ITERATIONS = 2000;

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocumentWithIndirectStreamLengths(STREAM_COUNT, saved_io_stream);
    ASSERT_FALSE(HasFatalFailure());

    // Verify serially that the saved file has the indirect lengths,
    // otherwise the race below would not exercise the nested initialization
    {
        HandleGuard<FileHandle, File_Release> file;
        ASSERT_EQ(File_OpenStream(saved_io_stream, "indirect_length_verify", file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

        std::vector<HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release>> entries;
        ASSERT_TRUE(CollectUsedEntries(file, entries));

        HandleGuard<NameObjectHandle, NameObject_Release> length_key;
        ASSERT_EQ(NameObject_CreateFromEncodedString("Length", length_key.out()), VANILLAPDF_ERROR_SUCCESS);

        int indirect_length_count = 0;
        for (auto& entry : entries) {
            HandleGuard<ObjectHandle, Object_Release> object;
            ASSERT_EQ(XrefUsedEntry_GetReference(entry, object.out()), VANILLAPDF_ERROR_SUCCESS);

            HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
            if (StreamObject_FromObject(object, stream.out()) != VANILLAPDF_ERROR_SUCCESS) {
                continue;
            }

            HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
            HandleGuard<ObjectHandle, Object_Release> length_object;
            ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(DictionaryObject_Find(stream_header, length_key, length_object.out()), VANILLAPDF_ERROR_SUCCESS);

            ObjectType length_type = ObjectType_Undefined;
            ASSERT_EQ(Object_GetObjectType(length_object, &length_type), VANILLAPDF_ERROR_SUCCESS);
            if (length_type == ObjectType_IndirectReference) {
                indirect_length_count += 1;
            }
        }

        ASSERT_EQ(indirect_length_count, STREAM_COUNT)
            << "the saved file must keep every stream /Length as an indirect reference";
    }

    std::atomic<int> error_count = 0;

    for (int iteration = 0; iteration < ITERATIONS; ++iteration) {
        HandleGuard<FileHandle, File_Release> file;
        ASSERT_EQ(File_OpenStream(saved_io_stream, "indirect_length_race", file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

        std::vector<HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release>> entries;
        ASSERT_TRUE(CollectUsedEntries(file, entries));

        std::atomic<int> ready_count = 0;

        auto load_entry = [&](size_t index) {
            HandleGuard<ObjectHandle, Object_Release> object;
            if (XrefUsedEntry_GetReference(entries[index], object.out()) != VANILLAPDF_ERROR_SUCCESS) {
                error_count += 1;
            }
        };

        std::thread ascending([&]() {
            ready_count += 1;
            while (ready_count.load() < 2) {
            }

            for (size_t i = 0; i < entries.size(); ++i) {
                load_entry(i);
            }
        });

        std::thread descending([&]() {
            ready_count += 1;
            while (ready_count.load() < 2) {
            }

            for (size_t i = entries.size(); i > 0; --i) {
                load_entry(i - 1);
            }
        });

        ascending.join();
        descending.join();
    }

    EXPECT_EQ(error_count.load(), 0);
}

// The library shares its name constants between all documents and threads.
// A lookup or an insert by const handle copies the name. The copy used to create
// the attribute list of the source on first access, without a lock.
// Serialization checks the attributes of the name, which also created the list.
// Each name only races on its first copy, so repeat over many fresh names,
// and use a spin barrier so all threads copy the same name at the same moment.
// A normal build does not fail reliably. The TSan build reports the data race.
TEST(NameObjectThreadSafety, ConcurrentKeyCopyDoesNotModifySource) {
    constexpr int NUM_NAMES = 500;
    constexpr int NUM_THREADS = 16;

    std::atomic<int> error_count = 0;

    for (int n = 0; n < NUM_NAMES; ++n) {
        HandleGuard<NameObjectHandle, NameObject_Release> name;
        ASSERT_EQ(NameObject_CreateFromDecodedString("SharedKey", name.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> name_object;
        ASSERT_EQ(NameObject_ToObject(name, name_object.out()), VANILLAPDF_ERROR_SUCCESS);

        std::atomic<int> ready = 0;
        std::atomic<bool> go = false;

        std::vector<std::thread> threads;
        for (int t = 0; t < NUM_THREADS; ++t) {
            threads.emplace_back([&]() {

                // Every thread inserts into its own dictionary, only the name is shared
                HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;
                HandleGuard<IntegerObjectHandle, IntegerObject_Release> value;
                HandleGuard<ObjectHandle, Object_Release> value_object;

                bool created = (DictionaryObject_Create(dictionary.out()) == VANILLAPDF_ERROR_SUCCESS)
                    && (IntegerObject_CreateFromIntegerValue(1, value.out()) == VANILLAPDF_ERROR_SUCCESS)
                    && (IntegerObject_ToObject(value, value_object.out()) == VANILLAPDF_ERROR_SUCCESS);

                ready.fetch_add(1);
                while (!go.load()) { std::this_thread::yield(); }

                if (!created) {
                    error_count.fetch_add(1);
                    return;
                }

                boolean_type contains = VANILLAPDF_RV_FALSE;
                if (DictionaryObject_InsertConst(dictionary, name, value_object, VANILLAPDF_RV_FALSE) != VANILLAPDF_ERROR_SUCCESS
                    || DictionaryObject_Contains(dictionary, name, &contains) != VANILLAPDF_ERROR_SUCCESS
                    || contains != VANILLAPDF_RV_TRUE) {
                    error_count.fetch_add(1);
                }

                HandleGuard<BufferHandle, Buffer_Release> pdf_buffer;
                if (Object_ToPdf(name_object, pdf_buffer.out()) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                }
            });
        }

        while (ready.load() < NUM_THREADS) { std::this_thread::yield(); }
        go.store(true);

        for (auto& thread : threads) {
            thread.join();
        }
    }

    EXPECT_EQ(error_count.load(), 0);
}

} /* thread_safety */
