#ifndef _SEMANTIC_UTILS_H
#define _SEMANTIC_UTILS_H

#include "semantics/utils/semantics_fwd.h"
#include "semantics/objects/document.h"

#include "syntax/objects/name_object.h"
#include "syntax/objects/dictionary_object.h"
#include "syntax/objects/indirect_reference_object.h"

#include <map>

namespace vanillapdf {
namespace semantics {

class SemanticUtils {
public:
    static Version GetVersionFromName(const syntax::NameObjectPtr& name);

    /**
     * @brief Find the parent dictionary of a field or a page tree node.
     *
     * Each /Parent shall be an indirect reference (Table 30, Table 220).
     * A direct dictionary in its place is a copy of the parent, not the parent
     * itself, so it is not followed. The parents found so far are recorded in
     * visited by their object number, so a /Parent chain that loops ends
     * instead of running forever.
     *
     * Returns false when /Parent is absent, is not an indirect reference,
     * or refers to a parent already in visited.
     */
    static bool TryGetParentDictionary(
        const syntax::DictionaryObjectPtr& current,
        std::map<syntax::IndirectReferenceId, bool>& visited,
        syntax::DictionaryObjectPtr& result);

    /**
     * @brief Resolve an inheritable attribute.
     *
     * Searches the dictionary itself, then walks its /Parent chain with
     * TryGetParentDictionary. Returns false when the key is present in none
     * of them.
     */
    static bool FindInheritedEntry(
        const syntax::DictionaryObjectPtr& dictionary,
        const syntax::NameObject& key,
        syntax::OutputObjectPtr& result);
    static bool HasMappedDocument(WeakReference<syntax::File> file);

    /**
     * @brief Atomically find and upgrade the document mapped to the given file.
     *
     * The lookup and the weak reference upgrade happen inside one registry
     * critical section. The upgrade must not escape it: ~Document acquires the
     * registry lock before its storage can be freed, so only an upgrade under
     * that lock is guaranteed to never touch deallocated memory (see the
     * contract on IUnknown::TryAddRef). Returns false when the file has no
     * mapping or the mapped document has already committed to destruction.
     */
    static bool TryGetMappedDocument(WeakReference<syntax::File> file, OutputDocumentPtr& result);

    static void AddDocumentMapping(WeakReference<syntax::File> file, WeakReference<Document> value);
    static void ReleaseMapping(WeakReference<syntax::File> file, const Document* owner);

    /**
     * @brief Atomically get existing or create new document for the given file.
     *
     * This method ensures thread-safe document creation by holding a lock
     * during the entire check-and-create operation, preventing race conditions
     * when multiple threads attempt to open the same file simultaneously.
     */
    static DocumentPtr GetOrCreateDocument(syntax::FilePtr file);
};

} // semantics
} // vanillapdf

#endif /* _SEMANTIC_UTILS_H */
