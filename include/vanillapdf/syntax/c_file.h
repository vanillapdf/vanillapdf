#ifndef _C_FILE_H
#define _C_FILE_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"

#include "vanillapdf/utils/c_pdf_version.h"
#include "vanillapdf/utils/c_io_strategy.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_file.h
    * \brief This file contains class definitions for \ref FileHandle
    */

    /**
    * \class FileHandle
    * \extends IUnknownHandle
    * \ingroup group_files
    * \brief Represents low-level file access handle.
    *
    * The file is basically composed of:
    * - __Header__ is basically just a statement about
    *   the PDF version this file is referring to
    * - __Body__ is just a sequence of objects described in cross-reference section
    * - The __trailer__ contains the \ref XrefHandle itself,
    *   with the bytes offset to start of the last cross-reference section.
    *
    * When the file has been incrementally updated,
    * there may be multiple cross-reference sections.
    *
    * For more details please visit [section 7.5 - File Structure](PDF32000_2008.pdf#G6.1877172)
    * and [section 7.5.6 - Incremental Updates](PDF32000_2008.pdf#G6.1639490).
    */

    /**
    * \brief The access that unlocking an encrypted \ref FileHandle grants
    * \ingroup group_files
    * \see \ref FileHandle::File_GetEncryptionAccess
    */
    typedef enum {

        /**
        * \brief The file is not encrypted, or it is not unlocked yet
        */
        EncryptionAccessType_None = 0,

        /**
        * \brief The user access permissions apply
        *
        * The file was unlocked with the user password,
        * or with the key of a recipient whose permissions do not include bit 2.
        * \see \ref FileHandle::File_GetUserAccessPermissions
        */
        EncryptionAccessType_User,

        /**
        * \brief Full access to the document, the user access permissions do not apply
        *
        * The file was unlocked with the owner password,
        * or with the key of a recipient whose permissions include bit 2.
        * See Table 24 - Public-Key security handler user access permissions:
        * bit 2 permits to change the encryption and enables all other permissions.
        */
        EncryptionAccessType_Owner

    } EncryptionAccessType;

    /**
    * \memberof FileHandle
    * @{
    */

    /**
    * \brief Opens a file for reading.
    *
    * The file must exist.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_Open(string_type filename, FileHandle** result);

    /**
    * \brief Opens a file for reading using the specified I/O strategy.
    *
    * The file must exist.
    * \see IOStrategyType
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_OpenWithStrategy(string_type filename, IOStrategyType strategy, FileHandle** result);

    /**
    * \brief Opens an input stream for reading.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_OpenStream(InputOutputStreamHandle* input_stream, string_type name, FileHandle** result);

    /**
    * \brief Creates a file for writing.
    *
    * Truncates the contents if it already exists.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_Create(string_type filename, FileHandle** result);

    /**
    * \brief Creates a file for writing using the specified I/O strategy.
    *
    * Truncates the contents if it already exists.
    * \see IOStrategyType
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_CreateWithStrategy(string_type filename, IOStrategyType strategy, FileHandle** result);

    /**
    * \brief Uses arbitrary stream as a file.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_CreateStream(InputOutputStreamHandle* input_stream, string_type name, FileHandle** result);

    /**
    * \brief Perform basic intialization.
    *
    * Read xref tables, determine if file is encrypted.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_Initialize(FileHandle* handle);

    /**
    * \brief
    * The version of the PDF specification to which the document conforms
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_GetVersion(FileHandle* handle, PDFVersion* result);

    /**
    * \brief
    * Get ASCII representation the name of the current file on the physical filesystem
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_GetFilename(FileHandle* handle, BufferHandle** result);

    /**
    * \brief Determine if file is encrypted.
    *
    * If the file was not initialized returns false.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_IsEncrypted(FileHandle* handle, boolean_type* result);

    /**
    * \brief Determine if the file structure was recovered.
    *
    * The structure could not be read and was recovered by scanning the whole file.
    * Such file cannot be saved as an incremental update.
    *
    * If the file was not initialized returns false.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_IsRecovered(FileHandle* handle, boolean_type* result);

    /**
    * \brief Set encryption password.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_SetEncryptionPassword(FileHandle* handle, string_type password);

    /**
    * \brief Set files encryption key
    *
    * This is most often certificate.
    * \see \ref EncryptionKeyHandle
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_SetEncryptionKey(FileHandle* handle, EncryptionKeyHandle* key);

    /**
    * \brief Determine the access that unlocking the encrypted file granted.
    *
    * The owner password is checked before the user password,
    * so a password that is both returns \ref EncryptionAccessType_Owner.
    * A key of a recipient returns \ref EncryptionAccessType_Owner when the permissions of the recipient include bit 2,
    * otherwise \ref EncryptionAccessType_User.
    *
    * Returns \ref EncryptionAccessType_None for a file that is not encrypted,
    * and for an encrypted file that is not unlocked yet.
    * A file with an empty user password is unlocked automatically
    * when its first encrypted object is read, until then it is not unlocked.
    *
    * A successful \ref File_SetEncryptionPassword or \ref File_SetEncryptionKey only raises the access:
    * unlocking again with the user password after the owner password still returns \ref EncryptionAccessType_Owner,
    * so a check of the user password does not lower the access. A failed attempt keeps the previous access.
    *
    * A document encrypted by \ref DocumentHandle::Document_AddEncryption is unlocked with \ref EncryptionAccessType_Owner.
    * A file written from an unlocked file keeps its access.
    *
    * The function fails with \ref VANILLAPDF_ERROR_FILE_NOT_INITIALIZED before \ref File_Initialize.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_GetEncryptionAccess(FileHandle* handle, EncryptionAccessType* result);

    /**
    * \brief Get the user access permissions of the encrypted file.
    *
    * The permissions are a set of flags that grant actions when \ref File_GetEncryptionAccess
    * returns \ref EncryptionAccessType_User, see [Table 22 - User access permissions](PDF32000_2008.pdf#G6.2052463).
    * A set bit grants the action.
    *
    * - The standard security handler: the P entry of the encryption dictionary as it is stored in the file.
    *   The value does not require the file to be unlocked.
    * - The public-key security handler: the permissions of the recipient whose key unlocked the file,
    *   which are stored in the enveloped data of the recipient.
    *   The value is known after \ref File_SetEncryptionKey.
    *   After keys of several recipients, the permissions belong to the key that granted the highest access.
    *   Bit 2 permits to change the encryption and enables all other permissions,
    *   see Table 24 - Public-Key security handler user access permissions.
    *
    * The permissions are an unsigned 32-bit value. The result keeps its bit pattern,
    * so it is usually negative when read as \ref integer_type.
    * \ref DocumentHandle::Document_GetUserAccessPermissions returns the same permissions
    * as \ref UserAccessPermissionFlags, the type that \ref DocumentEncryptionSettingsHandle uses.
    *
    * The function fails with \ref VANILLAPDF_ERROR_INVALID_OPERATION for a file that is not encrypted,
    * and for a file of the public-key security handler that is not unlocked yet.
    * It fails with \ref VANILLAPDF_ERROR_PARSE_EXCEPTION when the encryption dictionary has no Filter entry,
    * or the standard security handler has no P entry,
    * with \ref VANILLAPDF_ERROR_CONVERSION when the Filter entry is not a name or the P entry is not an integer,
    * and with \ref VANILLAPDF_ERROR_FILE_NOT_INITIALIZED before \ref File_Initialize.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_GetUserAccessPermissions(FileHandle* handle, integer_type* result);

    /**
    * \brief Get chain of xref tables for iteration
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_XrefChain(FileHandle* handle, XrefChainHandle** result);

    /**
    * \brief Find exact object within all xref tables
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_GetIndirectObject(FileHandle* handle, biguint_type obj_number, ushort_type gen_number, ObjectHandle** result);

    /**
    * \brief Find exact object within all xref tables
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_AllocateNewEntry(FileHandle* handle, XrefUsedEntryHandle** result);

    /**
    * \brief Reinterpret current object as \ref IUnknownHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_ToUnknown(FileHandle* handle, IUnknownHandle** result);

    /**
    * \brief Convert \ref IUnknownHandle to \ref FileHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_FromUnknown(IUnknownHandle* handle, FileHandle** result);

    /**
    * \copydoc IUnknown_Release
    * \see \ref IUnknown_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_Release(FileHandle* handle);

    /** @} */

#ifdef __cplusplus
};
#endif

#endif /* _C_FILE_H */
