#include "precompiled.h"
#include "semantics/objects/document.h"

#include "vanillapdf/semantics/c_document.h"
#include "vanillapdf/utils/c_io_strategy.h"
#include "implementation/c_helper.h"

using namespace vanillapdf;
using namespace vanillapdf::syntax;
using namespace vanillapdf::semantics;

static IOStrategy ConvertIOStrategy(IOStrategyType strategy) {
    switch (strategy) {
        case IOStrategy_Undefined: return IOStrategy::Undefined;
        case IOStrategy_Memory: return IOStrategy::Memory;
        case IOStrategy_MemoryMapped: return IOStrategy::MemoryMapped;
        case IOStrategy_FileStream: return IOStrategy::FileStream;
        default: return IOStrategy::Undefined;
    }
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_Open(string_type filename, DocumentHandle** result)
{
    RETURN_ERROR_PARAM_VALUE_IF_NULL(filename);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        std::string name(filename);
        DocumentPtr doc = Document::Open(name);
        auto ptr = doc.AddRefGet();
        *result = reinterpret_cast<DocumentHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_OpenWithStrategy(string_type filename, IOStrategyType strategy, DocumentHandle** result)
{
    RETURN_ERROR_PARAM_VALUE_IF_NULL(filename);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        std::string name(filename);
        DocumentPtr doc = Document::Open(name, ConvertIOStrategy(strategy));
        auto ptr = doc.AddRefGet();
        *result = reinterpret_cast<DocumentHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_OpenFile(FileHandle* holder_handle, DocumentHandle** result) {
    File* file = reinterpret_cast<File*>(holder_handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(file);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        DocumentPtr doc = Document::OpenFile(file);
        auto ptr = doc.AddRefGet();
        *result = reinterpret_cast<DocumentHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_Create(string_type filename, DocumentHandle** result) {
    RETURN_ERROR_PARAM_VALUE_IF_NULL(filename);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        std::string name(filename);
        DocumentPtr doc = Document::Create(name);
        auto ptr = doc.AddRefGet();
        *result = reinterpret_cast<DocumentHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_CreateWithStrategy(string_type filename, IOStrategyType strategy, DocumentHandle** result) {
    RETURN_ERROR_PARAM_VALUE_IF_NULL(filename);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        std::string name(filename);
        DocumentPtr doc = Document::Create(name, ConvertIOStrategy(strategy));
        auto ptr = doc.AddRefGet();
        *result = reinterpret_cast<DocumentHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_CreateFile(FileHandle* holder, DocumentHandle** result) {

    File* file = reinterpret_cast<File*>(holder);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(file);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        DocumentPtr doc = Document::CreateFile(file);
        auto ptr = doc.AddRefGet();
        *result = reinterpret_cast<DocumentHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_Save(DocumentHandle* handle, string_type filename)
{
    Document* document = reinterpret_cast<Document*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(filename);

    try
    {
        document->Save(filename);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_SaveFile(DocumentHandle* handle, FileHandle* file_handle) {
    Document* document = reinterpret_cast<Document*>(handle);
    File* file = reinterpret_cast<File*>(file_handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(file);

    try {
        document->Save(file);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_SaveIncremental(DocumentHandle* handle, string_type filename)
{
    Document* document = reinterpret_cast<Document*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(filename);

    try
    {
        document->SaveIncremental(filename);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_SaveIncrementalFile(DocumentHandle* handle, FileHandle* file_handle) {
    Document* document = reinterpret_cast<Document*>(handle);
    File* file = reinterpret_cast<File*>(file_handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(file);

    try {
        document->SaveIncremental(file);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_GetCatalog(DocumentHandle* handle, CatalogHandle** result)
{
    Document* document = reinterpret_cast<Document*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputCatalogPtr catalog;
        bool found = document->GetDocumentCatalog(catalog);
        if (!found) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = catalog.AddRefGet();
        *result = reinterpret_cast<CatalogHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_GetDocumentInfo(DocumentHandle* handle, DocumentInfoHandle** result)
{
    Document* document = reinterpret_cast<Document*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputDocumentInfoPtr info;
        bool found = document->GetDocumentInfo(info);
        if (!found) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = info.AddRefGet();
        *result = reinterpret_cast<DocumentInfoHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_SetDocumentInfo(DocumentHandle* handle, DocumentInfoHandle* value)
{
    Document* document = reinterpret_cast<Document*>(handle);
    DocumentInfo* info = reinterpret_cast<DocumentInfo*>(value);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(info);

    try
    {
        document->SetDocumentInfo(info);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_AppendDocument(DocumentHandle* handle, DocumentHandle* source_handle)
{
    Document* document = reinterpret_cast<Document*>(handle);
    Document* source = reinterpret_cast<Document*>(source_handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(source);

    try
    {
        document->AppendDocument(source);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_Sign(DocumentHandle* handle, FileHandle* destination, DocumentSignatureSettingsHandle* settings) {
    Document* document = reinterpret_cast<Document*>(handle);
    File* file = reinterpret_cast<File*>(destination);
    DocumentSignatureSettings* signature_settings = reinterpret_cast<DocumentSignatureSettings*>(settings);

    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(file);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(signature_settings);

    try {
        document->Sign(file, signature_settings);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_SignField(DocumentHandle* handle, FileHandle* destination, string_type qualified_name, size_type size, DocumentSignatureSettingsHandle* settings) {
    Document* document = reinterpret_cast<Document*>(handle);
    File* file = reinterpret_cast<File*>(destination);
    DocumentSignatureSettings* signature_settings = reinterpret_cast<DocumentSignatureSettings*>(settings);

    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(file);
    RETURN_ERROR_PARAM_VALUE_IF_NULL_WITH_SIZE(qualified_name, size);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(signature_settings);

    try {
        document->SignField(file, std::string_view(qualified_name, size), signature_settings);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_AddEncryption(DocumentHandle* handle, DocumentEncryptionSettingsHandle* settings) {

    Document* document = reinterpret_cast<Document*>(handle);
    DocumentEncryptionSettings* encryption_settings = reinterpret_cast<DocumentEncryptionSettings*>(settings);

    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(encryption_settings);

    try {
        document->AddEncryption(encryption_settings);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_RemoveEncryption(DocumentHandle* handle) {

    Document* document = reinterpret_cast<Document*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);

    try {
        document->RemoveEncryption();
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_GetUserAccessPermissions(DocumentHandle* handle, UserAccessPermissionFlags* result) {

    Document* document = reinterpret_cast<Document*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(document);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        auto permissions = document->GetUserAccessPermissions();

        // The values between internal and public enum match exactly allowing to make this conversion
        *result = static_cast<UserAccessPermissionFlags>(permissions);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_ToUnknown(DocumentHandle* handle, IUnknownHandle** result) {
    return SafeObjectConvert<Document, IUnknown, DocumentHandle, IUnknownHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_FromUnknown(IUnknownHandle* handle, DocumentHandle** result) {
    return SafeObjectConvert<IUnknown, Document, IUnknownHandle, DocumentHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION Document_Release(DocumentHandle* handle) {
    return ObjectRelease<Document, DocumentHandle>(handle);
}
