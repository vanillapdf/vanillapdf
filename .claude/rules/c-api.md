---
paths:
  - "src/vanillapdf/implementation/**"
  - "include/vanillapdf/**"
---

# C API Development

## Core Type System (c_types.h)

| Type | C Type | Purpose |
|------|--------|---------|
| `error_type` | `uint32_t` | Return value for all functions |
| `boolean_type` | `int8_t` | Boolean (`VANILLAPDF_RV_TRUE` / `VANILLAPDF_RV_FALSE`) |
| `string_type` | `const char*` | Pointer to character data; termination and encoding are specified by each function |
| `byte_array_type` | `char*` | Writeable byte array |
| `real_type` | `double` | Floating-point |
| `ushort_type` | `uint16_t` | 16-bit unsigned |
| `integer_type` | `int32_t` | 32-bit signed |
| `offset_type` | `int64_t` | File position |
| `size_type` | `uint32_t` (32-bit) / `uint64_t` (64-bit) | Size/count |
| `bigint_type` | `int64_t` | 64-bit signed |
| `biguint_type` | `uint64_t` | 64-bit unsigned |

## Error Codes (c_values.h)

**Success:**
- `VANILLAPDF_ERROR_SUCCESS`

**General:**
- `VANILLAPDF_ERROR_PARAMETER_VALUE` - Invalid parameter
- `VANILLAPDF_ERROR_NOT_SUPPORTED` - Unsupported operation
- `VANILLAPDF_ERROR_USER_CANCELLED` - User cancelled
- `VANILLAPDF_ERROR_GENERAL` - Unknown error (check logging)
- `VANILLAPDF_ERROR_INSUFFICIENT_SPACE` - Buffer too small
- `VANILLAPDF_ERROR_INVALID_OPERATION` - Valid parameters, but a precondition the caller can query does not hold (e.g. `Object_GetObjectNumber` on a direct object); null handles stay `PARAMETER_VALUE`
- `VANILLAPDF_ERROR_OUT_OF_RANGE` - A value is outside of its allowed range, e.g. an overflowing `SafeAddition`/`SafeMultiply` result (#684)
- `VANILLAPDF_ERROR_ZLIB_DATA` - Corrupted compressed data

**License:**
- `VANILLAPDF_ERROR_INVALID_LICENSE`, `VANILLAPDF_ERROR_LICENSE_REQUIRED`

**Syntax:**
- `VANILLAPDF_ERROR_CONVERSION` - Invalid object type cast
- `VANILLAPDF_ERROR_FILE_DISPOSED` - Handle already disposed
- `VANILLAPDF_ERROR_FILE_NOT_INITIALIZED` - Call `File_Initialize` first
- `VANILLAPDF_ERROR_OBJECT_MISSING` - Required object not found
- `VANILLAPDF_ERROR_PARSE_EXCEPTION` - Damaged PDF / parsing error
- `VANILLAPDF_ERROR_INVALID_PASSWORD` - Wrong password/key
- `VANILLAPDF_ERROR_DUPLICATE_KEY` - Key exists in dictionary

**Semantic:**
- `VANILLAPDF_ERROR_OPTIONAL_ENTRY_MISSING` - Optional entry absent
- `VANILLAPDF_ERROR_SEMANTIC_CONTEXT` - Unexpected object type

## Thread-Local Error Retrieval (c_errors.h)

```c
Errors_GetLastError(error_type* result);
Errors_GetPrintableErrorTextLength(error_type value, size_type* size); // includes null
Errors_GetPrintableErrorText(error_type value, char* data, size_type size);
Errors_GetLastErrorMessageLength(size_type* result);
Errors_GetLastErrorMessage(char* data, size_type size);
```

Pattern: call `_Length` first, allocate, then call with buffer.

## Handle System (c_handles.h)

All handles are opaque pointers via `DECLARE_OBJECT_HANDLE(X)` → creates `XHandle` type.

### All Handle Types by Category

**Base:**
- `IUnknownHandle` - Reference-counted base for all handles

**Syntax - Objects:**
- `ObjectHandle`, `ArrayObjectHandle`, `BooleanObjectHandle`, `NameObjectHandle`, `NullObjectHandle`
- `RealObjectHandle`, `IntegerObjectHandle`, `StreamObjectHandle`
- `StringObjectHandle`, `HexadecimalStringObjectHandle`, `LiteralStringObjectHandle`
- `IndirectReferenceObjectHandle`, `DictionaryObjectHandle`, `DictionaryObjectIteratorHandle`

**Syntax - Attributes:**
- `BaseObjectAttributeHandle`, `ImageMetadataObjectAttributeHandle`
- `SerializationOverrideObjectAttributeHandle`, `ObjectAttributeListHandle`

**Syntax - File:**
- `FileHandle`, `FileWriterHandle`, `FileWriterObserverHandle`

**Syntax - Xref:**
- `XrefHandle`, `XrefIteratorHandle`, `XrefEntryHandle`
- `XrefFreeEntryHandle`, `XrefUsedEntryHandle`, `XrefCompressedEntryHandle`
- `XrefChainHandle`, `XrefChainIteratorHandle`

**Syntax - Filters:**
- `FilterBaseHandle`, `FlateDecodeFilterHandle`, `DCTDecodeFilterHandle`
- `ASCII85DecodeFilterHandle`, `ASCIIHexDecodeFilterHandle`
- `LZWDecodeFilterHandle`, `JPXDecodeFilterHandle`, `RunLengthDecodeFilterHandle`

**Contents - Instructions:**
- `ContentObjectHandle`, `ContentOperationHandle`, `ContentInstructionHandle`
- `ContentInstructionCollectionHandle`, `ContentInstructionCollectionIteratorHandle`

**Contents - Operations:**
- `ContentOperationGenericHandle`, `ContentOperationTextFontHandle`
- `ContentOperationTextShowHandle`, `ContentOperationTextShowArrayHandle`
- `ContentOperationBeginTextHandle`, `ContentOperationEndTextHandle`

**Contents - Other:**
- `ContentOperatorHandle`, `ContentOperatorUnknownHandle`
- `ContentObjectTextHandle`, `ContentObjectInlineImageHandle`
- `ContentParserHandle`

**Semantics - Document:**
- `DocumentHandle`, `CatalogHandle`, `DocumentInfoHandle`
- `PageTreeHandle`, `PageObjectHandle`, `PageContentsHandle`
- `ResourceDictionaryHandle`

**Semantics - Extensions/Labels:**
- `DeveloperExtensionsHandle`, `DeveloperExtensionsIteratorHandle`, `DeveloperExtensionHandle`
- `PageLabelsHandle`, `PageLabelHandle`

**Semantics - Navigation:**
- `OutlineBaseHandle`, `OutlineHandle`, `OutlineItemHandle`
- `OutlineItemColorHandle`, `OutlineItemFlagsHandle`

**Semantics - Destinations:**
- `DestinationNameTreeHandle`, `DestinationNameTreeIteratorHandle`
- `NamedDestinationsHandle`, `DestinationHandle` (base)
- `XYZDestinationHandle`, `FitDestinationHandle`, `FitHorizontalDestinationHandle`
- `FitVerticalDestinationHandle`, `FitRectangleDestinationHandle`
- `FitBoundingBoxDestinationHandle`, `FitBoundingBoxHorizontalDestinationHandle`
- `FitBoundingBoxVerticalDestinationHandle`

**Semantics - Names:**
- `NameDictionaryHandle`

**Semantics - Annotations:**
- `PageAnnotationsHandle`, `AnnotationHandle`, `LinkAnnotationHandle`

**Semantics - Forms:**
- `InteractiveFormHandle`, `FieldCollectionHandle`, `FieldHandle`
- `ButtonFieldHandle`, `TextFieldHandle`, `ChoiceFieldHandle`, `SignatureFieldHandle`

**Semantics - Signatures:**
- `DigitalSignatureHandle`, `ByteRangeCollectionHandle`, `ByteRangeHandle`
- `DocumentSignerHandle`, `DocumentSignatureSettingsHandle`

**Semantics - Encryption:**
- `DocumentEncryptionSettingsHandle`

**Semantics - Fonts:**
- `FontHandle`, `Type0FontHandle`, `FontMapHandle`
- `CharacterMapHandle`, `EmbeddedCharacterMapHandle`, `UnicodeCharacterMapHandle`
- `BaseFontRangeHandle`

**Semantics - Other:**
- `ViewerPreferencesHandle`, `PageRangeHandle`, `PageSubRangeHandle`, `TransparencyGroupHandle`
- `DateHandle`, `RectangleHandle`

**Utilities:**
- `BufferHandle`, `BufferArrayHandle`
- `SigningKeyHandle`, `EncryptionKeyHandle`, `PKCS12KeyHandle`
- `TrustedCertificateStoreHandle`
- `SignatureVerificationResultHandle`, `SignatureVerificationSettingsHandle`
- `CryptoSettingsHandle` (applied by `CryptoUtils_Initialize`; `MiscUtils_*OpenSSL` are deprecated)
- `MD5DigestHandle`, `RC4CipherHandle` (standard security handler primitives, PDF compatibility only)
- `InputStreamHandle`, `OutputStreamHandle`
- `MemoryBufferOutputStreamHandle`, `InputOutputStreamHandle`

## Memory Management & Reference Counting

### IUnknown Interface (c_unknown_interface.h)

```c
IUnknown_AddRef(IUnknownHandle* handle);    // Increment ref count
IUnknown_Release(IUnknownHandle* handle);   // Decrement; delete when 0
```

Every handle type also has `XxxHandle_Release()` wrapper.

### Ownership Rules

- **Create/Open functions**: Caller owns returned handle → must call `*_Release()`
- **Get accessor functions**: Caller owns returned handle → must call `*_Release()`
- **ToUnknown/FromUnknown**: Caller owns result → must call `*_Release()`
- **Function parameters**: Caller retains ownership of passed handles

### Typical Usage Pattern

```c
DocumentHandle* doc = NULL;
error_type err = Document_Open("file.pdf", &doc);
if (err == VANILLAPDF_ERROR_SUCCESS && doc != NULL) {
    // Use doc...
    Document_Release(doc);  // MUST call
}
```

### Type Conversion

```c
Xxx_ToUnknown(XxxHandle* handle, IUnknownHandle** result);   // Upcast (increments ref)
Xxx_FromUnknown(IUnknownHandle* handle, XxxHandle** result);  // Downcast
Xxx_ToObject(XxxHandle* handle, ObjectHandle** result);       // To base Object
Xxx_FromObject(ObjectHandle* handle, XxxHandle** result);     // From base Object
```

## Enums

### ObjectType (c_object.h)

```c
ObjectType_Undefined, ObjectType_Null, ObjectType_Array, ObjectType_Boolean,
ObjectType_Dictionary, ObjectType_Integer, ObjectType_Name, ObjectType_Real,
ObjectType_Stream, ObjectType_String, ObjectType_IndirectReference
```

### FieldType (c_fields.h)

```c
FieldType_Undefined, FieldType_NonTerminal, FieldType_Button,
FieldType_Text, FieldType_Choice, FieldType_Signature
```

### SignatureVerificationStatusType (c_signature_verifier.h)

```c
SignatureStatus_Undefined, SignatureStatus_Valid, SignatureStatus_Invalid,
SignatureStatus_CertificateExpired, SignatureStatus_CertificateNotYetValid,
SignatureStatus_CertificateRevoked, SignatureStatus_CertificateUntrusted,
SignatureStatus_DocumentModified, SignatureStatus_WeakAlgorithm,
SignatureStatus_MissingCertificate, SignatureStatus_Unknown,
SignatureStatus_RevocationUnknown, SignatureStatus_MalformedSignature,
SignatureStatus_UnsupportedSignatureFormat
```

Only `SignatureStatus_Invalid` proves that the signed bytes do not match the signature. A /Contents that is not a CMS SignedData or not a hexadecimal string, a missing /ByteRange or /Contents, a /ByteRange that is not an even number of integers, lies outside of the file or has ranges that overlap or do not ascend, and a signature that cannot be checked (an unavailable algorithm such as MD2/MD4 without the legacy provider, a missing signed attribute) is `MalformedSignature`. A CMS without the signer certificate is `MissingCertificate`. Signed data over 2 GB is `Unknown`. A /SubFilter other than `adbe.pkcs7.detached` / `ETSI.CAdES.detached`, or a CMS with encapsulated content, is `UnsupportedSignatureFormat`. `IsDocumentIntact` false means changed only with `Invalid`; with the other four it means not checked.

### CertificationLevelType (c_digital_signature.h)

```c
CertificationLevel_Undefined, CertificationLevel_NoChanges,
CertificationLevel_FormFillingAndSigning,
CertificationLevel_FormFillingSigningAndAnnotations
```

### MessageDigestAlgorithmType (c_message_digest_algorithm.h)

```c
MDNULL, MD2, MD4, MD5, SHA1, SHA224, SHA256, SHA384, SHA512, MDC2, RIPEMD160, WHIRLPOOL,
SHA3_256, SHA3_384, SHA3_512
```

## Function Signature Patterns

### Create Instance

```c
error_type Xxx_Create(XxxHandle** result);
error_type Xxx_CreateFromData(string_type data, size_type size, XxxHandle** result);
error_type Xxx_CreateFromFile(string_type filename, XxxHandle** result);
```

### Get/Set Properties

```c
error_type Xxx_GetProperty(XxxHandle* handle, PropertyType* result);
error_type Xxx_SetProperty(XxxHandle* handle, PropertyType value);
```

### Collection + Iterator

```c
error_type XxxCollection_GetSize(XxxCollectionHandle* handle, size_type* result);
error_type XxxCollection_At(XxxCollectionHandle* handle, size_type index, XxxHandle** result);

error_type Xxx_GetIterator(XxxHandle* handle, XxxIteratorHandle** result);
error_type XxxIterator_IsValid(XxxIteratorHandle* handle, boolean_type* result);
error_type XxxIterator_Next(XxxIteratorHandle* handle);
error_type XxxIterator_GetKey(XxxIteratorHandle* handle, KeyHandle** result);
error_type XxxIterator_GetValue(XxxIteratorHandle* handle, ValueHandle** result);
```

### Callback-Based Interfaces

```c
typedef error_type (*CallbackFunction)(void* user_data, ...);
error_type Xxx_CreateCustom(CallbackFunction cb1, CallbackFunction cb2, void* user_data, XxxHandle** result);
```

### Release

```c
error_type Xxx_Release(XxxHandle* handle);  // Wrapper around IUnknown_Release
```

### Buffers

- `BufferHandle` is a container of bytes and does not interpret its content.
- A function that returns a buffer documents what the bytes mean in its header comment: text or binary data, encoding, and termination.
- Text returned in a buffer is **not** null-terminated: the size is the length of the text (`Buffer::CreateFromString` does not append `'\0'`).
- When a caller needs a guaranteed C string, use the caller-allocated pattern of `Errors_GetLastErrorMessage` (`_Length` first, then copy) or the planned `StringBuffer` handle type.

## Implementation Bridge Layer (src/vanillapdf/implementation/)

### Casting Pattern

```cpp
// C handle → C++ object
Object* obj = reinterpret_cast<Object*>(handle);

// C++ object → C handle (with AddRef)
FilePtr file = File::Open(filename);
auto ptr = file.AddRefGet();  // Increments refcount
*result = reinterpret_cast<FileHandle*>(ptr);
```

### Helper Macros (c_helper.h)

```cpp
RETURN_ERROR_PARAM_VALUE_IF_NULL(var)         // Null check with PARAMETER_VALUE error, stores the last error
RETURN_ERROR_PARAM_VALUE_IF_NULL_TRIVIAL(var) // Same, keeps the last error: trivial and Errors_* functions only
CATCH_VANILLAPDF_EXCEPTIONS                   // Catches ExceptionBase → error code + stores message
```

**Last error contract:** every C API function that returns a code other than `VANILLAPDF_ERROR_SUCCESS` stores the same code and a message as the thread's last error. Never write a bare `return VANILLAPDF_ERROR_*;` in a normal function — use `return Errors::SetLastError(VANILLAPDF_ERROR_*, "message");`, which stores the code and message and returns the code. Trivial functions and the `Errors_*` functions are the exception: they return the code directly and use `RETURN_ERROR_PARAM_VALUE_IF_NULL_TRIVIAL`.

### Template Helpers

```cpp
SafeObjectConvert<SourceT, DestT>(from, result)  // dynamic_cast + AddRef
ObjectRelease<T>(handle)                          // Cast + Release
```

### Trivial Functions (`\trivial`)

A function tagged `\trivial` in its public header doc comment promises: no lock, no allocation or free, no exception, no logging, no application callback, no I/O or parsing, no `Errors::SetLastError`, bounded work. The user-facing definition is `doc/src/input/trivial_functions.dox` (and the "Trivial functions" section of `doc/sphinx/c_api.rst`); the `\trivial` alias is defined in both `doc/doxyfile.in` and `doc/Doxyfile-xml`.

Bindings depend on it: the .NET binding calls these functions with `[SuppressGCTransition]`. Removing the tag, or adding work that breaks the promise, is a breaking change and is allowed only in a new major version — a lock can deadlock with the garbage collector, and a log line can call the managed logger callback.

Rules for a `\trivial` wrapper:
- No `try` / `CATCH_VANILLAPDF_EXCEPTIONS` (the catch logs). Everything it calls must be `noexcept`, so the compiler backs the "no exception" part.
- It calls only `noexcept` members that read or write a plain field, return a constant (`GetXxxType` overrides), or do `SafeObjectConvert` / `IUnknown::AddRef`.
- Failures return an error code directly; do not call `Errors::SetLastError`, and use `RETURN_ERROR_PARAM_VALUE_IF_NULL_TRIVIAL` for null checks (the error state is `thread_local`, and the first access on a new thread can allocate).
- Never tag `*_Release` / `ObjectRelease`: `Release` can delete the object, and destructors lock, free and log.
- Never tag functions on objects guarded by `_access_lock` (`DictionaryObject`, `StreamObject`, string objects, `IndirectReferenceObject`), lazy semantic getters, or setters that call `UpdateObject` / `IncrementVersion`.

Every conversion built on `SafeObjectConvert` is trivial, so a new `Xxx_ToYyy` / `Xxx_FromYyy` gets the tag.

### Error Translation Flow

1. C++ exception thrown in core code
2. `CATCH_VANILLAPDF_EXCEPTIONS` catches it
3. `e.code()` → cast to `error_type`
4. `Errors::SetLastError(code, e.what())` stores the code and the message, and returns the code
5. Error code returned to C caller

## Export Macros (c_export.h)

```c
VANILLAPDF_API          // __declspec(dllexport/dllimport) on MSVC DLL, empty otherwise
CALLING_CONVENTION      // __cdecl on x86, empty on x64/ARM
VANILLAPDF_DEPRECATED   // __declspec(deprecated) or __attribute__((deprecated))
```

**Linkage**:
- `VANILLAPDF_EXPORTS` - private compile definition of a shared library build, selects `dllexport`
- `VANILLAPDF_SHARED_LIBRARY` - recorded in the generated `c_vanillapdf_config.h` from the linkage decided in the top-level `CMakeLists.txt`, selects `dllimport` for consumers. Consumers define nothing, whether they use the CMake package, Conan, vcpkg, NuGet or include the headers and link the `.lib` directly

**Deprecating a C API symbol**: when applying `VANILLAPDF_DEPRECATED` to a constant or function, update ALL internal references — `c_errors.cpp` error name lookup, `utils.c` integration test smoke tests, and any other usage. Clang `-Werror,-Wdeprecated-declarations` will fail the CI build if any reference is missed.

## Adding a New C API Function

1. Declare in appropriate `include/vanillapdf/*/c_*.h` header
2. Use pattern: `VANILLAPDF_API error_type CALLING_CONVENTION FunctionName(...);`
3. Implement wrapper in `src/vanillapdf/implementation/*/c_*.cpp`
4. Use `reinterpret_cast` for handle conversion
5. Use `RETURN_ERROR_PARAM_VALUE_IF_NULL` for parameter validation (`RETURN_ERROR_PARAM_VALUE_IF_NULL_TRIVIAL` in a `\trivial` function), and `return Errors::SetLastError(code, "message");` for any other error returned directly
6. Use `CATCH_VANILLAPDF_EXCEPTIONS` around C++ calls
7. Return handles via output parameter with `AddRefGet()`
8. Include header in `c_vanillapdf_api.h`

## Key API Functions Quick Reference

### File/Document Operations

```c
File_Open(filename, &file); File_Initialize(file);
Document_Open(filename, &doc); Document_Save(doc, filename);
Document_SaveIncremental(doc, filename);
Document_Sign(doc, dest_file, settings);
Document_AddEncryption(doc, settings); Document_RemoveEncryption(doc);
```

### Object Access

```c
Object_GetObjectType(handle, &type);
DictionaryObject_Find(dict, key, &result);
DictionaryObject_TryFind(dict, key, &found, &result);
ArrayObject_GetSize(arr, &size); ArrayObject_GetValue(arr, index, &result);
StreamObject_GetBody(stream, &buffer);         // Decoded
StreamObject_GetBodyEncoded(stream, &buffer);  // Encoded with the filters, not encrypted
StreamObject_GetBodyRaw(stream, &buffer);      // As stored: encoded, and encrypted when the file is encrypted
StreamObject_SetBody(stream, buffer);          // Decoded, encoded and encrypted on write
StreamObject_SetBodyEncoded(stream, buffer);   // Already encoded, written byte for byte, only encrypted
```

### Signing & Verification

```c
PKCS12Key_CreateFromFile(path, password, &key);
PKCS12Key_ToSigningKey(key, &signing_key);
TrustedCertificateStore_Create(&store);
TrustedCertificateStore_LoadSystemDefaults(store);
SignatureVerifier_Verify(signed_data, signature, store, settings, &result);
SignatureVerificationResult_GetStatus(result, &status);
```
