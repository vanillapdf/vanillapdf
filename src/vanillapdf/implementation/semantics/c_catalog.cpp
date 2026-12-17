#include "precompiled.h"

#include "semantics/objects/catalog.h"
#include "semantics/objects/name_dictionary.h"
#include "semantics/objects/interactive_forms.h"
#include "semantics/objects/digital_signature.h"

#include "vanillapdf/semantics/c_catalog.h"
#include "implementation/c_helper.h"

using namespace vanillapdf;
using namespace vanillapdf::semantics;

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetPages(CatalogHandle* handle, PageTreeHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputPageTreePtr pages;
        bool found = obj->Pages(pages);
        if (!found) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = pages.AddRefGet();
        *result = reinterpret_cast<PageTreeHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetVersion(CatalogHandle* handle, PDFVersion* result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        Version version;
        auto contains = obj->Version(version);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        switch (version) {
        case Version::PDF10:
            *result = PDFVersion_10; break;
        case Version::PDF11:
            *result = PDFVersion_11; break;
        case Version::PDF12:
            *result = PDFVersion_12; break;
        case Version::PDF13:
            *result = PDFVersion_13; break;
        case Version::PDF14:
            *result = PDFVersion_14; break;
        case Version::PDF15:
            *result = PDFVersion_15; break;
        case Version::PDF16:
            *result = PDFVersion_16; break;
        case Version::PDF17:
            *result = PDFVersion_17; break;
        case Version::PDF20:
            *result = PDFVersion_20; break;
        default:
            return Errors::SetLastError(VANILLAPDF_ERROR_NOT_SUPPORTED, "Unknown PDF version");
        }

        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetExtensions(CatalogHandle* handle, DeveloperExtensionsHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputDeveloperExtensionsPtr extensions;
        auto contains = obj->Extensions(extensions);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = extensions.AddRefGet();
        *result = reinterpret_cast<DeveloperExtensionsHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetPageLabels(CatalogHandle* handle, PageLabelsHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputPageLabelsPtr labels;
        auto contains = obj->PageLabels(labels);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = labels.AddRefGet();
        *result = reinterpret_cast<PageLabelsHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetCertificationSignature(CatalogHandle* handle, DigitalSignatureHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OuputDigitalSignaturePtr signature;
        auto contains = obj->GetCertificationSignature(signature);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = signature.AddRefGet();
        *result = reinterpret_cast<DigitalSignatureHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetPageLayout(CatalogHandle* handle, PageLayout* result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        Catalog::PageLayoutType layout;
        auto contains = obj->PageLayout(layout);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        switch (layout) {
        case semantics::Catalog::PageLayoutType::SinglePage:
            *result = PageLayout_SinglePage; break;
        case semantics::Catalog::PageLayoutType::OneColumn:
            *result = PageLayout_OneColumn; break;
        case semantics::Catalog::PageLayoutType::TwoColumnLeft:
            *result = PageLayout_TwoColumnLeft; break;
        case semantics::Catalog::PageLayoutType::TwoColumnRight:
            *result = PageLayout_TwoColumnRight; break;
        case semantics::Catalog::PageLayoutType::TwoPageLeft:
            *result = PageLayout_TwoPageLeft; break;
        case semantics::Catalog::PageLayoutType::TwoPageRight:
            *result = PageLayout_TwoPageRight; break;
        default:
            return Errors::SetLastError(VANILLAPDF_ERROR_NOT_SUPPORTED, "Unknown page layout");
        }

        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetViewerPreferences(CatalogHandle* handle, ViewerPreferencesHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputViewerPreferencesPtr direct;
        auto contains = obj->ViewerPreferences(direct);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<ViewerPreferencesHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetOutlines(CatalogHandle* handle, OutlineHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlinePtr direct;
        auto contains = obj->Outlines(direct);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetDestinations(CatalogHandle* handle, NamedDestinationsHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputNamedDestinationsPtr direct;
        auto contains = obj->Destinations(direct);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<NamedDestinationsHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetNames(CatalogHandle* handle, NameDictionaryHandle** result)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputNameDictionaryPtr names;
        auto contains = obj->Names(names);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = names.AddRefGet();
        *result = reinterpret_cast<NameDictionaryHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_SetNames(CatalogHandle* handle, NameDictionaryHandle* names)
{
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    NameDictionary* names_obj = reinterpret_cast<NameDictionary*>(names);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(names_obj);

    try
    {
        obj->SetNames(names_obj);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_SetAcroForm(CatalogHandle* handle, InteractiveFormHandle* value) {
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    InteractiveForm* form = reinterpret_cast<InteractiveForm*>(value);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(form);

    try {
        obj->SetAcroForm(form);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetAcroForm(CatalogHandle* handle, InteractiveFormHandle** result) {
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        OuputInteractiveFormPtr direct;
        auto contains = obj->AcroForm(direct);
        if (!contains) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<InteractiveFormHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_GetOpenAction(CatalogHandle* handle, ObjectHandle** result) {
    Catalog* obj = reinterpret_cast<Catalog*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        syntax::ObjectPtr open_action;
        bool found = obj->GetOpenAction(open_action);
        if (!found) {
            return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        }

        auto ptr = open_action.AddRefGet();
        *result = reinterpret_cast<ObjectHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_ToUnknown(CatalogHandle* handle, IUnknownHandle** result) {
    return SafeObjectConvert<Catalog, IUnknown, CatalogHandle, IUnknownHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_FromUnknown(IUnknownHandle* handle, CatalogHandle** result) {
    return SafeObjectConvert<IUnknown, Catalog, IUnknownHandle, CatalogHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION Catalog_Release(CatalogHandle* handle) {
    return ObjectRelease<Catalog, CatalogHandle>(handle);
}
