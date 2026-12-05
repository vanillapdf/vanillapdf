#include "tools.h"
#include "concurrency.h"

namespace {

struct StressLoadOptions {
    std::string file;
    int threads = 2;
    int iterations = 1;
};

// Collects the entries of every cross-reference section, without loading the objects they refer to
int collect_entries(FileHandle* file, std::vector<XrefEntryGuard>& entries) {
    XrefChainGuard chain;
    XrefChainIteratorGuard chain_iterator;

    RETURN_ERROR_IF_NOT_SUCCESS(File_XrefChain(file, chain.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(XrefChain_GetIterator(chain, chain_iterator.out()));

    while (true) {
        boolean_type chain_valid = VANILLAPDF_RV_FALSE;
        RETURN_ERROR_IF_NOT_SUCCESS(XrefChainIterator_IsValid(chain_iterator, &chain_valid));

        if (VANILLAPDF_RV_TRUE != chain_valid) {
            break;
        }

        XrefGuard xref;
        XrefIteratorGuard xref_iterator;

        RETURN_ERROR_IF_NOT_SUCCESS(XrefChainIterator_GetValue(chain_iterator, xref.out()));
        RETURN_ERROR_IF_NOT_SUCCESS(Xref_GetIterator(xref, xref_iterator.out()));

        while (true) {
            boolean_type xref_valid = VANILLAPDF_RV_FALSE;
            RETURN_ERROR_IF_NOT_SUCCESS(XrefIterator_IsValid(xref_iterator, &xref_valid));

            if (VANILLAPDF_RV_TRUE != xref_valid) {
                break;
            }

            XrefEntryGuard entry;
            RETURN_ERROR_IF_NOT_SUCCESS(XrefIterator_GetValue(xref_iterator, entry.out()));
            entries.push_back(std::move(entry));

            RETURN_ERROR_IF_NOT_SUCCESS(XrefIterator_Next(xref_iterator));
        }

        RETURN_ERROR_IF_NOT_SUCCESS(XrefChainIterator_Next(chain_iterator));
    }

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Loads the object of one entry. Free entries have nothing to load.
error_type load_entry(XrefEntryHandle* entry) {
    XrefEntryType entry_type = XrefEntryType_Null;
    error_type type_result = XrefEntry_GetType(entry, &entry_type);
    if (VANILLAPDF_ERROR_SUCCESS != type_result) {
        return type_result;
    }

    if (XrefEntryType_Used == entry_type) {
        XrefUsedEntryGuard used_entry;
        ObjectGuard object;

        error_type convert_result = XrefUsedEntry_FromEntry(entry, used_entry.out());
        if (VANILLAPDF_ERROR_SUCCESS != convert_result) {
            return convert_result;
        }

        return XrefUsedEntry_GetReference(used_entry, object.out());
    }

    if (XrefEntryType_Compressed == entry_type) {
        XrefCompressedEntryGuard compressed_entry;
        ObjectGuard object;

        error_type convert_result = XrefCompressedEntry_FromEntry(entry, compressed_entry.out());
        if (VANILLAPDF_ERROR_SUCCESS != convert_result) {
            return convert_result;
        }

        return XrefCompressedEntry_GetReference(compressed_entry, object.out());
    }

    return VANILLAPDF_ERROR_SUCCESS;
}

// Work of one thread: loads every entry once. Each thread starts at a different
// entry and wraps around, so that the threads load different objects at the same
// moment and collide when one reaches an object that another is still loading.
void load_entries(int thread_index, int thread_count, const std::vector<XrefEntryGuard>& entries, std::atomic<int>& error_count) {
    size_t entry_count = entries.size();
    size_t thread_index_converted = static_cast<size_t>(thread_index);
    size_t thread_count_converted = static_cast<size_t>(thread_count);
    size_t start_index = entry_count * thread_index_converted / thread_count_converted;

    for (size_t offset = 0; offset < entry_count; ++offset) {
        size_t index = (start_index + offset) % entry_count;

        error_type result = load_entry(entries[index]);
        if (VANILLAPDF_ERROR_SUCCESS != result) {
            error_count += 1;
        }
    }
}

// Opens the file and loads all its objects from several threads at the same time
int stress_load_once(const StressLoadOptions& options, std::atomic<int>& error_count) {
    FileGuard file;
    std::vector<XrefEntryGuard> entries;

    RETURN_ERROR_IF_NOT_SUCCESS(File_Open(options.file.c_str(), file.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(file));

    int collect_result = collect_entries(file, entries);
    if (VANILLAPDF_TOOLS_ERROR_SUCCESS != collect_result) {
        return collect_result;
    }

    run_concurrently(options.threads, load_entries, options.threads, std::cref(entries), std::ref(error_count));

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

int process_stress_load(const StressLoadOptions& options) {
    if (options.threads < 1 || options.iterations < 1) {
        printf("The number of threads and iterations has to be at least 1\n");
        return VANILLAPDF_TOOLS_ERROR_INVALID_PARAMETERS;
    }

    std::atomic<int> error_count = 0;

    for (int iteration = 0; iteration < options.iterations; ++iteration) {
        int result = stress_load_once(options, error_count);
        if (VANILLAPDF_TOOLS_ERROR_SUCCESS != result) {
            return result;
        }
    }

    int failed_count = error_count.load();
    printf("Loaded %s from %d thread(s) %d time(s), %d object(s) failed to load\n",
        options.file.c_str(), options.threads, options.iterations, failed_count);

    return (0 == failed_count)
        ? VANILLAPDF_TOOLS_ERROR_SUCCESS
        : VANILLAPDF_TOOLS_ERROR_FAILURE;
}

} // namespace

void register_stress_load(CLI::App& app, int& exit_code) {
    auto options = std::make_shared<StressLoadOptions>();
    auto* command = app.add_subcommand("stress_load", "Load all objects of a PDF from multiple threads at the same time");

    command->add_option("-f,--file", options->file, "PDF file to load")->required();
    command->add_option("-t,--threads", options->threads, "Number of threads that load the file at the same time (default 2)");
    command->add_option("-i,--iterations", options->iterations, "How many times to open and load the file (default 1)");

    command->callback([options, &exit_code]() {
        exit_code = process_stress_load(*options);
    });
}
