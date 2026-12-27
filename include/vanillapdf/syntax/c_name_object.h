#ifndef _C_NAME_OBJECT_H
#define _C_NAME_OBJECT_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_name_object.h
    * \brief This file contains class definitions for \ref NameObjectHandle
    */

    /**
    * \class NameObjectHandle
    * \extends ObjectHandle
    * \ingroup group_objects
    * \brief A name object is an atomic symbol uniquely defined by a sequence of characters
    * \see The predefined NameConstant_* values in the name constants group
    */

    /**
    * \memberof NameObjectHandle
    * @{
    */

    /**
    * \brief Creates a new NameObject instance
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_Create(NameObjectHandle** result);

    /**
    * \brief Creates a new NameObject instance from PDF encoded data
    *
    * Fails with \ref VANILLAPDF_ERROR_PARAMETER_VALUE when the value contains the #00 escape.
    * A name cannot contain a NUL byte (ISO 32000-2, 7.3.5).
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_CreateFromEncodedString(string_type value, NameObjectHandle** result);

    /**
    * \brief Creates a new NameObject instance from decoded data without PDF syntax
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_CreateFromDecodedString(string_type value, NameObjectHandle** result);

    /**
    * \brief Get names binary representation
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_GetValue(const NameObjectHandle* handle, BufferHandle** result);

    /**
    * \brief Set names new value
    *
    * Fails with \ref VANILLAPDF_ERROR_PARAMETER_VALUE when the buffer contains a NUL byte,
    * and the name keeps its previous value. A name cannot contain a NUL byte (ISO 32000-2, 7.3.5).
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_SetValue(NameObjectHandle* handle, BufferHandle* value);

    /**
    * \brief Compares two name objects
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_Equals(const NameObjectHandle* handle, const NameObjectHandle* other, boolean_type* result);

    /**
    * \brief Get object hash code
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_Hash(const NameObjectHandle* handle, size_type* result);

    /**
    * \brief Reinterpret current object as \ref ObjectHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_ToObject(NameObjectHandle* handle, ObjectHandle** result);

    /**
    * \brief Convert \ref ObjectHandle to \ref NameObjectHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_FromObject(ObjectHandle* handle, NameObjectHandle** result);

    /**
    * \copydoc Object_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION NameObject_Release(NameObjectHandle* handle);

    /** @} */

#ifdef __cplusplus
};
#endif

#endif /* _C_NAME_OBJECT_H */
