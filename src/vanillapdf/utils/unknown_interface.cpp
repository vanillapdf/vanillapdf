#include "precompiled.h"

#include "utils/unknown_interface.h"
#include "testing/fault_injection.h"

#include <algorithm>
#include <cassert>

#if defined(VANILLAPDF_HAVE_MIMALLOC)
    #include <mimalloc.h>
#endif

namespace vanillapdf {

std::atomic<int64_t> IUnknown::s_active_object_count = 0;
std::atomic<int64_t> IUnknown::s_peak_object_count = 0;
std::atomic<int64_t> IUnknown::s_total_objects_created = 0;

WeakReferenceCounter::WeakReferenceCounter() noexcept : m_active(true) {
}

bool WeakReferenceCounter::IsActive() const noexcept {
    return m_active.load();
}

void WeakReferenceCounter::Deactivate() noexcept {
    m_active = false;
}

IUnknown::~IUnknown() {
    s_active_object_count -= 1;
}

#if defined(VANILLAPDF_HAVE_MIMALLOC)

void* IUnknown::operator new(std::size_t size) {
    VANILLAPDF_FAULT_POINT(Allocation);

    auto address = mi_malloc(size);
    if (address == nullptr) {
        throw std::bad_alloc();
    }

    return address;
}

void IUnknown::operator delete(void* address) noexcept {
    mi_free(address);
}

#elif defined(VANILLAPDF_HAVE_FAULT_INJECTION)

void* IUnknown::operator new(std::size_t size) {
    VANILLAPDF_FAULT_POINT(Allocation);
    return ::operator new(size);
}

void IUnknown::operator delete(void* address) noexcept {
    ::operator delete(address);
}

#endif /* VANILLAPDF_HAVE_MIMALLOC */

#if defined(VANILLAPDF_HAVE_FAULT_INJECTION) && defined(VANILLAPDF_HAVE_CRTDBG)

void* IUnknown::operator new(std::size_t size, int block_use, const char* file_name, int line_number) {
    VANILLAPDF_FAULT_POINT(Allocation);
    return ::operator new(size, block_use, file_name, line_number);
}

void IUnknown::operator delete(void* address, int block_use, const char* file_name, int line_number) noexcept {
    ::operator delete(address, block_use, file_name, line_number);
}

#endif /* VANILLAPDF_HAVE_FAULT_INJECTION && VANILLAPDF_HAVE_CRTDBG */

IUnknown::IUnknown() noexcept : m_ref_counter(0) {
    auto current = ++s_active_object_count;
    s_total_objects_created += 1;

    // Update peak using compare-exchange loop
    auto peak = s_peak_object_count.load();
    while (current > peak && !s_peak_object_count.compare_exchange_weak(peak, current)) {
    }
}

IUnknown::IUnknown(const IUnknown&) noexcept : m_ref_counter(0) {
    auto current = ++s_active_object_count;
    s_total_objects_created += 1;

    auto peak = s_peak_object_count.load();
    while (current > peak && !s_peak_object_count.compare_exchange_weak(peak, current)) {
    }
}

IUnknown& IUnknown::operator= (const IUnknown&) noexcept {
    return *this;
}

uint32_t IUnknown::UseCount() const noexcept {
    return m_ref_counter.load();
}

void IUnknown::AddRef() noexcept {
    m_ref_counter++;
}

bool IUnknown::TryAddRef() noexcept {

    // "Increment, but only if not zero" is a conditional read-modify-write, and
    // compare_exchange is the only one the hardware offers - there is no atomic
    // increment-if-not-zero. The exchange fails when another thread modified the
    // counter in between, writing the value it observed back into current, so
    // the attempt is repeated against that fresh value. This is not a spin wait:
    // it re-runs only while the counter is actively being modified, and it stops
    // as soon as the object reaches zero and is therefore dead.
    auto current = m_ref_counter.load();

    while (current != 0) {
        if (m_ref_counter.compare_exchange_weak(current, current + 1)) {
            return true;
        }
    }

    return false;
}

void IUnknown::Release() noexcept {
    auto previous_count = m_ref_counter.fetch_sub(1);

    // Releasing an object with no references wraps the counter around, and the object leaks.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/724
    assert(previous_count != 0 && "Release of an object with no references");

    if (previous_count == 1) {
        delete this;
    }
}

int64_t IUnknown::ActiveObjectCount() noexcept {
    return s_active_object_count.load();
}

int64_t IUnknown::PeakObjectCount() noexcept {
    return s_peak_object_count.load();
}

int64_t IUnknown::TotalObjectsCreated() noexcept {
    return s_total_objects_created.load();
}

void IUnknown::ResetDiagnosticCounters() noexcept {
    auto current = s_active_object_count.load();
    s_peak_object_count.store(current);
    s_total_objects_created.store(current);
}

} // vanillapdf
