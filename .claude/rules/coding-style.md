# Coding Style

Detailed coding style preferences for C++ code in this project. This file is continuously updated as new patterns are established.

## Variable Initialization

- Prefer `= value` over brace initialization `{value}` for scalar, atomic, and member variables
  - Good: `std::atomic<int64_t> counter = 0;` / `int m_count = 0;`
  - Avoid: `std::atomic<int64_t> counter{0};` / `int m_count{0};`

## Naming

- Prefer full, descriptive identifiers over abbreviations for locals, members, and parameters. The codebase spells names out in full (`key_length`, `error_message_length`, `range_length`, `after_signature_contents_length`, `m_key_length`).
  - Good: `auto password_length = std::min<types::size_type>(password.size(), 127);`
  - Avoid: `auto pw_length = std::min<types::size_type>(password.size(), 127);`

## Accessor Names

- Prefix read-only accessors with `Get`, the same as the C API (`Xxx_GetYyy`). This includes the `bool` + output parameter form that reports a missing entry
  - Good: `bool GetCertificationSignature(OuputDigitalSignaturePtr& result) const;` / `bool GetCertificationLevel(CertificationLevel& result) const;`
  - Avoid: `bool CertificationSignature(OuputDigitalSignaturePtr& result) const;`
- Older code is mixed (`Catalog::PageLabels`, `DigitalSignature::SubFilter` next to `Catalog::GetOpenAction`). New code uses `Get`. Do not rename existing accessors only for this rule

## Move Semantics

- Do not use `std::move` unless it is mandatory (e.g., moving a non-copyable type like `unique_ptr`). The codebase uses copy semantics for smart pointers (Deferred<T>) and will adopt `std::move` incrementally. Sprinkling `std::move` ahead of that effort breaks style consistency.
- Prefer proper named constructors over aggregate brace-initialization for structs: write `Frame(node)` with an explicit constructor, not `{node, 0}`.
  - Good: `stack.push_back(Frame(root));`
  - Avoid: `stack.push_back({root, 0});`

## Increment and Decrement

- Avoid standalone `var--`, `var++`, `++var`, `--var` as a full statement on its own line; use compound assignment `var -= 1` or `var += 1` instead
  - Good: `s_active_object_count -= 1;` / `s_total_objects_created += 1;`
  - Avoid: `s_active_object_count--;` / `s_total_objects_created++;`
- Inline prefix `++var` / `--var` within expressions is fine (e.g., `auto current = ++s_active_object_count;`, `if (--m_ref_counter == 0)`)
- The increment of a `for` loop header uses the postfix form `var++`, not `var += 1`. The compound assignment rule above is for statements on their own line, not for the loop header
  - Good: `for (int signer_index = 0; signer_index < signer_info_count; signer_index++) {`
  - Avoid: `for (int signer_index = 0; signer_index < signer_info_count; signer_index += 1) {`

## Control Flow

- When two consecutive single-line `if` statements can be combined with `||`, prefer the combined form
  - Good: `return (A) || (B);`
  - Avoid: `if (A) return true; return B;`

## Bounds Checks

- Put the size of the collection on the left and the index or offset on the right, so the condition reads as "the size is smaller than the index" rather than "the index is beyond the size"
  - Good: `if (m_data.size() <= at)` / `if (m_data.size() < at)` (insert, where `at == size()` appends)
  - Avoid: `if (at >= m_data.size())` / `if (at > m_data.size())`

## Comparisons with Constants

- In a comparison with a constant, put the value on the left and the constant on the right (`value <=> constant`), never the constant first
  - Good: `if (m_parser.m_nesting_depth >= constant::MAX_NESTING_DEPTH)` / `if (total_size > constant::MAX_IMAGE_SIZE)`
  - Avoid: `if (constant::MAX_NESTING_DEPTH <= m_parser.m_nesting_depth)`

## Function Bodies

- Put the opening brace at the end of the signature line and the body on the following lines, even for one-statement getters and setters
  - Good:
    ```cpp
    LegacyAlgorithmsPolicy GetLegacyAlgorithmsPolicy(void) const noexcept {
        return m_legacy_algorithms_policy;
    }
    ```
  - Avoid: `LegacyAlgorithmsPolicy GetLegacyAlgorithmsPolicy(void) const noexcept { return m_legacy_algorithms_policy; }`
- Single-line definitions only in very specific cases, such as empty bodies or deliberately compact tables

## Nested Calls

- Do not pass the result of one function call directly into another; store each intermediate result in its own named variable first
  - Good:
    ```cpp
    int length = ASN1_STRING_length(value);
    return ValueConvertUtils::SafeConvert<size_t>(length);
    ```
  - Avoid: `return ValueConvertUtils::SafeConvert<size_t>(ASN1_STRING_length(value));`
- When a variable holds the converted form of another, name it with a `_converted` suffix (`encrypted_content_length_converted`, `count_converted`)

## Comments

- Reference a GitHub issue with a `See also:` line holding the full URL, as the last line of the comment. Do not put a bare `#number` inline. The full URL can be clicked in the editor; a bare number has to be looked up by hand
  - Good:
    ```cpp
    // Lock order: first the input stream lock, then the entry lock.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/696
    ```
  - Avoid: `// Lock order: first the input stream lock, then the entry lock (issue #696).`
- Explain a lock order or a multi-step interaction as a sequence (`A -> B -> C`, or one line per thread), not as a paragraph of prose

## Visual Cohesion

- Do not insert structurally different code into a group of similarly-looking lines without separating it with a blank line and a comment
- Uniform blocks (e.g., a series of assignments, a series of `if`/`return` checks) should stay visually cohesive
- In a class declaration, put a new member function with the functions of the same kind of return type: a function that returns an object (`HeaderPtr`, `DictionaryObjectPtr`, `ContainableObjectPtr`) goes with the other object-returning functions, not between `void` and `bool` ones. The declaration order in the header does not have to follow the order of the definitions
  - Good:
    ```cpp
    XrefBasePtr CloneXref(FilePtr destination, XrefBasePtr source);
    DictionaryObjectPtr CloneTrailerDictionary(FilePtr source, XrefBasePtr xref);
    DictionaryObjectPtr CreateIncrementalTrailerDictionary(FilePtr destination, XrefChainPtr source_chain);
    ```
  - Avoid:
    ```cpp
    bool TryFindIncrementalDocumentKey(XrefChainPtr source_chain, const NameObject& name, OutputContainableObjectPtr& result);
    DictionaryObjectPtr CreateIncrementalTrailerDictionary(FilePtr destination, XrefChainPtr source_chain);
    bool TryCreateIncrementalDocumentId(XrefChainPtr source_chain, OutputPointer<MixedArrayObjectPtr>& result);
    ```

## Consistency with Existing Patterns

- Before proposing a new method signature, search the codebase for similar methods and match their pattern (e.g., `TryFind()` with `OutputPointer<T>&` out param + `bool` return, not `FindOptional()` returning nullable)
- Before defining new constants, search `constants.h` and the codebase for existing ones (e.g., FNV-1a constants)
- When modifying a data structure (e.g., changing container type), think through ALL implications on hash, equality, comparison, and API signatures upfront — ensure they are consistent with each other before implementing
- Prefer keeping existing infrastructure (e.g., `std::hash` specializations) over introducing local alternatives (e.g., per-use hash structs)

## Dictionary Mutation

- Use `Insert` with `overwrite = true` instead of the Remove + Insert dance in setters
  - Good: `_obj->Insert(constant::Name::MK, value, true);`
  - Avoid: `if (_obj->Contains(constant::Name::MK)) { _obj->Remove(constant::Name::MK); } _obj->Insert(constant::Name::MK, value);`
- For create-if-missing sub-dictionaries, invert the logic: insert when absent, then a single `FindAs` covers both cases
  - Good:
    ```cpp
    if (!_obj->Contains(constant::Name::AP)) {
        syntax::DictionaryObjectPtr new_appearance_dictionary;
        _obj->Insert(constant::Name::AP, new_appearance_dictionary);
    }
    auto appearance_dictionary = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::AP);
    ```
  - Avoid: declaring an empty `DictionaryObjectPtr` and assigning it from `FindAs` in one branch while inserting it in the other

## Error Handling

- Use `LOG_ERROR_AND_THROW(ExceptionType, "message: {}", value)` instead of a plain `throw` where possible — it logs through spdlog and throws with the formatted message (available via `precompiled.h`)
  - Good: `LOG_ERROR_AND_THROW(ParseException, "Unknown XObject subtype: {}", subtype->ToString());`
  - Avoid: `throw ParseException("Unknown XObject subtype: " + subtype->ToString());`

## State Changes After the Operation

- Set a flag or a state that records an operation (`m_cleaned_up`, `m_initialized`, `m_cache_built`) only after the operation succeeded. Set before, an operation that throws leaves the object claiming a state it is not in
  - Good:
    ```cpp
    Cleanup();
    m_cleaned_up = true;
    ```
  - Avoid:
    ```cpp
    m_cleaned_up = true;
    Cleanup();
    ```
- When an operation must run exactly once whatever happens (a cleanup that must not be repeated after a partial failure), do not guard it with a flag at all: give it one owner, a destructor or a `SCOPE_GUARD`, which runs it once on every path

## Type Hierarchies

- Base classes use the `*Base` suffix (`XObjectBase`, `AnnotationBase`, `FontBase`) — never a `Base*` prefix
- The hierarchy pattern: a `Type` enum with `Undefined = 0` inside the base class, a pure virtual `GetXxxType()` implemented inline by subclasses, a static `Create` factory dispatching on the subtype name, and C API `Xxx_ToBaseYyy` / `Xxx_FromBaseYyy` conversions via `SafeObjectConvert`
- Factory `Create` methods return `Deferred` (e.g. `XObjectPtr`), not `std::unique_ptr` — the `unique_ptr` + `release()` factory pattern (`AnnotationBase::Create`, `FontBase::Create`) is obsolete; do not copy it into new code

## C API Conventions

- `Xxx_FindYyy` returns `VANILLAPDF_ERROR_OBJECT_MISSING` when the entry is absent — no boolean out param at the C level, even when the C++ side uses the `TryFind` + `bool` convention (`InteractiveForm_FindField` precedent)
- `Xxx_RemoveYyy` takes a `boolean_type* result` out param mirroring the C++ `bool` return — absence is reported through the flag, not an error code
- Semantic objects that get attached by **indirect reference** (form XObjects via `/AP`, widgets via `/Annots` and the field tree, pages, fields) are created with `Xxx_CreateFromDocument(DocumentHandle*, ...)` — the C++ `Create(DocumentPtr)` allocates an xref entry up front (`FormXObject::Create`, `WidgetAnnotation::Create`, `PageObject::Create` precedent), so a later attaching setter can never produce a dangling reference. Do not add new detached `CreateFromRect`-style constructors — the existing ones on the markup annotations predate this rule and their deprecation is tracked in #537

## Memory Allocation

- Use `pdf_new` instead of `std::make_unique` or raw `new` for heap allocations — it records the file and line of every allocation in the Microsoft debug heap when `VANILLAPDF_ENABLE_CRTDBG` is on
  - Good: `auto obj = pdf_new IntegerObject(42);`
  - Avoid: `auto obj = std::make_unique<IntegerObject>(42);`

## Operator Conventions

- `operator[]` MUST return by reference — this is standard C++ convention and required for `DeferredContainer<T>` compatibility
- For thread-safe by-value access, provide a separate `GetValue()` method that acquires a lock guard and returns a copy
  - `operator[]` → fast, no lock, returns `T&`
  - `GetValue()` → thread-safe, holds lock, returns `T` by value

## Enums

- Every enum starts with `Undefined = 0`, not only the `Type` enums of the type hierarchies. A member or a variable is initialized to `Undefined`, so a function that forgets to set the value fails loudly instead of silently passing with a valid looking default
- A `switch` over the enum handles `Undefined` in its `default:` case, which throws
  - Good:
    ```cpp
    enum class BodySource {
        Undefined = 0,
        File,
        Encoded,
        Decoded
    };

    mutable BodySource m_body_source = BodySource::Undefined;
    ```
  - Avoid: `enum class BodySource { File, Encoded, Decoded };` with `BodySource m_body_source = BodySource::Decoded;`

## Cross-Platform Compiler Behavior

- Clang with `-Werror,-Wswitch` requires every enum value to be handled in `switch` statements (including `Undefined`); MSVC does not warn. Always add a `default:` case when switching on enums.

## Header Dependencies

- NEVER include public C API headers (`include/vanillapdf/`) from internal C++ headers (`src/vanillapdf/`) — this is an inverted dependency
- Internal C++ code should only include other internal headers
- The C API implementation layer (`src/vanillapdf/implementation/`) bridges between C headers and C++ internals
