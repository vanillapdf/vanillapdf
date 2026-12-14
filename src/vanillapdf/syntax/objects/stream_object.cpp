#include "precompiled.h"
#include "stream_object.h"

#include "syntax/files/file.h"
#include "syntax/filters/filter.h"
#include "syntax/utils/name_constants.h"

#include "syntax/exceptions/syntax_exceptions.h"

#include "utils/streams/stream_utils.h"
#include "utils/streams/input_position_guard.h"

namespace vanillapdf {
namespace syntax {

StreamObject::StreamObject() : StreamObject(false) {
}

StreamObject::StreamObject(bool initialized)
    : m_body_source(BodySource::Decoded) {
    _header->SetOwner(Object::GetWeakReference());

    _access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());

    // A stream created by the caller starts with an empty decoded body
    _body_decoded->SetInitialized();

    SetInitialized(initialized);
}

StreamObject::StreamObject(DictionaryObjectPtr header, types::stream_offset offset)
    : _header(header), _raw_data_offset(offset),
    m_body_source(BodySource::File) {
    _header->SetOwner(Object::GetWeakReference());

    _access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());

    // The stored bytes are encoded with the filters the header has now.
    // Keep a copy, because the caller can change the header later, also in place.
    // An indirect entry cannot be resolved during the parse, so the copy holds the reference.
    OutputContainableObjectPtr filter_found;
    if (_header->TryFind(constant::Name::Filter, filter_found)) {
        ContainableObjectPtr filter = *filter_found;
        m_source_filter = filter->Clone();
    }

    OutputContainableObjectPtr decode_parameters_found;
    if (_header->TryFind(constant::Name::DecodeParms, decode_parameters_found)) {
        ContainableObjectPtr decode_parameters = *decode_parameters_found;
        m_source_decode_parameters = decode_parameters->Clone();
    }
}

bool StreamObject::IsDirty() const {
    ACCESS_LOCK_GUARD(_access_lock);

    if (m_version > 0) return true;
    if (_header->IsDirty()) return true;

    // SetBody and SetBodyEncoded increment the version of the stream.
    // A change in place to the buffer from GetBody increments the version of the buffer.
    if (_body_decoded->GetVersion() > 0) return true;
    return false;
}

DictionaryObjectPtr StreamObject::GetHeader() const {
    ACCESS_LOCK_GUARD(_access_lock);

    // SetHeader can replace the header from another thread
    return _header;
}

void StreamObject::SetHeader(DictionaryObjectPtr header) {
    ACCESS_LOCK_GUARD(_access_lock);

    _header = header;
    IncrementVersion();
}

StreamObject::BodySource StreamObject::GetBodySource() const {
    ACCESS_LOCK_GUARD(_access_lock);

    PromoteChangedBody();
    return m_body_source;
}

void StreamObject::SetBody(BufferPtr value) {
    ACCESS_LOCK_GUARD(_access_lock);

    // TODO: a buffer from an earlier GetBody is this buffer. Passing it back copies it into itself,
    // which is undefined behavior. Decide with the read-only buffers whether SetBody keeps assign
    // or replaces the buffer, as SetBodyEncoded does.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/751
    _body_decoded->assign(value.begin(), value.end());
    _body_decoded->SetInitialized();

    // The other forms belong to the previous body
    _body_raw = make_deferred_container<Buffer>();
    _body_encoded = make_deferred_container<Buffer>();

    m_body_source = BodySource::Decoded;

    IncrementVersion();
}

void StreamObject::SetBodyEncoded(BufferPtr value) {
    ACCESS_LOCK_GUARD(_access_lock);

    _body_encoded = make_deferred_container<Buffer>(value.begin(), value.end());
    _body_encoded->SetInitialized();

    // The other forms belong to the previous body.
    // GetBody decodes the new body on demand.
    // A buffer from an earlier GetBody is no longer a part of the stream.
    _body_raw = make_deferred_container<Buffer>();
    _body_decoded = make_deferred_container<Buffer>();

    m_body_source = BodySource::Encoded;

    IncrementVersion();
}

types::stream_offset StreamObject::GetDataOffset() const {
    return _raw_data_offset;
}

void StreamObject::SetDataOffset(types::stream_offset offset) {
    ACCESS_LOCK_GUARD(_access_lock);

    _raw_data_offset = offset;
    IncrementVersion();
}

Object::Type StreamObject::GetObjectType(void) const noexcept {
    return Object::Type::Stream;
}

void StreamObject::PromoteChangedBody() const {

    // The caller changed the buffer from GetBody in place, the changed buffer is the original now.
    // The loads fill the buffer before it is initialized, so they do not raise its version.
    bool is_body_decoded_changed = (_body_decoded->GetVersion() > 0);
    if (is_body_decoded_changed) {
        m_body_source = BodySource::Decoded;
    }
}

ObjectPtr StreamObject::GetHeaderFilter() const {
    auto header = GetHeader();

    OutputContainableObjectPtr filter_found;
    if (header->TryFind(constant::Name::Filter, filter_found)) {
        ContainableObjectPtr filter = *filter_found;
        return filter;
    }

    return NullObject::GetInstance();
}

ObjectPtr StreamObject::GetHeaderDecodeParameters() const {
    auto header = GetHeader();

    OutputContainableObjectPtr decode_parameters_found;
    if (header->TryFind(constant::Name::DecodeParms, decode_parameters_found)) {
        ContainableObjectPtr decode_parameters = *decode_parameters_found;
        return decode_parameters;
    }

    return NullObject::GetInstance();
}

bool StreamObject::IsFilterChanged() const {
    ObjectPtr header_filter;
    ObjectPtr header_decode_parameters;
    ObjectPtr source_filter;
    ObjectPtr source_decode_parameters;

    {
        // Only the copies are taken under the lock
        ACCESS_LOCK_GUARD(_access_lock);

        header_filter = GetHeaderFilter();
        header_decode_parameters = GetHeaderDecodeParameters();
        source_filter = m_source_filter;
        source_decode_parameters = m_source_decode_parameters;
    }

    // Compare without _access_lock: Equals can resolve an indirect reference,
    // which may trigger file I/O. See GetBodyRaw() for the lock-ordering rationale.
    bool is_filter_equal = source_filter->Equals(header_filter);
    bool is_decode_parameters_equal = source_decode_parameters->Equals(header_decode_parameters);

    return !is_filter_equal || !is_decode_parameters_equal;
}

StreamObject* StreamObject::Clone(void) const {
    std::unique_ptr<StreamObject> result(pdf_new StreamObject());

    // The stored bytes belong to this file. They are encrypted with its key and the object number
    // of this stream, and an indirect /Filter or /DecodeParms of the parse-time copy refers to its objects.
    // The clone is usually attached to a different file, so it gets the body in a form without them:
    //   filters not changed -> the stored bytes decrypted with the key of this file, as the encoded body
    //   filters changed     -> the decoded body
    // The writer encrypts the body for the file and the object number of the clone.
    //
    // Load the body before taking the recursive _access_lock: otherwise the unlock in GetBodyRaw()
    // would not release it around the file I/O, and the I/O could deadlock with parsing.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/662
    // See also: https://github.com/vanillapdf/vanillapdf/issues/714
    BodySource file_body_source = BodySource::Undefined;
    BufferPtr file_body;

    if (GetBodySource() == BodySource::File) {
        bool is_filter_changed = IsFilterChanged();

        if (is_filter_changed) {
            file_body_source = BodySource::Decoded;
            file_body = GetBody();
        } else {
            auto locked_file = m_file.GetReference();
            bool is_file_encrypted = locked_file->IsInitialized() && locked_file->IsEncrypted();

            // Without encryption the stored bytes are the encoded body, do not cache a second copy
            file_body_source = BodySource::Encoded;
            file_body = is_file_encrypted ? GetBodyEncoded() : GetBodyRaw();
        }
    }

    ACCESS_LOCK_GUARD(_access_lock);

    // The versions of the buffers are not cloned, so the clone needs the promoted source
    PromoteChangedBody();

    result->_header = _header->Clone();
    result->_header->SetInitialized();

    result->_raw_data_offset = _raw_data_offset;

    // The clone never holds the stored bytes, so it does not copy the parse-time filters.
    // It starts with empty forms, and gets the body below.
    result->_body_raw = make_deferred_container<Buffer>();
    result->_body_encoded = make_deferred_container<Buffer>();
    result->_body_decoded = make_deferred_container<Buffer>();

    switch (m_body_source) {

        // The body loaded above. The source never changes back to File, so it was loaded.
        case BodySource::File:
            result->m_body_source = file_body_source;

            if (file_body_source == BodySource::Encoded) {
                result->_body_encoded = file_body->Clone();
                result->_body_encoded->SetInitialized();
            }

            if (file_body_source == BodySource::Decoded) {
                result->_body_decoded = file_body->Clone();
                result->_body_decoded->SetInitialized();
            }

            break;

        // The encoded body, and the decoded body when it was already decoded
        case BodySource::Encoded:
            result->m_body_source = BodySource::Encoded;

            result->_body_encoded = _body_encoded->Clone();
            result->_body_encoded->SetInitialized();

            if (_body_decoded->IsInitialized()) {
                result->_body_decoded = _body_decoded->Clone();
                result->_body_decoded->SetInitialized();
            }

            break;

        case BodySource::Decoded:
            result->m_body_source = BodySource::Decoded;

            result->_body_decoded = _body_decoded->Clone();
            result->_body_decoded->SetInitialized();
            break;

        default:
            LOG_ERROR_AND_THROW(GeneralException, "Stream body source is not set: {}", static_cast<int>(m_body_source));
    }

    result->SetInitialized();

    CloneBaseProperties(result.get());
    return result.release();
}

void StreamObject::SetFile(WeakReference<File> file) {
    ACCESS_LOCK_GUARD(_access_lock);

    Object::SetFile(file);
    _header->SetFile(file);

    // The copies of the filters can contain indirect references, which need the file.
    // The null object is a shared instance, never change it.
    // Check the object itself, not dereferenced: a reference needs the file to resolve,
    // and needs the new file also when it refers to a null object.
    if (m_source_filter->GetObjectType() != Object::Type::Null) {
        m_source_filter->SetFile(file);
    }

    if (m_source_decode_parameters->GetObjectType() != Object::Type::Null) {
        m_source_decode_parameters->SetFile(file);
    }
}

void StreamObject::SetInitialized(bool initialized) {
    ACCESS_LOCK_GUARD(_access_lock);

    Versionable::SetInitialized(initialized);
    _header->SetInitialized(initialized);
}

BufferPtr StreamObject::LoadBody(types::stream_offset offset) const {
    // _access_lock is intentionally NOT held here.
    // GetInputStream() acquires the InputStream lock (M0) internally,
    // and holding _access_lock across that call creates a lock-order inversion
    // with parsing (which holds M0 while calling SetFile() on new objects).
    if (!m_file.IsActive()) {
        throw FileDisposedException();
    }

    auto locked_file = m_file.GetReference();
    auto input = locked_file->GetInputStream();

    input->ExclusiveInputLock();

    SCOPE_GUARD_CAPTURE_REFERENCES(input->ExclusiveInputUnlock());

    // Remember the position before moving to the stream data, and restore it afterwards.
    // LoadBody can run inside another parse operation on the same thread:
    //   parse stream A -> resolve /Length of A -> load object stream -> LoadBody(object stream)
    // The parser of stream A continues from the restored position.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/698
    InputPositionGuard position_guard(input);

    input->SetInputPosition(offset);

    auto header = GetHeader();
    auto size = header->FindAs<IntegerObjectPtr>(constant::Name::Length);
    auto size_converted = size->SafeConvert<types::size_type>();
    auto body = input->Read(size_converted);

    position_guard.Restore();
    return body;
}

BufferPtr StreamObject::GetBodyRaw() const {
    std::unique_lock<std::recursive_mutex> lock(*_access_lock);

    PromoteChangedBody();

    switch (m_body_source) {
        case BodySource::File:
            break;

        // The body is not in the file. Return the bytes that a write stores.
        case BodySource::Encoded:
        case BodySource::Decoded:
            lock.unlock();
            return GetBodySerialized();

        default:
            LOG_ERROR_AND_THROW(GeneralException, "Stream body source is not set: {}", static_cast<int>(m_body_source));
    }

    if (_body_raw->IsInitialized()) {
        return _body_raw;
    }

    if (!m_file.IsActive()) {
        throw FileDisposedException();
    }

    if (_raw_data_offset == constant::BAD_OFFSET) {
        LOG_ERROR_AND_THROW(ParseException, "Stream object data offset is not initialized");
    }

    auto offset = _raw_data_offset;

    // Fill the buffer of this moment. SetBody or SetBodyEncoded during the load
    // replaces the buffer, and the loaded bytes do not belong to the new body.
    auto body_raw = _body_raw;

    // Release _access_lock before file I/O to avoid the M_stream->M0 lock-order inversion:
    // parsing holds M0 while calling SetFile() which acquires _access_lock on new objects.
    lock.unlock();
    auto body = LoadBody(offset);
    lock.lock();

    if (!body_raw->IsInitialized()) {
        body_raw->assign(body.begin(), body.end());
        body_raw->SetInitialized();
    }

    return body_raw;
}

BufferPtr StreamObject::GetBodyEncoded() const {
    std::unique_lock<std::recursive_mutex> lock(*_access_lock);

    PromoteChangedBody();

    // The decoded body is the original. Encode it each time,
    // because the caller can change it in place at any moment.
    if (m_body_source == BodySource::Decoded) {
        auto body_decoded = _body_decoded;

        lock.unlock();
        return EncodeBody(body_decoded);
    }

    // The encoded body set by the caller, or the decrypted stored bytes
    if (_body_encoded->IsInitialized()) {
        return _body_encoded;
    }

    // Fill the buffer of this moment, see GetBodyRaw
    auto body_encoded = _body_encoded;
    auto source_filter = m_source_filter;
    auto source_decode_parameters = m_source_decode_parameters;

    // Release _access_lock before GetBodyRaw() which may trigger file I/O.
    // See GetBodyRaw() for the lock-ordering rationale (avoids M_stream -> M0 inversion).
    lock.unlock();
    auto body_raw = GetBodyRaw();
    auto body_decrypted = DecryptBody(body_raw, source_filter, source_decode_parameters);
    lock.lock();

    if (!body_encoded->IsInitialized()) {
        body_encoded->assign(body_decrypted.begin(), body_decrypted.end());
        body_encoded->SetInitialized();
    }

    return body_encoded;
}

BufferPtr StreamObject::GetBody() const {
    std::unique_lock<std::recursive_mutex> lock(*_access_lock);

    PromoteChangedBody();

    if (_body_decoded->IsInitialized()) {
        return _body_decoded;
    }

    ObjectPtr filter;
    ObjectPtr decode_parameters;

    switch (m_body_source) {

        // The stored bytes are encoded with the filters the header had when the stream was parsed
        case BodySource::File:
            filter = m_source_filter;
            decode_parameters = m_source_decode_parameters;
            break;

        // The encoded body set by the caller is encoded with the filters of the header
        case BodySource::Encoded:
            filter = GetHeaderFilter();
            decode_parameters = GetHeaderDecodeParameters();
            break;

        // The decoded body is the original, it is always initialized
        case BodySource::Decoded:
            LOG_ERROR_AND_THROW(GeneralException, "Stream decoded body is not initialized");

        default:
            LOG_ERROR_AND_THROW(GeneralException, "Stream body source is not set: {}", static_cast<int>(m_body_source));
    }

    // Fill the buffer of this moment, see GetBodyRaw
    auto body_decoded = _body_decoded;

    // Release _access_lock before calling GetBodyEncoded() which may
    // trigger file I/O via GetBodyRaw(). See GetBodyRaw() for the
    // lock-ordering rationale (avoids M_stream -> M0 inversion).
    lock.unlock();
    auto body_encoded = GetBodyEncoded();
    auto result = DecodeBody(body_encoded, filter, decode_parameters);
    lock.lock();

    if (!body_decoded->IsInitialized()) {
        body_decoded->assign(result.begin(), result.end());
        body_decoded->SetInitialized();
    }

    return body_decoded;
}

BufferPtr StreamObject::GetBodySerialized() const {
    std::unique_lock<std::recursive_mutex> lock(*_access_lock);

    PromoteChangedBody();

    auto body_source = m_body_source;

    lock.unlock();

    switch (body_source) {
        case BodySource::File:
            break;

        // The caller set the encoded body. Write it as it is, only encrypted.
        // The caller keeps the header in sync with the data.
        case BodySource::Encoded: {
            auto body_encoded = GetBodyEncoded();
            return EncryptBody(body_encoded);
        }

        // The decoded body is encoded with the filters of the header
        case BodySource::Decoded: {
            auto body_decoded = GetBody();
            auto body_encoded = EncodeBody(body_decoded);
            return EncryptBody(body_encoded);
        }

        default:
            LOG_ERROR_AND_THROW(GeneralException, "Stream body source is not set: {}", static_cast<int>(body_source));
    }

    // The stored bytes, whose filters were changed in the header, are decoded
    // with the filters they were stored with, and encoded with the new filters.
    bool is_filter_changed = IsFilterChanged();
    if (is_filter_changed) {
        auto body_decoded = GetBody();
        auto body_encoded = EncodeBody(body_decoded);
        return EncryptBody(body_encoded);
    }

    // The stored bytes are not decoded and encoded again.
    // A change of the other header entries does not change the body.
    // This keeps images intact, which would lose quality with another encoding.
    auto locked_file = m_file.GetReference();

    bool is_file_encrypted = locked_file->IsEncrypted();
    bool is_file_encryption_dirty = locked_file->IsEncryptionDirty();

    // The stored bytes are valid, when the encryption did not change
    if (!is_file_encrypted && !is_file_encryption_dirty) {
        return GetBodyRaw();
    }

    // Decrypt and encrypt the stored bytes again.
    // This is important for add and remove encryption, which kept the images intact.
    auto body_encoded = GetBodyEncoded();
    return EncryptBody(body_encoded);
}

BufferPtr StreamObject::DecodeBody(BufferPtr data, ObjectPtr filter_obj, ObjectPtr decode_parameters_obj) const {
    bool is_filter_null = ObjectUtils::IsType<NullObjectPtr>(filter_obj);
    bool is_filter_name = ObjectUtils::IsType<NameObjectPtr>(filter_obj);
    bool is_filter_array = ObjectUtils::IsType<ArrayObjectPtr<NameObjectPtr>>(filter_obj);
    bool has_params = !ObjectUtils::IsType<NullObjectPtr>(decode_parameters_obj);

    if (is_filter_null) {
        return data;
    }

    if (is_filter_name) {
        auto filter_name = ObjectUtils::ConvertTo<NameObjectPtr>(filter_obj);
        if (filter_name == constant::Name::Crypt) {
            return data;
        }

        auto filter = FilterBase::GetFilterByName(filter_name);
        if (has_params) {
            auto params = ObjectUtils::ConvertTo<DictionaryObjectPtr>(decode_parameters_obj);
            return filter->Decode(data, params, m_attributes);
        }

        return filter->Decode(data, DictionaryObjectPtr(), m_attributes);
    }

    if (is_filter_array) {
        auto filter_array = ObjectUtils::ConvertTo<ArrayObjectPtr<NameObjectPtr>>(filter_obj);

        MixedArrayObjectPtr params;
        if (has_params) {
            params = ObjectUtils::ConvertTo<MixedArrayObjectPtr>(decode_parameters_obj);
            assert(filter_array->GetSize() == params->GetSize());
        }

        BufferPtr result = data;
        for (unsigned int i = 0; i < filter_array->GetSize(); ++i) {
            auto current_filter = (*filter_array)[i];
            if (current_filter == constant::Name::Crypt) {
                continue;
            }

            auto filter = FilterBase::GetFilterByName(current_filter);

            if (has_params) {
                auto current_param = (*params)[i];
                bool is_param_null = ObjectUtils::IsType<NullObjectPtr>(current_param);
                if (is_param_null) {
                    result = filter->Decode(result, DictionaryObjectPtr(), m_attributes);
                    continue;
                }

                auto dict = ObjectUtils::ConvertTo<DictionaryObjectPtr>(current_param);
                result = filter->Decode(result, dict, m_attributes);
                continue;
            }

            result = filter->Decode(result, DictionaryObjectPtr(), m_attributes);
        }

        return result;
    }

    assert(is_filter_name ^ is_filter_array);
    LOG_ERROR_AND_THROW(ParseException, "Filter is neither name nor array of names");
}

BufferPtr StreamObject::EncodeBody(BufferPtr data) const {
    auto filter_obj = GetHeaderFilter();
    auto decode_parameters_obj = GetHeaderDecodeParameters();

    bool is_filter_null = ObjectUtils::IsType<NullObjectPtr>(filter_obj);
    bool is_filter_name = ObjectUtils::IsType<NameObjectPtr>(filter_obj);
    bool is_filter_array = ObjectUtils::IsType<ArrayObjectPtr<NameObjectPtr>>(filter_obj);
    bool has_params = !ObjectUtils::IsType<NullObjectPtr>(decode_parameters_obj);

    if (is_filter_null) {
        return data;
    }

    if (is_filter_name) {
        auto filter_name = ObjectUtils::ConvertTo<NameObjectPtr>(filter_obj);

        // The crypt filter is applied by the encryption, see EncryptBody
        if (filter_name == constant::Name::Crypt) {
            return data;
        }

        auto filter = FilterBase::GetFilterByName(filter_name);
        if (has_params) {
            auto params = ObjectUtils::ConvertTo<DictionaryObjectPtr>(decode_parameters_obj);
            return filter->Encode(data, params, m_attributes);
        }

        return filter->Encode(data, DictionaryObjectPtr(), m_attributes);
    }

    if (is_filter_array) {
        auto filter_array = ObjectUtils::ConvertTo<ArrayObjectPtr<NameObjectPtr>>(filter_obj);

        MixedArrayObjectPtr params;
        if (has_params) {
            params = ObjectUtils::ConvertTo<MixedArrayObjectPtr>(decode_parameters_obj);

            auto filters_size = filter_array->GetSize();
            auto params_size = params->GetSize();

            assert(filters_size == params_size && "Filter size does not correspond to the params size");
            UNUSED(filters_size); UNUSED(params_size);
        }

        BufferPtr result = data;

        auto filters_size = filter_array->GetSize();
        for (decltype(filters_size) i = 0; i < filters_size; ++i) {
            auto current_filter = (*filter_array)[i];

            // NOTE: array /Crypt is unsupported and inconsistent with the single-name branch -
            // it ignores the named handler and then throws at GetFilterByName below. Left as-is;
            // see https://github.com/vanillapdf/vanillapdf/issues/461.
            auto filter = FilterBase::GetFilterByName(current_filter);

            if (has_params && i < params->GetSize()) {
                auto current_param = params->GetValue(i);
                bool is_param_dictionary = ObjectUtils::IsType<DictionaryObjectPtr>(current_param);
                if (is_param_dictionary) {
                    auto dict = ObjectUtils::ConvertTo<DictionaryObjectPtr>(current_param);
                    result = filter->Encode(result, dict, m_attributes);
                    continue;
                }

                bool is_param_null = ObjectUtils::IsType<NullObjectPtr>(current_param);

                assert(is_param_null && "Unknown filter parameter type");
                UNUSED(is_param_null);
            }

            result = filter->Encode(result, DictionaryObjectPtr(), m_attributes);
        }

        return result;
    }

    assert(is_filter_name ^ is_filter_array);
    LOG_ERROR_AND_THROW(ParseException, "Filter is neither name nor array of names");
}

BufferPtr StreamObject::EncryptBody(BufferPtr data) const {

    // Without a file there is no encryption
    if (!m_file.IsActive()) {
        return data;
    }

    // The encryption of a stream with the crypt filter uses the named handler
    auto filter_obj = GetHeaderFilter();
    bool is_filter_name = ObjectUtils::IsType<NameObjectPtr>(filter_obj);

    if (is_filter_name) {
        auto filter_name = ObjectUtils::ConvertTo<NameObjectPtr>(filter_obj);
        if (filter_name == constant::Name::Crypt) {
            auto decode_parameters_obj = GetHeaderDecodeParameters();
            auto params = ObjectUtils::ConvertTo<DictionaryObjectPtr>(decode_parameters_obj);
            auto handler_name = params->FindAs<NameObjectPtr>(constant::Name::Name);
            return EncryptData(data, GetRootObjectNumber(), GetRootGenerationNumber(), handler_name);
        }
    }

    return EncryptStream(data, GetRootObjectNumber(), GetRootGenerationNumber());
}

BufferPtr StreamObject::DecryptBody(BufferPtr data, ObjectPtr filter_obj, ObjectPtr decode_parameters_obj) const {
    auto locked_file = m_file.GetReference();

    // During the initialization it is unknown whether a file is encrypted
    // This is important for object streams that are being parsed before encryption dictionary
    bool is_file_encrypted = locked_file->IsInitialized() && locked_file->IsEncrypted();

    if (IsEncryptionExempted() || !is_file_encrypted) {
        return data;
    }

    bool is_filter_name = ObjectUtils::IsType<NameObjectPtr>(filter_obj);
    bool is_filter_array = ObjectUtils::IsType<ArrayObjectPtr<NameObjectPtr>>(filter_obj);

    if (is_filter_name) {
        auto filter_name = ObjectUtils::ConvertTo<NameObjectPtr>(filter_obj);
        if (filter_name == constant::Name::Crypt) {
            auto params = ObjectUtils::ConvertTo<DictionaryObjectPtr>(decode_parameters_obj);
            auto handler_name = params->FindAs<NameObjectPtr>(constant::Name::Name);
            return locked_file->DecryptData(data, GetRootObjectNumber(), GetRootGenerationNumber(), handler_name);
        }
    }

    if (is_filter_array) {
        auto filter_array = ObjectUtils::ConvertTo<ArrayObjectPtr<NameObjectPtr>>(filter_obj);
        for (unsigned int i = 0; i < filter_array->GetSize(); ++i) {
            auto current_filter = (*filter_array)[i];
            if (current_filter == constant::Name::Crypt) {
                assert(i == 0 && "Crypt filter is not first");
                auto params = ObjectUtils::ConvertTo<ArrayObjectPtr<DictionaryObjectPtr>>(decode_parameters_obj);
                auto handler_name = params->GetValue(i)->FindAs<NameObjectPtr>(constant::Name::Name);
                return locked_file->DecryptData(data, GetRootObjectNumber(), GetRootGenerationNumber(), handler_name);
            }
        }
    }

    // Stream does not contain crypt filter
    return locked_file->DecryptStream(data, GetRootObjectNumber(), GetRootGenerationNumber());
}

BufferPtr StreamObject::EncryptStream(BufferPtr data, types::big_uint obj_number, types::ushort generation_number) const {

    auto locked_file = m_file.GetReference();

    // During the initialization it is unknown whether a file is encrypted
    // This is important for object streams that are being parsed before encryption dictionary
    bool is_file_encrypted = locked_file->IsInitialized() && locked_file->IsEncrypted();

    if (IsEncryptionExempted() || !is_file_encrypted) {
        return data;
    }

    auto result = locked_file->EncryptStream(data, obj_number, generation_number);

#ifdef DEBUG_ENCRYPTION

    auto verify_result = locked_file->DecryptStream(result, obj_number, generation_number);
    if (data != verify_result) {
        assert(!"Stream encryption problem");
    }

#endif /* DEBUG_ENCRYPTION */

    return result;
}

BufferPtr StreamObject::EncryptData(BufferPtr data, types::big_uint obj_number, types::ushort generation_number, NameObjectPtr handler) const {

    auto locked_file = m_file.GetReference();

    // During the initialization it is unknown whether a file is encrypted
    // This is important for object streams that are being parsed before encryption dictionary
    bool is_file_encrypted = locked_file->IsInitialized() && locked_file->IsEncrypted();

    if (IsEncryptionExempted() || !is_file_encrypted) {
        return data;
    }

    auto result = locked_file->EncryptData(data, obj_number, generation_number, handler);

#ifdef DEBUG_ENCRYPTION

    auto verify_result = locked_file->DecryptData(result, obj_number, generation_number, handler);
    if (data != verify_result) {
        assert(!"Stream encryption problem");
    }

#endif /* DEBUG_ENCRYPTION */

    return result;
}

std::string StreamObject::ToString(void) const {
    // Call GetBodySerialized() before taking _access_lock, because it may trigger file I/O.
    // See GetBodyRaw() for the lock-ordering rationale (avoids M_stream -> M0 inversion).
    auto encoded = GetBodySerialized();

    ACCESS_LOCK_GUARD(_access_lock);

    auto stream = StreamUtils::InputOutputStreamFromMemory();
    stream->Write(_header->ToString());
    stream->Write("stream: ");
    stream->WriteLine(std::to_string(encoded->size()));
    return stream->ToString();
}

void StreamObject::ToPdfStreamInternal(IOutputStreamPtr output) const {
    // Call GetBodySerialized() before taking _access_lock, because it may trigger file I/O.
    // See GetBodyRaw() for the lock-ordering rationale (avoids M_stream -> M0 inversion).
    auto encoded = GetBodySerialized();

    ACCESS_LOCK_GUARD(_access_lock);

    _header->ToPdfStream(output);
    output << WhiteSpace::LINE_FEED;
    output << "stream";
    output << WhiteSpace::LINE_FEED;
    output << *encoded;
    output << "endstream";
}

size_t StreamObject::Hash() const {
    ACCESS_LOCK_GUARD(_access_lock);
    return _header->Hash();
}

bool StreamObject::Equals(ObjectPtr other) const {
    if (!ObjectUtils::IsType<StreamObjectPtr>(other)) {
        return false;
    }

    auto other_obj = ObjectUtils::ConvertTo<StreamObjectPtr>(other);

    // GetBodySerialized() may trigger file I/O, call it without _access_lock.
    // See GetBodyRaw() for the lock-ordering rationale (avoids M_stream -> M0 inversion).
    auto first_body = GetBodySerialized();
    auto second_body = other_obj->GetBodySerialized();

    // GetHeader takes the lock. The comparison of the headers can resolve
    // indirect references, so it runs without _access_lock as well.
    auto first_header = GetHeader();
    auto second_header = other_obj->GetHeader();
    if (!first_header->Equals(second_header)) {
        return false;
    }

    if (first_body != second_body) {
        return false;
    }

    return true;
}

} // syntax
} // vanillapdf
