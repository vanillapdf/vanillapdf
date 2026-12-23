#ifndef _C_FILE_WRITER_H
#define _C_FILE_WRITER_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_file_writer.h
    * \brief This file contains class definitions for \ref FileWriterHandle
    */

    /**
    * \class FileWriterHandle
    * \extends IUnknownHandle
    * \ingroup group_files
    * \brief Implements serialization of Files to destination stream
    */

    /**
    * \memberof FileWriterHandle
    * @{
    */

    /**
    * \brief Create new FileWriter instance
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Create(FileWriterHandle** result);

    /**
    * \brief Save file state into new destination
    *
    * Destination file will be overwritten if it exists.
    *
    * The write cleans up the file:
    * - The cross-reference sections of the incremental updates are merged into one,
    *   which holds the last version of each object.
    * - The objects that cannot be reached from the trailer are left out.
    * - Equal indirect objects are written once, and the references to the others point to it.
    * - The free entries are left out.
    * - The objects are numbered from 1 upwards without gaps.
    *
    * The object numbers of the destination can differ from the source.
    * To keep the source as it is, use \ref FileWriter_WriteIncremental.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Write(FileWriterHandle* handle, FileHandle* source, FileHandle* destination);

    /**
    * \brief Save file state into new destination and create new section for all modifications done by user
    *
    * The destination gets the original bytes of the source unchanged,
    * followed by an incremental update (7.5.6): the changed and the new objects
    * and a new cross-reference section. When nothing changed, the destination
    * gets only the original bytes.
    *
    * Unlike \ref FileWriter_Write, it does not merge the sections, leave out objects or number the objects again.
    *
    * - Only the current revision of an object is written. A change of an older
    *   revision, loaded from an older cross-reference section, is not written,
    *   and a warning is logged.
    * - A new object gets an object number that no section of the source lists,
    *   numbers of freed objects are not reused.
    * - An encrypted source is updated with the same encryption.
    *
    * \returns \ref VANILLAPDF_ERROR_NOT_SUPPORTED when the source was recovered
    * (\ref File_IsRecovered), because it has no cross-reference section the
    * update could refer to, or when the encryption of the source was added,
    * removed or changed, because the original bytes keep the old encryption.
    *
    * \returns \ref VANILLAPDF_ERROR_INVALID_OPERATION when the source is a new
    * file that was not written yet: it has no original bytes to update. Write
    * it with \ref FileWriter_Write first, and open the written file.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_WriteIncremental(FileWriterHandle* handle, FileHandle* source, FileHandle* destination);

    /**
    * \brief Subscribe a new observer to the file writer events
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Subscribe(FileWriterHandle* handle, FileWriterObserverHandle* observer);

    /**
    * \brief Unsubscribe existing observer from the file writer events
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Unsubscribe(FileWriterHandle* handle, FileWriterObserverHandle* observer);

    /**
    * \brief Reinterpret current object as \ref IUnknownHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_ToUnknown(FileWriterHandle* handle, IUnknownHandle** result);

    /**
    * \brief Convert \ref IUnknownHandle to \ref FileWriterHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_FromUnknown(IUnknownHandle* handle, FileWriterHandle** result);

    /**
    * \copydoc IUnknown_Release
    * \see \ref IUnknown_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Release(FileWriterHandle* handle);

    /** @} */

#ifdef __cplusplus
};
#endif

#endif /* _C_FILE_WRITER_H */
