#ifndef _UNKNOWN_INTERFACE_H
#define _UNKNOWN_INTERFACE_H

#include "utils/exceptions.h"
#include "utils/log.h"

#include <memory>
#include <atomic>
#include <cassert>
#include <optional>

namespace vanillapdf {

class IUnknown;

class WeakReferenceCounter {
public:
    WeakReferenceCounter() noexcept;
    WeakReferenceCounter(const WeakReferenceCounter&) = delete;
    WeakReferenceCounter(WeakReferenceCounter&&) = delete;
    WeakReferenceCounter& operator= (const WeakReferenceCounter&) = delete;
    WeakReferenceCounter& operator= (WeakReferenceCounter&&) = delete;

    bool IsActive() const noexcept;
    void Deactivate() noexcept;

private:
    std::atomic<bool> m_active;
};

template <typename T>
class WeakReference {
public:
    // I actually cannot include Document in High level object
    // because HLO is required in Document dependencies
    // creating cycle. Therefore I have to disable this check
    // static_assert(std::is_base_of<IUnknown, T>::value,
    //	 "WeakReference<T>: T must be derived from IUnknown");

public:
    WeakReference() noexcept = default;

    WeakReference(T* ptr, std::shared_ptr<WeakReferenceCounter> counter) noexcept
        : m_ptr(ptr), m_counter(counter) {
        assert(ptr != nullptr && "Empty object passed to weak reference");
    }

    size_t Hash() const {
        assert(m_ptr && "Trying to hash nullptr");
        return reinterpret_cast<size_t>(m_ptr);
    }

    void Reset() noexcept {
        m_counter.reset();
    }

    bool Identity(const WeakReference<T>& other) const noexcept {
        if (m_ptr == nullptr) {
            return false;
        }

        return (m_ptr == other.m_ptr);
    }

    bool Identity(const T* other) const noexcept {
        if (m_ptr == nullptr) {
            return false;
        }

        return (m_ptr == other);
    }

    bool IsEmpty() const noexcept {
        return (m_ptr == nullptr);
    }

    bool IsActive() const noexcept {
        return (m_counter ? m_counter->IsActive() : false);
    }

    // Upgrade to a strong reference in a single step, reporting failure instead
    // of throwing. Prefer this over the IsActive() + GetReference() pair, which
    // leaves a window for the object to reach the end of its life in between.
    //
    // The single step is still not self-sufficient: TryAddRef operates on the
    // object's own storage, so this call is only safe under the external
    // liveness guarantee described in the contract on IUnknown::TryAddRef.
    std::optional<Deferred<T>> TryGetReference() const {
        if (m_ptr == nullptr || !IsActive() || !m_ptr->TryAddRef()) {
            return std::nullopt;
        }

        // Adopt the reference TryAddRef has already taken
        return Deferred<T>(m_ptr, false);
    }

    Deferred<T> GetReference() const {
        if (IsEmpty()) {
            LOG_ERROR_AND_THROW(InvalidParameterException, "Pointer object was not set");
        }

        auto acquired = TryGetReference();
        if (!acquired.has_value()) {
            LOG_ERROR_AND_THROW(InvalidParameterException, "Object has been already disposed");
        }

        return acquired.value();
    }

    //// The reason why value cannot be const is
    //// because GetWeakReference cannot be const
    //WeakReference& operator=(T& value) {
    //	*this = value.template GetWeakReference<T>();
    //	return *this;
    //}

private:
    // I had to change the layout a little bit.
    // Previously the counter had both active flag
    // and the referenced pointer itself.
    // Unfortunately, I was not able to keep the type
    // information about the pointer.

    // Imagine you have a single object, while having
    // 2 weak pointers to the derived types, which have
    // to share the counter.

    // ----------------- BLEH -------------------------
    // The other solution was run-time checking of
    // type and the dynamic_cast-ing to the correct type
    // ----------------- BLEH -------------------------

    // MSVC shared pointers have similar layout, that
    // the counter and pointers are distinct objects.
    // I have found this solution to suit the best.

    std::shared_ptr<WeakReferenceCounter> m_counter;
    T* m_ptr = nullptr;
};

class IUnknown {
public:
    IUnknown() noexcept;
    IUnknown(const IUnknown&) noexcept;
    IUnknown& operator= (const IUnknown&) noexcept;

    /*
    * clang warning: explicitly defaulted move constructor is implicitly deleted
    * note: move constructor of 'IUnknown' is implicitly deleted because field 'm_ref_counter' has a deleted move constructor
    * note: copy constructor of 'atomic<unsigned int>' is implicitly deleted because base class '__atomic_base<unsigned int>' has a deleted copy constructor
    * note: copy constructor of '__atomic_base<unsigned int, true>' is implicitly deleted because base class '__atomic_base<unsigned int, false>' has a deleted copy constructor
    * note: '__atomic_base' has been explicitly marked deleted here
    * __atomic_base(const __atomic_base&) = delete;
    * 
    * https://learn.microsoft.com/en-us/cpp/cpp/explicitly-defaulted-and-deleted-functions?view=msvc-170
    * 
    * If any constructor is explicitly declared, then no default constructor is automatically generated.
    * If a virtual destructor is explicitly declared, then no default destructor is automatically generated.
    * If a move constructor or move-assignment operator is explicitly declared, then:
    * No copy constructor is automatically generated.
    * No copy-assignment operator is automatically generated.
    * If a copy constructor, copy-assignment operator, move constructor, move-assignment operator, or destructor is explicitly declared, then:
    * No move constructor is automatically generated.
    * No move-assignment operator is automatically generated.
    */

    //IUnknown(IUnknown&&) noexcept = default;
    //IUnknown& operator= (IUnknown&&) noexcept = default;

    uint32_t UseCount() const noexcept;

    // Must stay a plain atomic increment. Trivial functions call it, so it is
    // bound by their contract, see "Trivial functions" in implementation/c_helper.h.
    void AddRef() noexcept;

    // Not trivial: at zero this deletes the object, and the destructors can
    // free memory, take locks and log.
    void Release() noexcept;

    // Raise the counter only if it has not reached zero yet. At zero the object
    // has committed to destruction and reviving it would create a second owner
    // of storage that is already being torn down.
    //
    // CONTRACT: the counter lives inside the object, so the caller must
    // guarantee the storage stays allocated for the whole call - against an
    // unsynchronized final Release the compare-exchange itself reads freed
    // memory, and if the allocator has already recycled the storage it can
    // even succeed against a foreign object's bytes. Upgrade only under a lock
    // that the destructor acquires before the storage can be freed; the
    // document registry in SemanticUtils is the canonical pattern (~Document
    // takes the registry lock as its first statement, and every upgrade stays
    // inside that lock). Removing this precondition by pinning the storage
    // from the weak reference control block is tracked in
    // https://github.com/vanillapdf/vanillapdf/issues/505.
    bool TryAddRef() noexcept;

    virtual ~IUnknown() = 0;

    // Object diagnostics - thread-safe counters for tracking live objects
    static int64_t ActiveObjectCount() noexcept;
    static int64_t PeakObjectCount() noexcept;
    static int64_t TotalObjectsCreated() noexcept;
    static void ResetDiagnosticCounters() noexcept;

#if defined(VANILLAPDF_HAVE_MIMALLOC) || defined(VANILLAPDF_HAVE_FAULT_INJECTION)

    // Every reference counted object is allocated through pdf_new and released
    // through Release, both inside the library, so the allocator stays an
    // internal detail of this hierarchy. Replacing the global operator new
    // instead would also claim the allocations of the dependencies, and a
    // dependency in its own shared library hands out memory that mimalloc
    // does not own. For the same reason the Allocation fault point is here
    static void* operator new(std::size_t size);
    static void operator delete(void* address) noexcept;

#endif /* VANILLAPDF_HAVE_MIMALLOC || VANILLAPDF_HAVE_FAULT_INJECTION */

#if defined(VANILLAPDF_HAVE_FAULT_INJECTION) && defined(VANILLAPDF_HAVE_CRTDBG)

    // The operator new above hides the tracking form that pdf_new expands to
    // with the debug heap, so the hierarchy provides it as well. Mimalloc is
    // not involved, the build refuses to combine it with the debug heap
    static void* operator new(std::size_t size, int block_use, const char* file_name, int line_number);
    static void operator delete(void* address, int block_use, const char* file_name, int line_number) noexcept;

#endif /* VANILLAPDF_HAVE_FAULT_INJECTION && VANILLAPDF_HAVE_CRTDBG */

    // Since we moved IUnknown to virtual inheritance
    // we can no longer use:
    //T* converted = static_cast<T*>(this);
    // Therefore I have created new interface to
    // allow weak references to be counted

private:
    std::atomic<uint32_t> m_ref_counter;

    static std::atomic<int64_t> s_active_object_count;
    static std::atomic<int64_t> s_peak_object_count;
    static std::atomic<int64_t> s_total_objects_created;
};

template <typename T>
class IWeakReferenceable {
    // This class provides weak reference counter interface.
    // The only reason it is template is to avoid virtual
    // inheritance. There are many class hierachies, which
    // derive from this interface multiple times.
    // If I would have used virtual inheritance,
    // the method GetWeakReference could not have existed,
    // because it would not be able to verify the casted type
    // using static_cast - static_cast is prohibited on virtual
    // base classes.

    // The new solution creates additional weak_reference counter
    // for each inherited interface. It should be negligible overhead.
    // At the end of the day, all of the reference counters are
    // deactivated in the destructor.

public:
    IWeakReferenceable() noexcept = default;
    IWeakReferenceable(const IWeakReferenceable&) noexcept = default;
    IWeakReferenceable& operator= (const IWeakReferenceable&) noexcept = default;

    IWeakReferenceable(IWeakReferenceable&&) noexcept = default;
    IWeakReferenceable& operator= (IWeakReferenceable&&) noexcept = default;

    ~IWeakReferenceable() {
        if (m_weak_ref) {
            m_weak_ref->Deactivate();
        }
    }

    // GetWeakReference cannot be const, because
    // it creates WeakReferenceCounter on demand.
    // Otherwise WeakReferenceCounter would be allocated
    // in constructor even for objects
    // that do not have any weak references
    WeakReference<T> GetWeakReference() {
        return GetWeakReference<T>();
    }

    template <typename U>
    WeakReference<U> GetWeakReference() {
        if (!m_weak_ref) {
            m_weak_ref = std::make_shared<WeakReferenceCounter>();
        }

        T* converted = static_cast<U*>(this);
        if (converted == nullptr) {
            LOG_ERROR_AND_THROW(InvalidParameterException, "Pointer object was not set");
        }

        return WeakReference<T>(converted, m_weak_ref);
    }

private:
    std::shared_ptr<WeakReferenceCounter> m_weak_ref;
};

// The weak reference counter of IWeakReferenceable, held as a member instead
// of a base class. A class with many instances (syntax::Object) uses it to
// stay single inheritance: with MSVC a second base makes every dynamic_cast
// in that hierarchy about 4x slower (measurements in
// https://github.com/vanillapdf/vanillapdf/issues/630).
//
// syntax::Object moved from the IWeakReferenceable<Object> base to this member.
// Windows 11 x64, Intel Core i7-10700KF, MSVC 18, Release. The same
// vanillapdf.benchmark executable with the library DLL swapped,
// 3 alternating rounds of 5 repetitions, mean:
//
// | Benchmark                             | Base     | Member   | Diff   |
// |---------------------------------------|----------|----------|--------|
// | BaseFontRange_GetMappedValue          |   396 ns |   343 ns | -13.3% |
// | UnicodeCharacterMap_GetMappedValue    |   446 ns |   396 ns | -11.3% |
// | PageTreeSingleAccess/1450             |   529 ns |   483 ns |  -8.9% |
// | FieldTreeAppendRootChildren/5000      | 99.1 ms  | 90.8 ms  |  -8.4% |
// | PageTreeSequentialAccess/500          | 0.249 ms | 0.235 ms |  -5.9% |
// | TokenizerParse100Objects              |   165 us |   156 us |  -5.5% |
// | FileOpen/Memory_sample                |   267 us |   255 us |  -4.3% |
// | XrefFind/50                           |   127 ns |   123 ns |  -3.4% |
// | XrefContains/500                      |  7.52 ns |  7.90 ns |  +5.1% |
//
// The same DLL run against itself differs by up to 4%, and every other
// benchmark changed by less than that.
//
// XrefContains is not slower because of this change. Its code is byte-identical
// in both DLLs and only starts 16 to 32 bytes later. In the new position, the
// null check in Xref_Contains (a test and je pair) crosses a 32-byte boundary.
// The Intel JCC erratum microcode (Skylake to Comet Lake) does not keep such
// a jump in the decoded instruction cache. With both DLLs built with
// /QIntel-jcc-erratum, which keeps jumps off 32-byte boundaries,
// 6 alternating rounds of 10 repetitions, median:
//
// | Benchmark                             | Base     | Member   | Diff   |
// |---------------------------------------|----------|----------|--------|
// | XrefContains/50                       |  7.32 ns |  7.37 ns |  +0.6% |
// | XrefContains/500                      |  8.16 ns |  8.25 ns |  +1.1% |
// | XrefContains/5000                     | 13.13 ns | 13.07 ns |  -0.4% |
//
// With the padding the difference is within the noise. Any change that moves
// code can move a jump onto such a boundary, so a benchmark that changes by a
// few percent without a code change on its path is likely this effect.
// The library is not built with /QIntel-jcc-erratum. If this effect causes
// a measurable slowdown in real use, consider enabling it for release builds.
class WeakReferenceCounterHolder {
public:
    WeakReferenceCounterHolder() noexcept = default;
    WeakReferenceCounterHolder(const WeakReferenceCounterHolder&) noexcept = default;
    WeakReferenceCounterHolder& operator= (const WeakReferenceCounterHolder&) noexcept = default;

    WeakReferenceCounterHolder(WeakReferenceCounterHolder&&) noexcept = default;
    WeakReferenceCounterHolder& operator= (WeakReferenceCounterHolder&&) noexcept = default;

    ~WeakReferenceCounterHolder() {
        if (m_weak_ref) {
            m_weak_ref->Deactivate();
        }
    }

    // Created on demand, as in IWeakReferenceable
    std::shared_ptr<WeakReferenceCounter> GetCounter() {
        if (!m_weak_ref) {
            m_weak_ref = std::make_shared<WeakReferenceCounter>();
        }

        return m_weak_ref;
    }

private:
    std::shared_ptr<WeakReferenceCounter> m_weak_ref;
};

template<typename T>
class IUnknownDeleter {
public:
    static_assert(std::is_base_of<IUnknown, T>::value,
        "Only types derived from IUnknown are supported");

    void operator()(T* ptr) const noexcept {
        ptr->Release();
    }
};

template <typename T>
inline bool operator==(const WeakReference<T>& left, const WeakReference<T>& right) {
    return left.Identity(right);
}

template <typename T>
inline bool operator!=(const WeakReference<T>& left, const WeakReference<T>& right) {
    return !left.Identity(right);
}

} // vanillapdf

namespace std {

template <typename T>
struct hash<vanillapdf::WeakReference<T>> {
    size_t operator()(vanillapdf::WeakReference<T> value) const {
        return value.Hash();
    }
};

} // std

#endif /* _UNKNOWN_INTERFACE_H */
