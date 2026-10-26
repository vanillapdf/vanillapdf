#include "tools.h"

namespace {

struct IncrementalOptions {
    std::string source_file;
    std::string destination_file;
    std::string password;
    std::string license_file;
};

int process_incremental(const IncrementalOptions& options) {
    FileGuard source_file;
    DocumentGuard source_document;
    DocumentInfoGuard document_info;
    DateGuard modification_date;

    // Incremental update is a licensed feature, the license file is optional
    // for builds without licensing.
    if (!options.license_file.empty()) {
        RETURN_ERROR_IF_NOT_SUCCESS(LicenseInfo_SetLicenseFile(options.license_file.c_str()));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(File_Open(options.source_file.c_str(), source_file.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(Document_OpenFile(source_file, source_document.out()));

    if (!options.password.empty()) {
        RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionPassword(source_file, options.password.c_str()));
    }

    // The update needs a change to carry. Updating the modification date is
    // what an editor does on every save, and a document without information
    // dictionary gets a new object in the update.
    error_type info_result = Document_GetDocumentInfo(source_document, document_info.out());
    if (info_result == VANILLAPDF_ERROR_OBJECT_MISSING) {
        RETURN_ERROR_IF_NOT_SUCCESS(DocumentInfo_CreateFromDocument(source_document, document_info.out()));
        RETURN_ERROR_IF_NOT_SUCCESS(Document_SetDocumentInfo(source_document, document_info));
    } else {
        RETURN_ERROR_IF_NOT_SUCCESS(info_result);
    }

    RETURN_ERROR_IF_NOT_SUCCESS(Date_CreateCurrent(modification_date.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(DocumentInfo_SetModificationDate(document_info, modification_date));

    RETURN_ERROR_IF_NOT_SUCCESS(Document_SaveIncremental(source_document, options.destination_file.c_str()));

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

} // namespace

void register_incremental(CLI::App& app, int& exit_code) {
    auto options = std::make_shared<IncrementalOptions>();
    auto* command = app.add_subcommand("incremental", "Update the modification date and save as an incremental update");

    command->add_option("-s,--source", options->source_file, "Source file")->required();
    command->add_option("-d,--destination", options->destination_file, "Destination file")->required();
    command->add_option("-p,--password", options->password, "Encryption password");
    command->add_option("-l,--license", options->license_file, "License file");

    command->callback([options, &exit_code]() {
        exit_code = process_incremental(*options);
    });
}
