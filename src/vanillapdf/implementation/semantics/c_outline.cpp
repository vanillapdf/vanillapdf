#include "precompiled.h"

#include "semantics/objects/outline.h"
#include "semantics/objects/actions.h"
#include "semantics/objects/destinations.h"

#include "vanillapdf/semantics/c_outline.h"
#include "implementation/c_helper.h"

using namespace vanillapdf;
using namespace vanillapdf::semantics;

VANILLAPDF_API error_type CALLING_CONVENTION OutlineBase_GetOutlineType(OutlineBaseHandle* handle, OutlineType* result)
{
    OutlineBase* obj = reinterpret_cast<OutlineBase*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL_TRIVIAL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL_TRIVIAL(result);

    switch (obj->GetOutlineType()) {
    case OutlineBase::Type::Outline:
        *result = OutlineType_Outline; break;
    case OutlineBase::Type::Item:
        *result = OutlineType_Item; break;
    default:
        return VANILLAPDF_ERROR_GENERAL;
    }

    return VANILLAPDF_ERROR_SUCCESS;
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineBase_ToUnknown(OutlineBaseHandle* handle, IUnknownHandle** result) {
    return SafeObjectConvert<OutlineBase, IUnknown, OutlineBaseHandle, IUnknownHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineBase_FromUnknown(IUnknownHandle* handle, OutlineBaseHandle** result) {
    return SafeObjectConvert<IUnknown, OutlineBase, IUnknownHandle, OutlineBaseHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineBase_Release(OutlineBaseHandle* handle) {
    return ObjectRelease<OutlineBase, OutlineBaseHandle>(handle);
}

VANILLAPDF_API error_type CALLING_CONVENTION Outline_GetFirst(OutlineHandle* handle, OutlineItemHandle** result)
{
    Outline* obj = reinterpret_cast<Outline*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemPtr direct;
        auto contains = obj->First(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Outline_GetLast(OutlineHandle* handle, OutlineItemHandle** result)
{
    Outline* obj = reinterpret_cast<Outline*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemPtr direct;
        auto contains = obj->Last(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Outline_GetCount(OutlineHandle* handle, IntegerObjectHandle** result)
{
    Outline* obj = reinterpret_cast<Outline*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        syntax::IntegerObjectPtr direct;
        auto contains = obj->Count(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<IntegerObjectHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION Outline_ToOutlineBase(OutlineHandle* handle, OutlineBaseHandle** result) {
    return SafeObjectConvert<Outline, OutlineBase, OutlineHandle, OutlineBaseHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION Outline_FromOutlineBase(OutlineBaseHandle* handle, OutlineHandle** result) {
    return SafeObjectConvert<OutlineBase, Outline, OutlineBaseHandle, OutlineHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION Outline_Release(OutlineHandle* handle) {
    return ObjectRelease<Outline, OutlineHandle>(handle);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetTitle(OutlineItemHandle* handle, StringObjectHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        auto value = obj->Title();
        auto ptr = value.AddRefGet();
        *result = reinterpret_cast<StringObjectHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetParent(OutlineItemHandle* handle, OutlineBaseHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        auto value = obj->Parent();
        auto ptr = value.AddRefGet();
        *result = reinterpret_cast<OutlineBaseHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetPrev(OutlineItemHandle* handle, OutlineItemHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemPtr direct;
        auto contains = obj->Prev(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetNext(OutlineItemHandle* handle, OutlineItemHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemPtr direct;
        auto contains = obj->Next(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetFirst(OutlineItemHandle* handle, OutlineItemHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemPtr direct;
        auto contains = obj->First(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetLast(OutlineItemHandle* handle, OutlineItemHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemPtr direct;
        auto contains = obj->Last(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetCount(OutlineItemHandle* handle, IntegerObjectHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        syntax::IntegerObjectPtr direct;
        auto contains = obj->Count(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<IntegerObjectHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetDestination(OutlineItemHandle* handle, DestinationHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputDestinationPtr direct;
        auto contains = obj->Destination(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<DestinationHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetAction(OutlineItemHandle* handle, ActionHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputActionPtr action;
        auto contains = obj->Action(action);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = action.AddRefGet();
        *result = reinterpret_cast<ActionHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetColor(OutlineItemHandle* handle, OutlineItemColorHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemColorPtr direct;
        auto contains = obj->Color(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemColorHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_GetFlags(OutlineItemHandle* handle, OutlineItemFlagsHandle** result)
{
    OutlineItem* obj = reinterpret_cast<OutlineItem*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        OutputOutlineItemFlagsPtr direct;
        auto contains = obj->Flags(direct);
        if (!contains) return Errors::SetLastError(VANILLAPDF_ERROR_OBJECT_MISSING, "Object is missing");
        auto ptr = direct.AddRefGet();
        *result = reinterpret_cast<OutlineItemFlagsHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_ToOutlineBase(OutlineItemHandle* handle, OutlineBaseHandle** result) {
    return SafeObjectConvert<OutlineItem, OutlineBase, OutlineItemHandle, OutlineBaseHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_FromOutlineBase(OutlineBaseHandle* handle, OutlineItemHandle** result) {
    return SafeObjectConvert<OutlineBase, OutlineItem, OutlineBaseHandle, OutlineItemHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItem_Release(OutlineItemHandle* handle) {
    return ObjectRelease<OutlineItem, OutlineItemHandle>(handle);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_GetRed(OutlineItemColorHandle* handle, IntegerObjectHandle** result)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        // The component is a real number, a fractional value fails the conversion
        auto value = obj->GetRed();
        auto value_converted = ValueConvertUtils::SafeConvert<types::big_int>(value);
        auto integer = make_deferred<syntax::IntegerObject>(value_converted);
        auto ptr = integer.AddRefGet();
        *result = reinterpret_cast<IntegerObjectHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_GetGreen(OutlineItemColorHandle* handle, IntegerObjectHandle** result)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        // The component is a real number, a fractional value fails the conversion
        auto value = obj->GetGreen();
        auto value_converted = ValueConvertUtils::SafeConvert<types::big_int>(value);
        auto integer = make_deferred<syntax::IntegerObject>(value_converted);
        auto ptr = integer.AddRefGet();
        *result = reinterpret_cast<IntegerObjectHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_GetBlue(OutlineItemColorHandle* handle, IntegerObjectHandle** result)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        // The component is a real number, a fractional value fails the conversion
        auto value = obj->GetBlue();
        auto value_converted = ValueConvertUtils::SafeConvert<types::big_int>(value);
        auto integer = make_deferred<syntax::IntegerObject>(value_converted);
        auto ptr = integer.AddRefGet();
        *result = reinterpret_cast<IntegerObjectHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_GetRedValue(OutlineItemColorHandle* handle, real_type* result)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        *result = obj->GetRed();
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_GetGreenValue(OutlineItemColorHandle* handle, real_type* result)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        *result = obj->GetGreen();
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_GetBlueValue(OutlineItemColorHandle* handle, real_type* result)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try
    {
        *result = obj->GetBlue();
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_SetRedValue(OutlineItemColorHandle* handle, real_type value)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);

    try
    {
        obj->SetRed(value);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_SetGreenValue(OutlineItemColorHandle* handle, real_type value)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);

    try
    {
        obj->SetGreen(value);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_SetBlueValue(OutlineItemColorHandle* handle, real_type value)
{
    OutlineItemColor* obj = reinterpret_cast<OutlineItemColor*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);

    try
    {
        obj->SetBlue(value);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_ToUnknown(OutlineItemColorHandle* handle, IUnknownHandle** result) {
    return SafeObjectConvert<OutlineItemColor, IUnknown, OutlineItemColorHandle, IUnknownHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_FromUnknown(IUnknownHandle* handle, OutlineItemColorHandle** result) {
    return SafeObjectConvert<IUnknown, OutlineItemColor, IUnknownHandle, OutlineItemColorHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemColor_Release(OutlineItemColorHandle* handle)
{
    return ObjectRelease<OutlineItemColor, OutlineItemColorHandle>(handle);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemFlags_IsItalic(OutlineItemFlagsHandle* handle, boolean_type* result)
{
    OutlineItemFlags* obj = reinterpret_cast<OutlineItemFlags*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    *result = obj->Italic();
    return VANILLAPDF_ERROR_SUCCESS;
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemFlags_IsBold(OutlineItemFlagsHandle* handle, boolean_type* result)
{
    OutlineItemFlags* obj = reinterpret_cast<OutlineItemFlags*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(obj);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    *result = obj->Bold();
    return VANILLAPDF_ERROR_SUCCESS;
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemFlags_ToUnknown(OutlineItemFlagsHandle* handle, IUnknownHandle** result) {
    return SafeObjectConvert<OutlineItemFlags, IUnknown, OutlineItemFlagsHandle, IUnknownHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemFlags_FromUnknown(IUnknownHandle* handle, OutlineItemFlagsHandle** result) {
    return SafeObjectConvert<IUnknown, OutlineItemFlags, IUnknownHandle, OutlineItemFlagsHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION OutlineItemFlags_Release(OutlineItemFlagsHandle* handle) {
    return ObjectRelease<OutlineItemFlags, OutlineItemFlagsHandle>(handle);
}
