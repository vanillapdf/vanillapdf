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
    * \brief What unlocked an encrypted \ref FileHandle
    * \ingroup group_files
    * \see \ref FileHandle::File_GetEncryptionAccess
    */
    typedef enum {

        /**
        * \brief The file is not encrypted, or it is not unlocked yet
        */
        EncryptionAccess_None = 0,

        /**
        * \brief Unlocked with the user password
        *
        * The user access permissions of the document apply.
        * \see \ref FileHandle::File_GetUserAccessPermissions
        */
        EncryptionAccess_User,

        /**
        * \brief Unlocked with the owner password
        *
        * The owner has full access to the document, the user access permissions do not apply.
        */
        EncryptionAccess_Owner,

        /**
        * \brief Unlocked with the key of a recipient of the public-key security handler
        *
        * \see \ref FileHandle::File_SetEncryptionKey
        */
        EncryptionAccess_Recipient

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
    * \brief Determine what unlocked the encrypted file.
    *
    * The owner password is checked before the user password,
    * so a password that is both returns \ref EncryptionAccess_Owner.
    *
    * Returns \ref EncryptionAccess_None for a file that is not encrypted,
    * and for an encrypted file that is not unlocked yet.
    * A file with an empty user password is unlocked automatically
    * when its first encrypted object is read, until then it is not unlocked.
    *
    * Each successful \ref File_SetEncryptionPassword or \ref File_SetEncryptionKey replaces the access,
    * so unlocking again with the user password after the owner password returns \ref EncryptionAccess_User.
    * A failed attempt keeps the previous access.
    *
    * A document encrypted by \ref DocumentHandle::Document_AddEncryption is unlocked with \ref EncryptionAccess_Owner.
    * A file written from an unlocked file keeps its access.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION File_GetEncryptionAccess(FileHandle* handle, EncryptionAccessType* result);

    /**
    * \brief Get the user access permissions of the encrypted file.
    *
    * Returns the P entry of the encryption dictionary as it is stored in the file.
    * It is a set of flags that grant actions to a user who unlocked the file with the user password,
    * see [Table 22 - User access permissions](PDF32000_2008.pdf#G6.2052463).
    * A set bit grants the action.
    *
    * The P entry is an unsigned 32-bit value. The result keeps its bit pattern,
    * so it is usually negative when read as \ref integer_type.
    *
    * The value does not require the file to be unlocked.
    * The function fails with \ref VANILLAPDF_ERROR_INVALID_OPERATION for a file that is not encrypted,
    * with \ref VANILLAPDF_ERROR_NOT_SUPPORTED for the public-key security handler,
    * which stores the permissions of each recipient in its encrypted envelope,
    * and with \ref VANILLAPDF_ERROR_PARSE_EXCEPTION when the encryption dictionary has no Filter or P entry.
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
