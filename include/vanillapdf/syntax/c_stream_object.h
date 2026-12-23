#ifndef _C_STREAM_OBJECT_H
#define _C_STREAM_OBJECT_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_stream_object.h
    * \brief This file contains class definitions for \ref StreamObjectHandle
    */

    /**
    * \class StreamObjectHandle
    * \extends ObjectHandle
    * \ingroup group_objects
    * \brief Stream object represents compressed data inside document
    */

    /**
    * \memberof StreamObjectHandle
    * @{
    */

    /**
    * \brief Creates a new StreamObject instance
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_Create(StreamObjectHandle** result);

    /**
    * \brief Return streams header dictionary
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_GetHeader(StreamObjectHandle* handle, DictionaryObjectHandle** result);

    /**
    * \brief Set new streams header dictionary
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_SetHeader(StreamObjectHandle* handle, DictionaryObjectHandle* value);

    /**
    * \brief Get the stream body as stored in the file
    *
    * The data is encoded with the filters of the header,
    * and encrypted when the file is encrypted.
    * This function is useful when the library cannot decode or decrypt the stream data.
    *
    * For a body set with \ref StreamObject_SetBody or \ref StreamObject_SetBodyEncoded,
    * it returns the data that a write stores.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_GetBodyRaw(StreamObjectHandle* handle, BufferHandle** result);

    /**
    * \brief Get the stream body encoded with the filters of the header
    *
    * The data is not encrypted, also when the file is encrypted.
    * For example, the JPEG data of an image with DCTDecode.
    *
    * For a body set with \ref StreamObject_SetBodyEncoded, it returns that data.
    * For a body set with \ref StreamObject_SetBody, it returns the body encoded
    * with the filters of the header.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_GetBodyEncoded(StreamObjectHandle* handle, BufferHandle** result);

    /**
    * \brief Get the decoded stream body
    *
    * The filters of the header are removed.
    * For DCTDecode and JPXDecode, the result is the decoded image samples.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_GetBody(StreamObjectHandle* handle, BufferHandle** result);

    /**
    * \brief Set the decoded stream body
    *
    * When the file is written, the body is encoded with the filters of the header,
    * and encrypted when the file is encrypted.
    *
    * To store data that is already encoded, such as JPEG data with DCTDecode,
    * use \ref StreamObject_SetBodyEncoded.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_SetBody(StreamObjectHandle* handle, BufferHandle* value);

    /**
    * \brief Set the stream body encoded with the filters of the header
    *
    * The data is written byte for byte, it is not encoded again.
    * For example, JPEG data with DCTDecode is stored as it is.
    *
    * The Filter and DecodeParms entries of the header must describe the data.
    * The library does not check them. A later change of these entries
    * does not change the data, keep them in sync with the data.
    * The library sets the Length entry on write, unless the file writer
    * is set not to recalculate the stream length.
    *
    * When the file is encrypted, the data is encrypted when the file is written.
    * Do not encrypt the data before this call.
    *
    * \ref StreamObject_GetBody decodes the data with the filters of the header.
    * A buffer from an earlier \ref StreamObject_GetBody is no longer a part of the stream.
    * A later \ref StreamObject_SetBody replaces the data.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_SetBodyEncoded(StreamObjectHandle* handle, BufferHandle* value);

    /**
    * \brief Reinterpret current object as \ref ObjectHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_ToObject(StreamObjectHandle* handle, ObjectHandle** result);

    /**
    * \brief Convert \ref ObjectHandle to \ref StreamObjectHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_FromObject(ObjectHandle* handle, StreamObjectHandle** result);

    /**
    * \copydoc Object_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION StreamObject_Release(StreamObjectHandle* handle);

    /** @} */

#ifdef __cplusplus
};
#endif

#endif /* _C_STREAM_OBJECT_H */
