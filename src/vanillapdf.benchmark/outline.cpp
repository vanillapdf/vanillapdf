// Benchmark: reading the destination and the page index of every bookmark
//
// Covers the read of a document outline for a bookmarks pane: for each
// bookmark, OutlineItem_GetDestination, then PageTree_FindPageIndex on the
// page of the destination.
//
// outline-named-destinations.pdf: 500 pages in a nested page tree, 500
// bookmarks, each going to a named destination of a /Dests name tree with 10
// leaves of 50 names.
//
// Environment: Windows 11 x64, 16 CPUs @ 3792 MHz, MSVC 18, Release
// L1D 32 KiB, L2 256 KiB, L3 16 MiB, Google Benchmark v1.9.5
// Mean of 5 repetitions, one iteration = all 500 bookmarks.
//
// Baseline (main branch):
//
// | Benchmark                     | Time     | CPU      |
// |-------------------------------|----------|----------|
// | OutlineGetDestination_mean    |   199 ms |   190 ms |
// | OutlineFindPageIndex_mean     |   311 ms |   294 ms |
//
// Each named destination created a new name tree that read all keys of the
// /Dests tree into a map, and each FindPageIndex walked the page tree.
//
// After the change (the name tree goes down through /Limits to one leaf,
// FindPageIndex reads a page number map built with the page cache):
//
// | Benchmark                     | Time     | CPU      |
// |-------------------------------|----------|----------|
// | OutlineGetDestination_mean    |  15.9 ms |  14.6 ms |
// | OutlineFindPageIndex_mean     | 0.569 ms | 0.558 ms |
//
// Improvement: OutlineGetDestination ~12x, OutlineFindPageIndex ~550x.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/795

#include "benchmark.h"
#include "handle_guard.h"

#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Fixture helpers
// ---------------------------------------------------------------------------

static std::string OutlineTestFile(const char* name) {
    return std::string(VANILLAPDF_TEST_DIR) + "/" + name;
}

struct OutlineFixture {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> pages;
    std::vector<OutlineItemHandle*> items;

    ~OutlineFixture() {
        for (auto item : items) {
            OutlineItem_Release(item);
        }
    }

    bool Open(const char* filename) {
        auto path = OutlineTestFile(filename);
        if (File_Open(path.c_str(), file.out()) != VANILLAPDF_ERROR_SUCCESS) return false;
        if (File_Initialize(file) != VANILLAPDF_ERROR_SUCCESS) return false;
        if (Document_OpenFile(file, document.out()) != VANILLAPDF_ERROR_SUCCESS) return false;
        if (Document_GetCatalog(document, catalog.out()) != VANILLAPDF_ERROR_SUCCESS) return false;
        if (Catalog_GetPages(catalog, pages.out()) != VANILLAPDF_ERROR_SUCCESS) return false;

        HandleGuard<OutlineHandle, Outline_Release> outline;
        if (Catalog_GetOutlines(catalog, outline.out()) != VANILLAPDF_ERROR_SUCCESS) return false;

        OutlineItemHandle* item = nullptr;
        if (Outline_GetFirst(outline, &item) != VANILLAPDF_ERROR_SUCCESS) return false;

        while (item != nullptr) {
            items.push_back(item);

            OutlineItemHandle* next = nullptr;
            if (OutlineItem_GetNext(item, &next) != VANILLAPDF_ERROR_SUCCESS) {
                break;
            }

            item = next;
        }

        return true;
    }
};

// ---------------------------------------------------------------------------
// BM_OutlineGetDestination
//
// Resolves the destination of every bookmark. Each one is a named
// destination, looked up in the /Dests name tree.
// ---------------------------------------------------------------------------

static void BM_OutlineGetDestination(benchmark::State& state) {
    OutlineFixture fixture;
    if (!fixture.Open("outline-named-destinations.pdf")) {
        state.SkipWithError("Could not open outline-named-destinations.pdf");
        return;
    }

    for (auto _ : state) {
        for (auto item : fixture.items) {
            HandleGuard<DestinationHandle, Destination_Release> destination;
            OutlineItem_GetDestination(item, destination.out());
            benchmark::DoNotOptimize(destination.get());
        }
    }

    state.SetItemsProcessed(static_cast<int64_t>(state.iterations()) * static_cast<int64_t>(fixture.items.size()));
}

BENCHMARK(BM_OutlineGetDestination)
    ->Unit(benchmark::kMillisecond);

// ---------------------------------------------------------------------------
// BM_OutlineFindPageIndex
//
// Finds the page index of the page of every bookmark's destination. The
// pages are collected before the timed loop, so only PageTree_FindPageIndex
// is measured.
// ---------------------------------------------------------------------------

static void BM_OutlineFindPageIndex(benchmark::State& state) {
    OutlineFixture fixture;
    if (!fixture.Open("outline-named-destinations.pdf")) {
        state.SkipWithError("Could not open outline-named-destinations.pdf");
        return;
    }

    std::vector<ObjectHandle*> page_references;
    for (auto item : fixture.items) {
        HandleGuard<DestinationHandle, Destination_Release> destination;
        if (OutlineItem_GetDestination(item, destination.out()) != VANILLAPDF_ERROR_SUCCESS) {
            continue;
        }

        ObjectHandle* page_reference = nullptr;
        if (Destination_GetPageNumber(destination, &page_reference) != VANILLAPDF_ERROR_SUCCESS) {
            continue;
        }

        page_references.push_back(page_reference);
    }

    for (auto _ : state) {
        for (auto page_reference : page_references) {
            size_type page_index = 0;
            PageTree_FindPageIndex(fixture.pages, page_reference, &page_index);
            benchmark::DoNotOptimize(page_index);
        }
    }

    for (auto page_reference : page_references) {
        Object_Release(page_reference);
    }

    state.SetItemsProcessed(static_cast<int64_t>(state.iterations()) * static_cast<int64_t>(page_references.size()));
}

BENCHMARK(BM_OutlineFindPageIndex)
    ->Unit(benchmark::kMillisecond);
