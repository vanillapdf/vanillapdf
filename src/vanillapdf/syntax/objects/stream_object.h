#ifndef _STREAM_OBJECT_H
#define _STREAM_OBJECT_H

#include "syntax/utils/syntax_fwd.h"
#include "syntax/objects/object.h"
#include "syntax/objects/dictionary_object.h"

#include "utils/buffer.h"


namespace vanillapdf {
namespace syntax {

class StreamObject : public Object {
public:

    // The form of the body that is the original.
    // The other forms are caches made from the original.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/749
    enum class BodySource {
        Undefined = 0,

        // The stored bytes of a stream that was loaded from the file and not changed.
        // They are decoded with the filters that the header had when the stream was parsed.
        File,

        // Set with SetBodyEncoded. The bytes are written as they are, only encrypted.
        Encoded,

        // Set with SetBody, or the buffer from GetBody was changed in place.
        // The body is encoded with the filters of the header on write.
        Decoded
    };

    StreamObject();
    StreamObject(const StreamObject&) = delete;

    explicit StreamObject(bool initialized);
    StreamObject(DictionaryObjectPtr header, types::stream_offset offset);
    virtual Object::Type GetObjectType(void) const noexcept override;
    virtual std::string ToString(void) const override;
    virtual void ToPdfStreamInternal(IOutputStreamPtr output) const override;

    virtual bool IsDirty() const override;

    DictionaryObjectPtr GetHeader() const;
    void SetHeader(DictionaryObjectPtr header);

    types::stream_offset GetDataOffset() const;
    void SetDataOffset(types::stream_offset offset);

    BodySource GetBodySource() const;

    // The stored bytes: encoded, and encrypted when the file is encrypted.
    // For a body that is not from the file, the bytes that a write stores.
    BufferPtr GetBodyRaw() const;

    // The bytes encoded with the filters, not encrypted
    BufferPtr GetBodyEncoded() const;

    // The decoded data
    BufferPtr GetBody() const;

    // The bytes that ToPdfStream writes between stream and endstream:
    // encoded with the filters, and encrypted for the file
    BufferPtr GetBodySerialized() const;

    void SetBody(BufferPtr value);
    void SetBodyEncoded(BufferPtr value);

    // Loads the stored bytes and decrypts them with the current key of the file, without a decode.
    // Call before the encryption of the file changes. A body set by the caller needs nothing.
    void ForceBodyInitialization() const;

    virtual size_t Hash() const override;
    virtual StreamObject* Clone(void) const override;
    virtual bool Equals(ObjectPtr other) const override;

    virtual void SetFile(WeakReference<File> file) override;
    virtual void SetInitialized(bool initialized = true) override;

    virtual ~StreamObject() = default;

private:
    DictionaryObjectPtr _header;
    types::stream_offset _raw_data_offset = constant::BAD_OFFSET;

    mutable BodySource m_body_source = BodySource::Undefined;

    // The /Filter and /DecodeParms of the header when the stream was parsed.
    // The stored bytes are encoded with them, even after the caller changed the header.
    // A null object, when the header has no such entry.
    // An indirect entry is copied as the reference: a later change of the referenced object is not seen.
    ObjectPtr m_source_filter;
    ObjectPtr m_source_decode_parameters;

    mutable BufferPtr _body_raw;
    mutable BufferPtr _body_encoded;
    mutable BufferPtr _body_decoded;

    // Protects concurrent access to the stream data
    std::unique_ptr<std::recursive_mutex> _access_lock;

    // The state of the body at one moment, copied under _access_lock
    struct BodyState {
        BodySource source = BodySource::Undefined;
        types::stream_offset data_offset = constant::BAD_OFFSET;

        BufferPtr body_raw;
        BufferPtr body_encoded;
        BufferPtr body_decoded;

        ObjectPtr source_filter;
        ObjectPtr source_decode_parameters;
    };

    // The getters never hold _access_lock while they load, decode or encode the body:
    //   GetBodyState -> load, decode or encode without the lock -> FillBody
    //
    // Loading reads the file and takes the input stream lock (M0).
    // Parsing holds M0 while it calls SetFile, which takes _access_lock of the new objects.
    // Holding _access_lock while loading would invert this order.
    BodyState GetBodyState() const;

    // Stores the data into a buffer from GetBodyState, unless another thread filled it first.
    // A buffer that SetBody or SetBodyEncoded replaced meanwhile is no longer a part of the stream,
    // so filling it does not change the stream.
    void FillBody(BufferPtr body, BufferPtr data) const;

    BufferPtr LoadBody(types::stream_offset offset) const;

    // Call with _access_lock held
    void PromoteChangedBody() const;

    // The /Filter or /DecodeParms of the header differs from the copy taken when the stream was parsed.
    // The comparison can resolve indirect references, so it runs without _access_lock.
    bool IsFilterChanged() const;

    ObjectPtr GetHeaderFilter() const;
    ObjectPtr GetHeaderDecodeParameters() const;

    BufferPtr DecodeBody(BufferPtr data, ObjectPtr filter, ObjectPtr decode_parameters) const;
    BufferPtr EncodeBody(BufferPtr data) const;
    BufferPtr EncryptBody(BufferPtr data) const;
    BufferPtr DecryptBody(BufferPtr data, ObjectPtr filter, ObjectPtr decode_parameters) const;

    BufferPtr EncryptStream(BufferPtr data, types::big_uint obj_number, types::ushort generation_number) const;
    BufferPtr EncryptData(BufferPtr data, types::big_uint obj_number, types::ushort generation_number, NameObjectPtr handler) const;
};

} // syntax
} // vanillapdf

#endif /* _STREAM_OBJECT_H */
