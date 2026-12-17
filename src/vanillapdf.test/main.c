#include "test.h"

// I have used error code from library calls
// to forward them as exit status from application
// as well. Unfortunately, linux does not
// support exit status greater than 255.

// When a program exits, it can return to the parent process
// a small amount of information about the cause of termination,
// using the exit status. This is a value between 0 and 255 that
// the exiting process passes as an argument to exit.

// Therefore on library failures this application
// only returns VANILLAPDF_TEST_ERROR_FAILURE
// and any additional informations have to be
// extracted from library logging facility

int main(int argc, char *argv[]) {
    int i = 0;
    FileHandle* file = NULL;
    DocumentHandle* document = NULL;
    string_type license_file = NULL;
    string_type password = NULL;
    string_type cert_path = NULL;
    string_type cert_password = NULL;
    string_type merge_file = NULL;
    string_type signing_cert_file = NULL;
    string_type signing_cert_password = NULL;
    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;
    boolean_type is_recovered = VANILLAPDF_RV_FALSE;
    boolean_type quiet_mode = VANILLAPDF_RV_FALSE;
    boolean_type skip_process = VANILLAPDF_RV_FALSE;
    boolean_type skip_save = VANILLAPDF_RV_FALSE;
    boolean_type skip_edit = VANILLAPDF_RV_FALSE;
    boolean_type skip_incremental_save = VANILLAPDF_RV_FALSE;

#if defined(VANILLAPDF_HAVE_CRTDBG)
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
    //_CrtSetBreakAlloc(803506);
#endif /* VANILLAPDF_HAVE_CRTDBG */

    if (argc < 2) {
        return VANILLAPDF_TEST_ERROR_INVALID_PARAMETERS;
    }

    for (i = 2; i < argc; ++i) {

        // password
        if (strcmp(argv[i], "-p") == 0 && (i + 1 < argc)) {
            password = argv[i + 1];
            i++;

        // certificate
        } else if (strcmp(argv[i], "-k") == 0 && (i + 1 < argc)) {
            cert_path = argv[i + 1];
            i++;

        // certificate password
        } else if (strcmp(argv[i], "-kp") == 0 && (i + 1 < argc)) {
            cert_password = argv[i + 1];
            i++;

        // signing certificate
        }else if (strcmp(argv[i], "-sc") == 0 && (i + 1 < argc)) {
            signing_cert_file = argv[i + 1];
            i++;

        // signing certificate password
        } else if (strcmp(argv[i], "-scp") == 0 && (i + 1 < argc)) {
            signing_cert_password = argv[i + 1];
            i++;

        // license
        } else if (strcmp(argv[i], "-l") == 0 && (i + 1 < argc)) {
            license_file = argv[i + 1];
            i++;

        // merge file
        } else if (strcmp(argv[i], "-m") == 0 && (i + 1 < argc)) {
            merge_file = argv[i + 1];
            i++;

        // skip process
        } else if (strcmp(argv[i], "-sp") == 0) {
            skip_process = VANILLAPDF_RV_TRUE;

        // skip save
        } else if (strcmp(argv[i], "-ss") == 0) {
            skip_save = VANILLAPDF_RV_TRUE;

        // skip edit
        } else if (strcmp(argv[i], "-se") == 0) {
            skip_edit = VANILLAPDF_RV_TRUE;

        // skip incremental
        } else if (strcmp(argv[i], "-si") == 0) {
            skip_incremental_save = VANILLAPDF_RV_TRUE;

        // quiet
        } else if (strcmp(argv[i], "-q") == 0) {
            quiet_mode = VANILLAPDF_RV_TRUE;
        } else {
            return VANILLAPDF_TEST_ERROR_INVALID_PARAMETERS;
        }
    }

    if (license_file != NULL) {
        RETURN_ERROR_IF_NOT_SUCCESS(process_license_info(license_file));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(set_quiet_mode(quiet_mode));

    RETURN_ERROR_IF_NOT_SUCCESS(process_library_info());
    RETURN_ERROR_IF_NOT_SUCCESS(process_logging());
    RETURN_ERROR_IF_NOT_SUCCESS(process_constants());

    RETURN_ERROR_IF_NOT_SUCCESS(File_Open(argv[1], &file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_IsEncrypted(file, &is_encrypted));

    if (is_encrypted == VANILLAPDF_RV_TRUE) {
        // No password entered
        if (password == NULL && cert_path == NULL) {
            // Opening the file with default password
        }

        if (password != NULL) {
            EncryptionAccessType access = EncryptionAccessType_None;

            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionPassword(file, password));

            // A password unlocks the file either as the user or as the owner
            RETURN_ERROR_IF_NOT_SUCCESS(File_GetEncryptionAccess(file, &access));
            if (access != EncryptionAccessType_User && access != EncryptionAccessType_Owner) {
                return VANILLAPDF_TEST_ERROR_FAILURE;
            }
        }

        if (cert_path != NULL) {
            PKCS12KeyHandle* pkcs12_key = NULL;
            EncryptionKeyHandle* encryption_key = NULL;
            EncryptionAccessType access = EncryptionAccessType_None;
            integer_type permissions = 0;

            // The public-key security handler stores the permissions in the enveloped data of each recipient,
            // they are known after the file is unlocked
            if (File_GetUserAccessPermissions(file, &permissions) != VANILLAPDF_ERROR_INVALID_OPERATION) {
                return VANILLAPDF_TEST_ERROR_FAILURE;
            }

            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(cert_path, cert_password, &pkcs12_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToEncryptionKey(pkcs12_key, &encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionKey(file, encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(EncryptionKey_Release(encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_Release(pkcs12_key));

            RETURN_ERROR_IF_NOT_SUCCESS(File_GetUserAccessPermissions(file, &permissions));
            RETURN_ERROR_IF_NOT_SUCCESS(File_GetEncryptionAccess(file, &access));
            // ISO 32000 Table 24: bit 2 enables all permissions, which is the access of the owner
            if ((permissions & 0x2) && access != EncryptionAccessType_Owner) {
                return VANILLAPDF_TEST_ERROR_FAILURE;
            }

            if (!(permissions & 0x2) && access != EncryptionAccessType_User) {
                return VANILLAPDF_TEST_ERROR_FAILURE;
            }
        }
    } else {
        // Password for un-encrypted file
        if (password != NULL || cert_path != NULL) {
            return VANILLAPDF_TEST_ERROR_INVALID_PASSWORD;
        }
    }

    if (skip_process != VANILLAPDF_RV_TRUE) {
        RETURN_ERROR_IF_NOT_SUCCESS(process_file(file, 0));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(Document_OpenFile(file, &document));
    RETURN_ERROR_IF_NOT_SUCCESS(process_document(document, 0));

    // Some test documents are broken for save currently
    if (skip_save != VANILLAPDF_RV_TRUE) {
        RETURN_ERROR_IF_NOT_SUCCESS(process_document_save(document, password, cert_path, cert_password, 0));
        RETURN_ERROR_IF_NOT_SUCCESS(process_document_merge(document, merge_file, password, cert_path, cert_password, 0));

        if (signing_cert_file != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(process_document_sign(document, signing_cert_file, signing_cert_password, password, cert_path, cert_password, 0));
        }
    }

    if (skip_edit != VANILLAPDF_RV_TRUE) {
        RETURN_ERROR_IF_NOT_SUCCESS(process_document_edit(document, password, cert_path, cert_password, 0));
    }

    // A recovered file has no cross-reference section an update could refer to
    RETURN_ERROR_IF_NOT_SUCCESS(File_IsRecovered(file, &is_recovered));

    if (skip_incremental_save != VANILLAPDF_RV_TRUE && is_recovered != VANILLAPDF_RV_TRUE) {
        RETURN_ERROR_IF_NOT_SUCCESS(process_document_save_incremental(document, password, cert_path, cert_password, 0));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(Document_Release(document));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(file));

#if defined(VANILLAPDF_HAVE_CRTDBG)
    // The debug heap validates a block only when it is freed. Every block that
    // is still allocated is validated here, so that an overrun of a long lived
    // block fails the test as well.
    int heap_valid = _CrtCheckMemory();
    if (!heap_valid) {
        printf("Function call \"_CrtCheckMemory()\" has detected a heap corruption { %s:%d }\n", __FILE__, __LINE__);
        return VANILLAPDF_TEST_ERROR_HEAP_CORRUPTION;
    }
#endif /* VANILLAPDF_HAVE_CRTDBG */

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}
