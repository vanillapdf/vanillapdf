#ifndef _C_DOCUMENT_H
#define _C_DOCUMENT_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"

#include "vanillapdf/utils/c_io_strategy.h"
#include "vanillapdf/semantics/c_document_encryption_settings.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_document.h
    * \brief This file contains class definitions for \ref DocumentHandle
    */

    /**
    * \class DocumentHandle
    * \extends IUnknownHandle
    * \ingroup group_documents
    * \brief Represents high-level file access handle
    */

    /**
    * \memberof DocumentHandle
    * @{
    */

    /**
    * \brief Opens a new document
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_Open(string_type filename, DocumentHandle** result);

    /**
    * \brief Opens a new document using the specified I/O strategy
    * \see IOStrategyType
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_OpenWithStrategy(string_type filename, IOStrategyType strategy, DocumentHandle** result);

    /**
    * \brief Opens a document using already existing file handle
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_OpenFile(FileHandle* holder, DocumentHandle** result);

    /**
    * \brief Creates a new document
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_Create(string_type filename, DocumentHandle** result);

    /**
    * \brief Creates a new document using the specified I/O strategy
    * \see IOStrategyType
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_CreateWithStrategy(string_type filename, IOStrategyType strategy, DocumentHandle** result);

    /**
    * \brief Creates a new document
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_CreateFile(FileHandle* holder, DocumentHandle** result);

    /**
    * \copydoc FileWriterHandle::FileWriter_Write
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_Save(DocumentHandle* handle, string_type filename);

    /**
    * \copydoc FileWriterHandle::FileWriter_Write
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_SaveFile(DocumentHandle* handle, FileHandle* file_handle);

    /**
    * \copydoc FileWriterHandle::FileWriter_WriteIncremental
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_SaveIncremental(DocumentHandle* handle, string_type filename);

    /**
    * \copydoc FileWriterHandle::FileWriter_WriteIncremental
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_SaveIncrementalFile(DocumentHandle* handle, FileHandle* file_handle);

    /**
    * \brief Get document's catalog property
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_GetCatalog(DocumentHandle* handle, CatalogHandle** result);

    /**
    * \brief Get detailed document metadata
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_GetDocumentInfo(DocumentHandle* handle, DocumentInfoHandle** result);

    /**
    * \brief
    * Attach a document information dictionary to the document.
    *
    * The trailer stores an indirect reference, so the dictionary has to be
    * registered within the document - use
    * \ref DocumentInfo_CreateFromDocument to obtain one.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_SetDocumentInfo(DocumentHandle* handle, DocumentInfoHandle* value);

    /**
    * \brief Append another document's contents at the end of the file.
    *
    * This appends all \p source document's pages beyond \p handle document's pages.
    *
    * After pages are merged, all indirect referenced are resolved so they point to correct objects.
    *
    * The last step fixes link annotations, which can be referenced by page number.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_AppendDocument(DocumentHandle* handle, DocumentHandle* source);

    /**
    * \brief Digitally signs the document using specified settings
    *
    * Creates an invisible signature field of its own on the first page.
    *
    * A document opened from a file is signed as an incremental update: the
    * destination holds the original bytes unchanged, followed by the
    * signature, so the signatures the document already carries stay valid.
    * A new document, a file whose structure was recovered, or a document
    * whose encryption was changed has no revision an update could be
    * appended to, and is written whole.
    *
    * \returns \ref VANILLAPDF_ERROR_NOT_SUPPORTED when the document is written
    * whole and already carries a signature, which would invalidate it, or
    * when the document is certified with a signature that permits no changes
    * (\ref DigitalSignatureHandle::DigitalSignature_GetCertificationLevel "DigitalSignature_GetCertificationLevel").
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_Sign(DocumentHandle* handle, FileHandle* destination, DocumentSignatureSettingsHandle* settings);

    /**
    * \brief
    * Digitally signs the document into a signature field that already exists
    * within it.
    *
    * \ref Document_Sign creates an invisible field of its own. This signs into
    * one the caller has built and attached, which is how a signature gets a
    * visible appearance - the field carries the widget annotation, its
    * rectangle and its appearance stream.
    *
    * The field is addressed by its fully qualified name rather than by handle,
    * in the same form \ref FieldTree_FindField takes - the partial field names
    * (/T entries) joined with '.', UTF-8 encoded, with an explicit size
    * because a partial name may legitimately contain U+0000. Resolving it
    * through the document's own field hierarchy is what establishes that the
    * field belongs to this document and is reachable from the interactive
    * form. A name shared by several fields resolves to the first in document
    * order, as with \ref FieldTree_FindField. A null pointer with size 0 is
    * the empty name.
    *
    * The document is written the same way as by \ref Document_Sign: as an
    * incremental update when it was opened from a file, so the signatures
    * of other fields stay valid.
    *
    * \returns \ref VANILLAPDF_ERROR_OBJECT_MISSING when the document has no
    * interactive form, no field hierarchy, or no field of that name.
    * \returns \ref VANILLAPDF_ERROR_PARAMETER_VALUE when the field is not a
    * signature field, or it is signed already.
    * \returns \ref VANILLAPDF_ERROR_NOT_SUPPORTED when the document is written
    * whole and already carries a signature, which would invalidate it, or
    * when the document is certified with a signature that permits no changes.
    *
    * A failed attempt leaves the unfinished signature in the field, so the
    * field is refused as signed already afterwards. To retry - with a
    * larger reserved signature size, for example - open the source again.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_SignField(DocumentHandle* handle, FileHandle* destination, string_type qualified_name, size_type size, DocumentSignatureSettingsHandle* settings);

    /**
    * \brief Encrypt the document using the specified settings
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_AddEncryption(DocumentHandle* handle, DocumentEncryptionSettingsHandle* settings);

    /**
    * \brief Remove any existing encryption from the document.
    * 
    * The document MUST be unlocked either with password or encryption key.
    * \see \ref FileHandle::File_SetEncryptionPassword
    * \see \ref FileHandle::File_SetEncryptionKey
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_RemoveEncryption(DocumentHandle* handle);

    /**
    * \brief Get the user access permissions of the encrypted document.
    *
    * The same permissions as \ref FileHandle::File_GetUserAccessPermissions,
    * as the flags that \ref DocumentEncryptionSettingsHandle::DocumentEncryptionSettings_SetUserAccessPermissions takes.
    * So the permissions can be read and passed to \ref Document_AddEncryption again.
    * Each flag that is set grants its action.
    * The reserved bits, and the bits that \ref UserAccessPermissionFlags does not define, are left out.
    * This includes bit 2 of a recipient of the public-key security handler,
    * which \ref FileHandle::File_GetEncryptionAccess reports as \ref EncryptionAccessType_Owner.
    *
    * The function fails with the same error codes as \ref FileHandle::File_GetUserAccessPermissions.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_GetUserAccessPermissions(DocumentHandle* handle, UserAccessPermissionFlags* result);

    /**
    * \brief Reinterpret current object as \ref IUnknownHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_ToUnknown(DocumentHandle* handle, IUnknownHandle** result);

    /**
    * \brief Convert \ref IUnknownHandle to \ref DocumentHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_FromUnknown(IUnknownHandle* handle, DocumentHandle** result);

    /**
    * \copydoc IUnknown_Release
    * \see \ref IUnknown_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION Document_Release(DocumentHandle* handle);

    /** @} */

#ifdef __cplusplus
};
#endif

#endif /* _C_DOCUMENT_H */
