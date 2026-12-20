#ifndef _DOCUMENT_H
#define _DOCUMENT_H

#include "semantics/utils/semantics_fwd.h"
#include "semantics/utils/document_encryption_settings.h"
#include "semantics/utils/document_signature_settings.h"

#include "semantics/objects/catalog.h"
#include "semantics/objects/digital_signature.h"
#include "semantics/objects/document_info.h"

#include "syntax/files/file.h"

#include "syntax/objects/array_object.h"
#include "syntax/objects/string_object.h"
#include "syntax/objects/dictionary_object.h"
#include "syntax/objects/name_object.h"

#include "utils/cached_value.h"

#include <string>

namespace vanillapdf {
namespace semantics {

class Document : public IUnknown, public IWeakReferenceable<Document> {
public:
    static DocumentPtr Open(const std::string& path);
    static DocumentPtr Open(const std::string& path, IOStrategy strategy);
    static DocumentPtr OpenFile(syntax::FilePtr holder);

    static DocumentPtr Create(const std::string& path);
    static DocumentPtr Create(const std::string& path, IOStrategy strategy);
    static DocumentPtr CreateFile(syntax::FilePtr holder);

    static syntax::ArrayObjectPtr<syntax::HexadecimalStringObjectPtr> GenerateDocumentId();

    ~Document();

    bool GetDocumentCatalog(OutputCatalogPtr& result) const;
    bool GetDocumentInfo(OutputDocumentInfoPtr& result) const;
    void SetDocumentInfo(DocumentInfoPtr value);

private:
    bool ResolveCatalog(OutputCatalogPtr& result) const;

public:

    void Save(const std::string& path);
    void Save(syntax::FilePtr destination);
    void SaveIncremental(const std::string& path);
    void SaveIncremental(syntax::FilePtr destination);

    syntax::FilePtr GetFile() const;

    void AppendDocument(DocumentPtr other);
    void AppendPage(DocumentPtr other, PageObjectPtr other_page);

    // Signs the document, creating an invisible signature field of its own on
    // the first page.
    //
    // A document opened from a file is signed as an incremental update, so the
    // signatures it already carries stay valid. A new document, a file that
    // was recovered, or a document whose encryption was changed has no
    // revision an update could be appended to and is written whole:
    // NotSupportedException when it already carries a signature.
    // NotSupportedException as well when the document is certified with a
    // signature that permits no changes.
    void Sign(syntax::FilePtr destination, DocumentSignatureSettingsPtr options);

    // Signs into a signature field the caller has already built and attached,
    // which is how a signature gets a visible appearance - the field carries
    // the widget annotation, its rectangle and its appearance stream.
    //
    // The field is named rather than passed, so that resolving it through this
    // document's field hierarchy is what establishes that it belongs here and
    // is reachable from the interactive form. The name is the fully qualified
    // one, in the form FieldTree::TryFindField takes.
    //
    // Written as an incremental update, the same way as Sign.
    //
    // ObjectMissingException when no field of that name exists,
    // InvalidParameterException when it is not a signature field or it is
    // signed already, and NotSupportedException when the document is written
    // whole and already carries a signature, or when it is certified with a
    // signature that permits no changes.
    // A failed attempt leaves the unfinished signature in the field, so the
    // document has to be opened again to retry.
    void SignField(syntax::FilePtr destination, std::string_view qualified_name, DocumentSignatureSettingsPtr options);

    void AddEncryption(DocumentEncryptionSettingsPtr settings);
    void RemoveEncryption();

    // The user access permissions of the encrypted file, see File::GetUserAccessPermissions
    DocumentEncryptionSettings::UserAccessPermissionFlags GetUserAccessPermissions() const;

private:
    syntax::FilePtr m_holder;

    CatalogPtr CreateCatalog();
    DocumentInfoPtr CreateDocumentInfo();
    PageTreePtr CreatePageTree(CatalogPtr catalog);
    NamedDestinationsPtr CreateNameDestinations(CatalogPtr catalog);
    NameDictionaryPtr CreateNameDictionary(CatalogPtr catalog);
    InteractiveFormPtr CreateAcroForm(CatalogPtr catalog);

    // Builds the signature dictionary and registers it. /ByteRange and
    // /Contents are left as placeholders that the signer overwrites while the
    // document is being written.
    syntax::DictionaryObjectPtr CreateSignatureDictionary(DocumentSignatureSettingsPtr options);

    // Marks the interactive form as carrying signatures
    void UpdateSignatureFlags(InteractiveFormPtr interactive_form);

    // A document written whole would lose the signatures it carries
    void EnsureSignaturesSurvive();

    // Whether the file has a revision an incremental update can be appended to,
    // with the encryption that the original bytes have
    bool HasOriginalRevision() const;

    // The access permissions of the certification signature of the document.
    // Returns false when the document has no certification signature.
    bool GetCertificationLevel(DigitalSignature::CertificationLevel& result);

    // Whether any signature field of the document carries a signature
    bool HasSignature();

    // Whether the signature field carries a signature
    bool IsFieldSigned(syntax::DictionaryObjectPtr field_dictionary);

    // Writes the document out, the signer filling the placeholders in passing
    void WriteSignedDocument(syntax::FilePtr destination, syntax::DictionaryObjectPtr signature_dictionary, DocumentSignatureSettingsPtr options);
    NameTreePtr<DestinationPtr> CreateStringDestinations(NameDictionaryPtr dictionary);

    void MergePageDestinations(DocumentPtr other, PageObjectPtr other_page, PageObjectPtr merged_page);
    void MergeNameDestinations(NamedDestinationsPtr destinations, PageObjectPtr other_page, PageObjectPtr merged_page);
    void MergeStringDestinations(NameTreePtr<DestinationPtr> destinations, PageObjectPtr other_page, PageObjectPtr merged_page);
    void AppendStringDestination(syntax::StringObjectPtr key, DestinationPtr value, PageObjectPtr other_page, PageObjectPtr merged_page);
    void AppendNameDestination(syntax::NameObjectPtr key, DestinationPtr value, PageObjectPtr other_page, PageObjectPtr merged_page);

    void FixDestinationPage(syntax::ObjectPtr cloned_page, PageObjectPtr other_page, PageObjectPtr merged_page);
    bool IsDestinationReferencingPage(DestinationPtr destination, PageObjectPtr page);

    void ForceObjectInitialization();
    void ForceObjectInitialization(syntax::ObjectPtr obj);

private:
    explicit Document(syntax::FilePtr holder);

    CachedValue<OutputCatalogPtr> m_catalog;

    friend class SemanticUtils;
};

} // semantics
} // vanillapdf

#endif /* _DOCUMENT_H */
