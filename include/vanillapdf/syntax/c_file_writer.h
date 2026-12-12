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
    * The write cleans up the file. Each stage has a flag, and all of them are on by default:
    * - \ref FileWriter_SetMergeXrefsFlag
    * - \ref FileWriter_SetRemoveUnreferencedObjectsFlag
    * - \ref FileWriter_SetRemoveDuplicateObjectsFlag
    * - \ref FileWriter_SetRemoveFreedObjectsFlag
    * - \ref FileWriter_SetSquashTableSpaceFlag
    *
    * The stages can change the object numbers of the destination.
    * To keep the object numbers of the source, turn off
    * \ref FileWriter_SetRemoveUnreferencedObjectsFlag,
    * \ref FileWriter_SetRemoveDuplicateObjectsFlag and
    * \ref FileWriter_SetSquashTableSpaceFlag.
    *
    * \returns \ref VANILLAPDF_ERROR_PARAMETER_VALUE when the flags do not fit the source,
    * see \ref FileWriter_SetSquashTableSpaceFlag.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Write(FileWriterHandle* handle, FileHandle* source, FileHandle* destination);

    /**
    * \brief Save file state into new destination and create new section for all modifications done by user
    *
    * This method creates a new section with all modified objects.
    * Whole file content preceeding new section will be preserved.
    *
    * The clean-up flags of \ref FileWriter_Write do not apply.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_WriteIncremental(FileWriterHandle* handle, FileHandle* source, FileHandle* destination);

    /**
    * \brief Get the merge cross-reference sections flag
    * \see \ref FileWriter_SetMergeXrefsFlag
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetMergeXrefsFlag(FileWriterHandle* handle, boolean_type* result);

    /**
    * \brief Merge all cross-reference sections of the source into one
    *
    * A file with incremental updates has a cross-reference section for each update.
    * With this flag on, \ref FileWriter_Write writes one section that holds
    * the last version of each object, and leaves out the earlier versions.
    * With this flag off, it writes each section of the source.
    *
    * On by default.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetMergeXrefsFlag(FileWriterHandle* handle, boolean_type value);

    /**
    * \brief Get the remove unreferenced objects flag
    * \see \ref FileWriter_SetRemoveUnreferencedObjectsFlag
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetRemoveUnreferencedObjectsFlag(FileWriterHandle* handle, boolean_type* result);

    /**
    * \brief Leave out the objects that cannot be reached from the trailer
    *
    * With this flag on, \ref FileWriter_Write leaves out each indirect object
    * that no reference leads to, starting from the trailer dictionary.
    *
    * On by default.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetRemoveUnreferencedObjectsFlag(FileWriterHandle* handle, boolean_type value);

    /**
    * \brief Get the remove duplicate objects flag
    * \see \ref FileWriter_SetRemoveDuplicateObjectsFlag
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetRemoveDuplicateObjectsFlag(FileWriterHandle* handle, boolean_type* result);

    /**
    * \brief Merge the indirect objects that are equal
    *
    * With this flag on, \ref FileWriter_Write keeps one of each set of equal indirect objects,
    * and changes the references to the others so that they point to it.
    * Two streams are equal when their dictionaries are equal and their encoded data is equal byte for byte.
    * For example, a font that each page of a merged document holds a copy of is written once.
    *
    * On by default.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetRemoveDuplicateObjectsFlag(FileWriterHandle* handle, boolean_type value);

    /**
    * \brief Get the remove freed objects flag
    * \see \ref FileWriter_SetRemoveFreedObjectsFlag
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetRemoveFreedObjectsFlag(FileWriterHandle* handle, boolean_type* result);

    /**
    * \brief Leave out the free entries of the cross-reference sections
    *
    * With this flag on, \ref FileWriter_Write leaves out the entries
    * of the objects that are not in use, except for the head of the free list (object 0).
    *
    * On by default.
    * When the source has a cross-reference stream, this flag requires
    * \ref FileWriter_SetSquashTableSpaceFlag, see there.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetRemoveFreedObjectsFlag(FileWriterHandle* handle, boolean_type value);

    /**
    * \brief Get the squash table space flag
    * \see \ref FileWriter_SetSquashTableSpaceFlag
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetSquashTableSpaceFlag(FileWriterHandle* handle, boolean_type* result);

    /**
    * \brief Number the objects without gaps
    *
    * With this flag on, \ref FileWriter_Write gives the objects new numbers from 1 upwards,
    * so that the gaps left by the objects that other stages removed are closed.
    * The references are changed to the new numbers.
    *
    * On by default.
    * When the source has a cross-reference stream, turning this flag off
    * requires \ref FileWriter_SetRemoveFreedObjectsFlag to be off as well.
    * Otherwise \ref FileWriter_Write fails with \ref VANILLAPDF_ERROR_PARAMETER_VALUE.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetSquashTableSpaceFlag(FileWriterHandle* handle, boolean_type value);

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
