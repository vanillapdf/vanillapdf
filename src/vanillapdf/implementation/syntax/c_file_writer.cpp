#include "precompiled.h"

#include "syntax/files/file_writer.h"

#include "vanillapdf/syntax/c_file_writer.h"
#include "implementation/c_helper.h"

using namespace vanillapdf;
using namespace vanillapdf::syntax;

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Create(FileWriterHandle** result) {
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        FileWriterPtr writer;
        auto ptr = writer.AddRefGet();
        *result = reinterpret_cast<FileWriterHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Write(FileWriterHandle* handle, FileHandle* source, FileHandle* destination) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    File* source_file = reinterpret_cast<File*>(source);
    File* destination_file = reinterpret_cast<File*>(destination);

    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(source_file);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(destination_file);

    try {
        writer->Write(source_file, destination_file);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_WriteIncremental(FileWriterHandle* handle, FileHandle* source, FileHandle* destination) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    File* source_file = reinterpret_cast<File*>(source);
    File* destination_file = reinterpret_cast<File*>(destination);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(source_file);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(destination_file);

    try {
        writer->WriteIncremental(source_file, destination_file);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetMergeXrefsFlag(FileWriterHandle* handle, boolean_type* result) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        *result = writer->GetMergeXrefsFlag() ? VANILLAPDF_RV_TRUE : VANILLAPDF_RV_FALSE;
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetMergeXrefsFlag(FileWriterHandle* handle, boolean_type value) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);

    try {
        writer->SetMergeXrefsFlag(value == VANILLAPDF_RV_TRUE);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetRemoveUnreferencedObjectsFlag(FileWriterHandle* handle, boolean_type* result) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        *result = writer->GetRemoveUnreferencedObjectsFlag() ? VANILLAPDF_RV_TRUE : VANILLAPDF_RV_FALSE;
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetRemoveUnreferencedObjectsFlag(FileWriterHandle* handle, boolean_type value) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);

    try {
        writer->SetRemoveUnreferencedObjectsFlag(value == VANILLAPDF_RV_TRUE);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetRemoveDuplicateObjectsFlag(FileWriterHandle* handle, boolean_type* result) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        *result = writer->GetRemoveDuplicateIndirectObjectsFlag() ? VANILLAPDF_RV_TRUE : VANILLAPDF_RV_FALSE;
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetRemoveDuplicateObjectsFlag(FileWriterHandle* handle, boolean_type value) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);

    try {
        writer->SetRemoveDuplicateIndirectObjectsFlag(value == VANILLAPDF_RV_TRUE);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetRemoveFreedObjectsFlag(FileWriterHandle* handle, boolean_type* result) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        *result = writer->GetRemoveFreedObjectsFlag() ? VANILLAPDF_RV_TRUE : VANILLAPDF_RV_FALSE;
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetRemoveFreedObjectsFlag(FileWriterHandle* handle, boolean_type value) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);

    try {
        writer->SetRemoveFreedObjectsFlag(value == VANILLAPDF_RV_TRUE);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_GetSquashTableSpaceFlag(FileWriterHandle* handle, boolean_type* result) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        *result = writer->GetSquashTableSpaceFlag() ? VANILLAPDF_RV_TRUE : VANILLAPDF_RV_FALSE;
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_SetSquashTableSpaceFlag(FileWriterHandle* handle, boolean_type value) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);

    try {
        writer->SetSquashTableSpaceFlag(value == VANILLAPDF_RV_TRUE);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Subscribe(FileWriterHandle* handle, FileWriterObserverHandle* observer_handle) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    IFileWriterObserver* observer = reinterpret_cast<IFileWriterObserver*>(observer_handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(observer);

    try {
        writer->Subscribe(observer);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Unsubscribe(FileWriterHandle* handle, FileWriterObserverHandle* observer_handle) {
    FileWriter* writer = reinterpret_cast<FileWriter*>(handle);
    IFileWriterObserver* observer = reinterpret_cast<IFileWriterObserver*>(observer_handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(writer);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(observer);

    try {
        writer->Unsubscribe(observer);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_ToUnknown(FileWriterHandle* handle, IUnknownHandle** result) {
    return SafeObjectConvert<FileWriter, IUnknown, FileWriterHandle, IUnknownHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_FromUnknown(IUnknownHandle* handle, FileWriterHandle** result) {
    return SafeObjectConvert<IUnknown, FileWriter, IUnknownHandle, FileWriterHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION FileWriter_Release(FileWriterHandle* handle) {
    return ObjectRelease<FileWriter, FileWriterHandle>(handle);
}
