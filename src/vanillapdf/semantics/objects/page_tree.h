#ifndef _PAGE_TREE_H
#define _PAGE_TREE_H

#include "semantics/utils/semantics_fwd.h"

#include "semantics/objects/high_level_object.h"
#include "semantics/objects/page_tree_node.h"
#include "semantics/objects/page_object.h"

#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace vanillapdf {
namespace semantics {

class PageTree : public HighLevelObject<syntax::DictionaryObjectPtr> {
public:
    explicit PageTree(syntax::DictionaryObjectPtr root);

    types::size_type PageCount(void) const;
    PageObjectPtr Page(types::size_type page_number) const { return GetCachedPage(page_number); }
    PageObjectPtr operator[](types::size_type page_number) const { return GetCachedPage(page_number); }

    bool FindPageIndex(syntax::DictionaryObjectPtr page_dict, types::size_type& result) const;

    void Insert(PageObjectPtr object, types::size_type page_index);
    void Append(PageObjectPtr object);
    void Remove(types::size_type page_index);

    // Pre-warm the page cache completely. Call this on a background thread to
    // build the full flat page vector before interactive use begins.
    // Idempotent: calling it again after the cache is already warm is a no-op.
    void WarmPageCache() const;

private:
    // The Pages nodes a walk of the tree has reached, by their object identity,
    // the same way the field tree guards its /Kids walk
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/802
    using VisitedNodeMap = std::map<syntax::IndirectReferenceId, bool>;

    // Flat cache of page dictionary pointers in document order.
    // Built in full on first access (by GetCachedPage or WarmPageCache).
    // Cleared by Insert/Remove/Append so structural changes are reflected
    // on the next access. GetCachedPage constructs a PageObject on demand
    // from the cached dictionary pointer. Insert/Remove/Append hold the lock
    // for their whole body, so concurrent mutators serialize and a cache build
    // never observes a half-updated tree.
    mutable std::unique_ptr<std::recursive_mutex> m_cache_lock;
    mutable std::vector<syntax::DictionaryObjectPtr> m_page_cache;

    // The page number of each page dictionary, for FindPageIndex. Keyed by
    // the object instance, as the page tree compares pages. Built and
    // cleared together with m_page_cache.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/795
    using PageNumberMap = std::unordered_map<
        syntax::DictionaryObjectPtr,
        types::size_type,
        DeferredIdentityHash<syntax::DictionaryObject>,
        DeferredIdentityEqual<syntax::DictionaryObject>>;

    mutable PageNumberMap m_page_numbers;

    mutable bool m_cache_built = false;

    PageObjectPtr GetCachedPage(types::size_type page_number) const;
    void InvalidatePageCache();

    // Builds the page cache and the page numbers. Both are stored only when
    // the walk completes, so a walk that throws leaves no partial cache.
    void BuildPageCache() const;

    // Walks the page tree and returns the page dictionaries in document
    // order. Throws ParseException when a Pages node is reached twice.
    std::vector<syntax::DictionaryObjectPtr> CollectPages() const;

    // The page number of each page. A page listed twice keeps its first
    // page number.
    static PageNumberMap CreatePageNumbers(const std::vector<syntax::DictionaryObjectPtr>& pages);

    // Page numbers count leaf pages across the whole tree, while Kids arrays
    // are per node - the two only coincide on a completely flat tree. This
    // returns the node holding the given page and the position of the page
    // within its Kids array. Throws when the document has no such page.
    PageTreeNodePtr FindPageParent(types::size_type page_number, types::size_type& kid_index) const;
    bool FindPageParentInternal(PageTreeNodePtr node, types::size_type page_number, types::size_type& current_page_number, PageTreeNodePtr& parent_node, types::size_type& kid_index, VisitedNodeMap& visited) const;

    void UpdateKidsCount();

    static syntax::ArrayObjectPtr<syntax::IndirectReferenceObjectPtr> GetKidsInternal(syntax::DictionaryObjectPtr node_dictionary);
    static types::size_type UpdateKidsCount(PageNodeBasePtr node, VisitedNodeMap& visited);

    // Records the Pages node behind the /Kids entry kid_index of a node as
    // reached by a walk, by the reference of that entry. A node reached a
    // second time is in a cycle, or is shared by two parents: the page tree is
    // not a tree (ISO 32000-1, 7.7.3.2), and the walk stops with ParseException.
    //
    // The root is not marked: it is not reached through /Kids, and a cycle back
    // to it still repeats a /Kids reference on its way around.
    static void MarkKidVisited(syntax::DictionaryObjectPtr node_dictionary, types::size_type kid_index, VisitedNodeMap& visited);

};

} // semantics
} // vanillapdf

#endif /* _PAGE_TREE_H */
