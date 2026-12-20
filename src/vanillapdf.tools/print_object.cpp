#include "tools.h"

#include <map>
#include <set>

namespace {

struct PrintObjectOptions {
    std::string file;
    std::vector<biguint_type> object_numbers;
    bool all_objects = false;
};

error_type po_print_object(FileHandle* file, biguint_type object_number, ushort_type generation_number) {
    ObjectGuard object;
    BufferGuard object_text;

    string_type object_text_data = nullptr;
    size_type object_text_size = 0;

    RETURN_ERROR_IF_NOT_SUCCESS(File_GetIndirectObject(file, object_number, generation_number, object.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(Object_ToPdf(object, object_text.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(Buffer_GetData(object_text, &object_text_data, &object_text_size));

    int object_text_size_converted = static_cast<int>(object_text_size);

    printf("Object %llu %u:\n%.*s\n", (unsigned long long) object_number, (unsigned) generation_number, object_text_size_converted, object_text_data);

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

// Collects the objects in use, with the generation of their newest entry.
// The sections of the chain are ordered newest first.
error_type po_collect_objects(FileHandle* file, std::map<biguint_type, ushort_type>& objects) {
    std::set<biguint_type> seen_object_numbers;

    XrefChainGuard chain;
    XrefChainIteratorGuard chain_iterator;
    boolean_type chain_valid = VANILLAPDF_RV_FALSE;

    RETURN_ERROR_IF_NOT_SUCCESS(File_XrefChain(file, chain.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(XrefChain_GetIterator(chain, chain_iterator.out()));

    while (VANILLAPDF_ERROR_SUCCESS == XrefChainIterator_IsValid(chain_iterator, &chain_valid)
        && VANILLAPDF_RV_TRUE == chain_valid) {

        XrefGuard xref;
        XrefIteratorGuard xref_iterator;
        boolean_type xref_valid = VANILLAPDF_RV_FALSE;

        RETURN_ERROR_IF_NOT_SUCCESS(XrefChainIterator_GetValue(chain_iterator, xref.out()));
        RETURN_ERROR_IF_NOT_SUCCESS(Xref_GetIterator(xref, xref_iterator.out()));

        while (VANILLAPDF_ERROR_SUCCESS == XrefIterator_IsValid(xref_iterator, &xref_valid)
            && VANILLAPDF_RV_TRUE == xref_valid) {

            XrefEntryGuard entry;
            XrefEntryType type = XrefEntryType_Null;
            biguint_type object_number = 0;
            ushort_type generation_number = 0;

            RETURN_ERROR_IF_NOT_SUCCESS(XrefIterator_GetValue(xref_iterator, entry.out()));
            RETURN_ERROR_IF_NOT_SUCCESS(XrefEntry_GetType(entry, &type));
            RETURN_ERROR_IF_NOT_SUCCESS(XrefEntry_GetObjectNumber(entry, &object_number));
            RETURN_ERROR_IF_NOT_SUCCESS(XrefEntry_GetGenerationNumber(entry, &generation_number));

            // Only the newest entry of the number counts, a free entry hides the older ones
            bool is_newest = seen_object_numbers.insert(object_number).second;
            bool is_in_use = (type == XrefEntryType_Used || type == XrefEntryType_Compressed);
            if (is_newest && is_in_use) {
                objects[object_number] = generation_number;
            }

            RETURN_ERROR_IF_NOT_SUCCESS(XrefIterator_Next(xref_iterator));
        }

        RETURN_ERROR_IF_NOT_SUCCESS(XrefChainIterator_Next(chain_iterator));
    }

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

int process_print_object(const PrintObjectOptions& options) {
    FileGuard file;

    RETURN_ERROR_IF_NOT_SUCCESS(File_Open(options.file.c_str(), file.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(file));

    if (options.all_objects) {
        std::map<biguint_type, ushort_type> objects;
        RETURN_ERROR_IF_NOT_SUCCESS(po_collect_objects(file, objects));

        for (auto& object : objects) {
            RETURN_ERROR_IF_NOT_SUCCESS(po_print_object(file, object.first, object.second));
        }

        return VANILLAPDF_TOOLS_ERROR_SUCCESS;
    }

    // The objects are read in the given order, from the same opened file.
    // A read can load an object stream, which changes what the next read returns.
    for (auto object_number : options.object_numbers) {
        RETURN_ERROR_IF_NOT_SUCCESS(po_print_object(file, object_number, 0));
    }

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

} // namespace

void register_print_object(CLI::App& app, int& exit_code) {
    auto options = std::make_shared<PrintObjectOptions>();
    auto* command = app.add_subcommand("print_object", "Print indirect objects in the given order");

    command->add_option("-f,--file", options->file, "PDF file to read")->required();
    auto* objects_option = command->add_option("-o,--object", options->object_numbers, "Object numbers with generation 0, read in the given order");
    auto* all_option = command->add_flag("-a,--all", options->all_objects, "Print all objects in use, by object number");

    objects_option->excludes(all_option);

    command->callback([options, &exit_code]() {
        if (options->object_numbers.empty() && !options->all_objects) {
            printf("Either --object or --all is required\n");
            exit_code = VANILLAPDF_TOOLS_ERROR_INVALID_PARAMETERS;
            return;
        }

        exit_code = process_print_object(*options);
    });
}
