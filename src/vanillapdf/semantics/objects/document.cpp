#include "precompiled.h"

#include "utils/library_info.h"
#include "utils/license_info.h"

#include "syntax/files/file_writer.h"
#include "syntax/objects/boolean_object.h"

#include "syntax/utils/name_constants.h"
#include "syntax/utils/serialization_override_object_attribute.h"

#include "semantics/objects/document.h"
#include "semantics/objects/field_tree.h"
#include "semantics/objects/fields.h"
#include "semantics/objects/page_contents.h"
#include "semantics/objects/annotations.h"
#include "semantics/objects/name_dictionary.h"

#include "syntax/exceptions/syntax_exceptions.h"

#include "semantics/utils/semantic_utils.h"

#include "utils/math_utils.h"
#include "utils/misc_utils.h"
#include "semantics/utils/document_signer.h"
#include "semantics/utils/document_encryption_settings.h"

#include <fmt/core.h>

namespace vanillapdf {
namespace semantics {

using namespace syntax;

DocumentPtr Document::Open(const std::string& path) {
    FilePtr file = File::Open(path);
    return OpenFile(file);
}

DocumentPtr Document::Open(const std::string& path, IOStrategy strategy) {
    FilePtr file = File::Open(path, strategy);
    return OpenFile(file);
}

DocumentPtr Document::OpenFile(syntax::FilePtr holder) {
    return SemanticUtils::GetOrCreateDocument(holder);
}

DocumentPtr Document::Create(const std::string& path) {
    FilePtr file = File::Create(path);
    return CreateFile(file);
}

DocumentPtr Document::Create(const std::string& path, IOStrategy strategy) {
    FilePtr file = File::Create(path, strategy);
    return CreateFile(file);
}

DocumentPtr Document::CreateFile(syntax::FilePtr holder) {

    if (SemanticUtils::HasMappedDocument(holder)) {
        auto log_scope = holder->GetFilenameString();

        LOG_ERROR_AND_THROW(InvalidParameterException, "Trying to create new document for file {}, but the file instance was already opened", log_scope);
    }

    HeaderPtr header = holder->GetHeader();
    header->SetVersion(Version::PDF17);

    XrefFreeEntryPtr initial_entry = XrefFreeEntry::Create(0, constant::MAX_GENERATION_NUMBER);

    XrefTablePtr xref_table;
    xref_table->Add(initial_entry);

    // Generate a unique document ID
    auto document_ids = GenerateDocumentId();

    // Insert the ID into the trailer dictionary
    auto trailer_dictionary = xref_table->GetTrailerDictionary();
    trailer_dictionary->Insert(constant::Name::ID, document_ids);

    XrefChainPtr chain = holder->GetXrefChain();
    chain->Append(xref_table);

    // Create an instace of the resulting document
    DocumentPtr document = DocumentPtr(pdf_new Document(holder));

    CatalogPtr catalog = document->CreateCatalog();
    PageTreePtr page_tree = catalog->CreatePages();

    // Create at least one empty page
    DictionaryObjectPtr new_page_dictionary;
    new_page_dictionary->Insert(constant::Name::Type, NameObject::CreateFromDecoded("Page"));

    // Page has to be an indirect object, as the page tree has only references to the pages
    auto entry = holder->AllocateNewEntry();
    entry->SetReference(new_page_dictionary);
    entry->SetInitialized();

    auto new_page = PageObject::Create(new_page_dictionary);

    // Insert into the page tree
    page_tree->Append(new_page);

    DocumentInfoPtr document_info = document->CreateDocumentInfo();

    auto producer_string = fmt::format("{} {}.{}.{}",
        LibraryInfo::Author(), LibraryInfo::MajorVersion(),
        LibraryInfo::MinorVersion(), LibraryInfo::PatchVersion());

    LiteralStringObjectPtr producer = LiteralStringObject::CreateFromDecoded(producer_string);
    document_info->SetProducer(producer);

    DatePtr creation_date = Date::GetCurrentDate();
    document_info->SetCreationDate(creation_date);

    return document;
}

ArrayObjectPtr<HexadecimalStringObjectPtr> Document::GenerateDocumentId() {

    // To help ensure the uniqueness of file identifiers, they should be computed by means of a message digest algorithm
    // such as MD5 (described in Internet RFC 1321, The MD5 Message-Digest Algorithm; see the Bibliography),
    // using the following information:
    //   - The current time
    //   - A string representation of the file's location, usually a pathname
    //   - The size of the file in bytes
    //   - The values of all entries in the file's document information dictionary(see 14.3.3, "Document Information Dictionary")

    // We are going to use random data as for example we don't know the path, neither file size.
    // The identifier only has to be unique, it is not a secret.
    BufferPtr document_id_value = MiscUtils::GenerateUniqueData(16);

    // An array of two byte-strings constituting a file identifier (see 14.4, "File Identifiers") for the file.
    // If there is an Encrypt entry this array and the two byte-strings shall be direct objects and shall be unencrypted.
    ArrayObjectPtr<HexadecimalStringObjectPtr> document_ids;
    document_ids->Append(HexadecimalStringObject::CreateFromDecoded(document_id_value));
    document_ids->Append(HexadecimalStringObject::CreateFromDecoded(document_id_value));

    return document_ids;
}

Document::Document(syntax::FilePtr holder) : m_holder(holder) {
    SemanticUtils::AddDocumentMapping(m_holder, GetWeakReference<Document>());

    m_holder->Initialize();
}

syntax::FilePtr Document::GetFile() const {
    return m_holder;
}

Document::~Document() {

    // This has to stay the first statement. It takes the registry lock, which
    // is what stops GetOrCreateDocument from freeing this instance underneath
    // an upgrade that is already inspecting it.
    SemanticUtils::ReleaseMapping(m_holder, this);
}

bool Document::GetDocumentCatalog(OutputCatalogPtr& result) const {
    return m_catalog.GetOrCreate(result, this, &Document::ResolveCatalog);
}

bool Document::ResolveCatalog(OutputCatalogPtr& result) const {
    auto chain = m_holder->GetXrefChain();
    if (chain->Empty()) {
        return false;
    }

    auto xref = chain->Begin()->Value();
    auto dictionary = xref->GetTrailerDictionary();

    if (!dictionary->Contains(constant::Name::Root)) {
        return false;
    }

    auto root = dictionary->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Root);
    result = make_deferred<Catalog>(root);
    return true;
}

bool Document::GetDocumentInfo(OutputDocumentInfoPtr& result) const {
    auto chain = m_holder->GetXrefChain();
    auto xref = chain->Begin()->Value();
    auto dictionary = xref->GetTrailerDictionary();

    if (!dictionary->Contains(constant::Name::Info)) {
        return false;
    }

    auto info = dictionary->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Info);
    result = make_deferred<DocumentInfo>(info);
    return true;
}

void Document::Save(const std::string& path) {
    FilePtr destination = File::Create(path);
    Save(destination);
}

void Document::Save(syntax::FilePtr destination) {
    FileWriter writer;
    writer.Write(m_holder, destination);
}

void Document::SaveIncremental(const std::string& path) {
    FilePtr destination = File::Create(path);
    SaveIncremental(destination);
}

void Document::SaveIncremental(syntax::FilePtr destination) {
    FileWriter writer;
    writer.WriteIncremental(m_holder, destination);
}

CatalogPtr Document::CreateCatalog() {
    auto chain = m_holder->GetXrefChain();
    auto entry = m_holder->AllocateNewEntry();

    DictionaryObjectPtr raw_dictionary;

    NameObjectPtr catalog = make_deferred<NameObject>(constant::Name::Catalog);
    raw_dictionary->Insert(constant::Name::Type, catalog);

    raw_dictionary->SetFile(m_holder);
    raw_dictionary->SetInitialized();
    entry->SetReference(raw_dictionary);
    entry->SetInitialized();

    auto xref = chain->Begin()->Value();
    auto trailer_dictionary = xref->GetTrailerDictionary();

    IndirectReferenceObjectPtr ref = make_deferred<IndirectReferenceObject>(raw_dictionary);
    trailer_dictionary->Insert(constant::Name::Root, ref);

    return make_deferred<Catalog>(raw_dictionary);
}

void Document::SetDocumentInfo(DocumentInfoPtr value) {
    auto chain = m_holder->GetXrefChain();
    auto xref = chain->Begin()->Value();
    auto trailer_dictionary = xref->GetTrailerDictionary();

    // The information dictionary is an indirect object,
    // so the trailer stores a reference to it
    auto info_object = value->GetObject();
    IndirectReferenceObjectPtr reference = make_deferred<IndirectReferenceObject>(info_object);

    trailer_dictionary->Insert(constant::Name::Info, reference, true);
}

DocumentInfoPtr Document::CreateDocumentInfo() {
    auto chain = m_holder->GetXrefChain();
    auto entry = m_holder->AllocateNewEntry();

    DictionaryObjectPtr raw_dictionary;
    raw_dictionary->SetFile(m_holder);
    raw_dictionary->SetInitialized();
    entry->SetReference(raw_dictionary);
    entry->SetInitialized();

    auto xref = chain->Begin()->Value();
    auto trailer_dictionary = xref->GetTrailerDictionary();

    IndirectReferenceObjectPtr ref = make_deferred<IndirectReferenceObject>(raw_dictionary);
    trailer_dictionary->Insert(constant::Name::Info, ref);

    return make_deferred<DocumentInfo>(raw_dictionary);
}

PageTreePtr Document::CreatePageTree(CatalogPtr catalog) {
    auto entry = m_holder->AllocateNewEntry();

    DictionaryObjectPtr raw_dictionary;
    raw_dictionary->SetFile(m_holder);
    raw_dictionary->SetInitialized();
    entry->SetReference(raw_dictionary);
    entry->SetInitialized();

    auto raw_catalog = catalog->GetObject();

    IndirectReferenceObjectPtr ref = make_deferred<IndirectReferenceObject>(raw_dictionary);
    raw_catalog->Insert(constant::Name::Pages, ref);

    return make_deferred<PageTree>(raw_dictionary);
}

NamedDestinationsPtr Document::CreateNameDestinations(CatalogPtr catalog) {
    auto entry = m_holder->AllocateNewEntry();

    DictionaryObjectPtr raw_dictionary;
    raw_dictionary->SetFile(m_holder);
    raw_dictionary->SetInitialized();
    entry->SetReference(raw_dictionary);
    entry->SetInitialized();

    auto raw_catalog = catalog->GetObject();

    IndirectReferenceObjectPtr ref = make_deferred<IndirectReferenceObject>(raw_dictionary);
    raw_catalog->Insert(constant::Name::Dests, ref);

    return make_deferred_container<NamedDestinations>(raw_dictionary);
}

NameDictionaryPtr Document::CreateNameDictionary(CatalogPtr catalog) {
    auto entry = m_holder->AllocateNewEntry();

    DictionaryObjectPtr raw_dictionary;
    raw_dictionary->SetFile(m_holder);
    raw_dictionary->SetInitialized();
    entry->SetReference(raw_dictionary);
    entry->SetInitialized();

    auto raw_catalog = catalog->GetObject();

    IndirectReferenceObjectPtr ref = make_deferred<IndirectReferenceObject>(raw_dictionary);
    raw_catalog->Insert(constant::Name::Names, ref);

    return make_deferred<NameDictionary>(raw_dictionary);
}

InteractiveFormPtr Document::CreateAcroForm(CatalogPtr catalog) {
    auto created_form = InteractiveForm::Create(m_holder);
    catalog->SetAcroForm(created_form);
    return created_form;
}

NameTreePtr<DestinationPtr> Document::CreateStringDestinations(NameDictionaryPtr dictionary) {
    auto entry = m_holder->AllocateNewEntry();

    DictionaryObjectPtr raw_dictionary;
    raw_dictionary->SetFile(m_holder);
    raw_dictionary->SetInitialized();
    entry->SetReference(raw_dictionary);
    entry->SetInitialized();

    auto name_dictionary = dictionary->GetObject();

    IndirectReferenceObjectPtr ref = make_deferred<IndirectReferenceObject>(raw_dictionary);
    name_dictionary->Insert(constant::Name::Dests, ref);

    OutputNameTreePtr<DestinationPtr> result;
    auto found_destinations = dictionary->Dests(result);
    assert(found_destinations); UNUSED(found_destinations);

    return result;
}

void Document::FixDestinationPage(ObjectPtr cloned_page, PageObjectPtr other_page, PageObjectPtr merged_page) {
    auto other_destination_obj = other_page->GetObject();
    auto other_weak_file = other_destination_obj->GetFile();

    // Other file should not be 
    if (other_weak_file.IsActive() && other_weak_file.IsEmpty()) {
        auto other_file = other_weak_file.GetReference();

        // We should not fix page from the source document
        // Probably just return, instead of searching for references?
        assert(other_file.get() != m_holder.get());
    }

    assert(ObjectUtils::IsType<IndirectReferenceObjectPtr>(cloned_page)
        || ObjectUtils::IsType<IntegerObjectPtr>(cloned_page));
    if (!ObjectUtils::IsType<IndirectReferenceObjectPtr>(cloned_page)
        && !ObjectUtils::IsType<IntegerObjectPtr>(cloned_page)) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Cloned page shall be an IndirectReference or an Integer, but is {}", Object::TypeName(cloned_page->GetObjectType()));
    }

    OutputCatalogPtr original_catalog;
    bool has_original_catalog = GetDocumentCatalog(original_catalog);
    if (!has_original_catalog) {
        assert(!"TODO");
    }

    OutputPageTreePtr original_pages;
    bool has_original_pages = original_catalog->Pages(original_pages);
    if (!has_original_pages) {
        assert(!"TODO");
    }

    auto original_page_count = original_pages->PageCount();

    if (ObjectUtils::IsType<IndirectReferenceObjectPtr>(cloned_page)) {
        auto cloned_page_reference = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(cloned_page);

        auto merged_page_object = merged_page->GetObject();
        cloned_page_reference->SetReferencedObject(merged_page_object);
    }

    if (ObjectUtils::IsType<IntegerObjectPtr>(cloned_page)) {
        auto cloned_page_index = ObjectUtils::ConvertTo<IntegerObjectPtr>(cloned_page);
        auto merged_page_object = merged_page->GetObject();

        // Find matching object for the other file and fix
        for (decltype(original_page_count) k = 0; k < original_page_count; ++k) {
            auto orignal_page = original_pages->Page(k + 1);
            auto orignal_page_obj = original_pages->GetObject();

            // Search for merged page index
            if (orignal_page_obj->GetObjectNumber() != merged_page_object->GetObjectNumber()
                || orignal_page_obj->GetGenerationNumber() != merged_page_object->GetGenerationNumber()) {
                continue;
            }

            // Update the destination reference
            cloned_page_index->SetValue(k + 1);
        }
    }
}

void Document::AppendDocument(DocumentPtr other) {

    // All strings and streams needs to be initialized before cloning
    other->ForceObjectInitialization();

    OutputCatalogPtr other_catalog;
    bool has_other_catalog = other->GetDocumentCatalog(other_catalog);
    if (!has_other_catalog) {
        return;
    }

    OutputPageTreePtr other_pages;
    bool has_other_pages = other_catalog->Pages(other_pages);
    if (!has_other_pages) {
        return;
    }

    auto other_page_count = other_pages->PageCount();

    for (decltype(other_page_count) i = 0; i < other_page_count; ++i) {
        auto other_page = other_pages->Page(i + 1);

        // Append new page
        AppendPage(other, other_page);
    }
}

bool Document::IsDestinationReferencingPage(DestinationPtr destination, PageObjectPtr page) {
    auto destination_page_object = destination->GetPage();
    auto other_page_dictionary = page->GetObject();

    assert(ObjectUtils::IsType<IndirectReferenceObjectPtr>(destination_page_object)
        || ObjectUtils::IsType<IntegerObjectPtr>(destination_page_object));
    if (!ObjectUtils::IsType<IndirectReferenceObjectPtr>(destination_page_object)
        && !ObjectUtils::IsType<IntegerObjectPtr>(destination_page_object)) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Destination page shall be an IndirectReference or an Integer, but is {}", Object::TypeName(destination_page_object->GetObjectType()));
    }

    if (ObjectUtils::IsType<IndirectReferenceObjectPtr>(destination_page_object)) {
        auto cloned_page_reference = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(destination_page_object);
        auto destination_page_dictionary = cloned_page_reference->GetReferencedObjectAs<DictionaryObjectPtr>();

        if (!destination_page_dictionary->Identity(other_page_dictionary)) {
            return false;
        }

        return true;
    }

    if (ObjectUtils::IsType<IntegerObjectPtr>(destination_page_object)) {
        auto cloned_page_index = ObjectUtils::ConvertTo<IntegerObjectPtr>(destination_page_object);

        auto other_root_node = page->GetPageRoot();
        auto other_root_node_obj = other_root_node->GetObject();
        auto other_pages = make_deferred<PageTree>(other_root_node_obj);

        auto index_converted = cloned_page_index->SafeConvert<types::size_type>();
        auto check_page = other_pages->Page(index_converted);
        auto check_page_object = check_page->GetObject();

        if (!check_page_object->Identity(other_page_dictionary)) {
            return false;
        }

        return true;
    }

    // We should not reach this point
    // In case the object is neither reference nor integer
    // we close with an exception. The other cases are
    // treate separately.
    assert(!"I believe this code should not happen");
    return false;
}

void Document::MergeNameDestinations(NamedDestinationsPtr destinations, PageObjectPtr other_page, PageObjectPtr merged_page) {
    for (auto destination : destinations) {
        auto destination_name = destination.first;
        auto destination_value = destination.second;

        if (!IsDestinationReferencingPage(destination_value, other_page)) {
            continue;
        }

        AppendNameDestination(destination_name, destination_value, other_page, merged_page);
    }
}

void Document::MergeStringDestinations(NameTreePtr<DestinationPtr> destinations, PageObjectPtr other_page, PageObjectPtr merged_page) {
    for (auto destination : destinations) {
        auto destination_key = destination.first;
        auto destination_value = destination.second;

        if (!IsDestinationReferencingPage(destination_value, other_page)) {
            continue;
        }

        AppendStringDestination(destination_key, destination_value, other_page, merged_page);
    }
}

void Document::AppendStringDestination(StringObjectPtr key, DestinationPtr value, PageObjectPtr other_page, PageObjectPtr merged_page) {
    OutputCatalogPtr original_catalog;
    bool has_original_catalog = GetDocumentCatalog(original_catalog);
    if (!has_original_catalog) {
        original_catalog = CreateCatalog();
        assert(!original_catalog.empty() && "CreateCatalog returned empty result");
    }

    OutputNameDictionaryPtr original_name_dictionary;
    bool has_original_name_dictionary = original_catalog->Names(original_name_dictionary);

    if (!has_original_name_dictionary) {
        original_name_dictionary = CreateNameDictionary(original_catalog);
        assert(!original_name_dictionary.empty() && "CreateNameDictionary returned empty result");
    }

    OutputNameTreePtr<DestinationPtr> original_string_destinations;
    bool original_has_string_destinations = original_name_dictionary->Dests(original_string_destinations);
    if (!original_has_string_destinations) {
        original_string_destinations = CreateStringDestinations(original_name_dictionary);
        assert(!original_string_destinations.empty() && "CreateNameTreeDestinations returned empty result");
    }

    // Check for name conflicts
    if (original_string_destinations->Contains(key)) {
        LOG_ERROR_AND_THROW(NotSupportedException, "Merge of conflicting names is not yet supported");
    }

    // Derefence destination in case it is indirect reference
    auto value_object = value->GetObject();
    if (ObjectUtils::IsType<IndirectReferenceObjectPtr>(value_object)) {
        auto destination_reference = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(value_object);
        value_object = destination_reference->GetReferencedObjectAs<ContainableObjectPtr>();
    }

    // Create only shallow copies
    auto cloned_destination_obj = m_holder->ShallowCopyObject(value_object);
    auto cloned_destination = DestinationBase::CreateFromObject(cloned_destination_obj);
    auto cloned_destination_page = cloned_destination->GetPage();

    FixDestinationPage(cloned_destination_page, other_page, merged_page);

    original_string_destinations->Insert(key, cloned_destination);
}

void Document::AppendNameDestination(NameObjectPtr key, DestinationPtr value, PageObjectPtr other_page, PageObjectPtr merged_page) {
    OutputCatalogPtr original_catalog;
    bool has_catalog = GetDocumentCatalog(original_catalog);
    if (!has_catalog) {
        original_catalog = CreateCatalog();
        assert(!original_catalog.empty() && "CreateCatalog returned empty result");
    }

    OutputNamedDestinationsPtr original_destinations;
    bool has_original_destinations = original_catalog->Destinations(original_destinations);

    // Create missing destination objects
    if (!has_original_destinations) {
        original_destinations = CreateNameDestinations(original_catalog);
        assert(!original_destinations.empty() && "CreateNamedDestinations returned empty result");
    }

    // Check for name conflicts
    if (original_destinations->Contains(key)) {
        LOG_ERROR_AND_THROW(NotSupportedException, "Merge of conflicting names is not yet supported");
    }

    // Derefence destination in case it is indirect reference
    auto value_object = value->GetObject();
    if (ObjectUtils::IsType<IndirectReferenceObjectPtr>(value_object)) {
        auto destination_reference = ObjectUtils::ConvertTo<IndirectReferenceObjectPtr>(value_object);
        value_object = destination_reference->GetReferencedObjectAs<ContainableObjectPtr>();
    }

    // Create only shallow copies
    auto cloned_destination_obj = m_holder->ShallowCopyObject(value_object);
    auto cloned_destination = DestinationBase::CreateFromObject(cloned_destination_obj);
    auto cloned_destination_page = cloned_destination->GetPage();

    FixDestinationPage(cloned_destination_page, other_page, merged_page);

    original_destinations->Insert(key, cloned_destination);
}

void Document::AppendPage(DocumentPtr other, PageObjectPtr other_page) {
    OutputCatalogPtr original_catalog;
    bool has_catalog = GetDocumentCatalog(original_catalog);
    if (!has_catalog) {
        original_catalog = CreateCatalog();
        assert(!original_catalog.empty() && "CreateCatalog returned empty result");
    }

    OutputPageTreePtr original_pages;
    bool has_pages = original_catalog->Pages(original_pages);
    if (!has_pages) {
        original_pages = CreatePageTree(original_catalog);
        assert(!original_pages.empty() && "CreatePageTree returned empty result");
    }

    auto page_object = other_page->GetObject();

    // Optimization
    // The page object contains the reference to his parent - page tree
    // By calling deep copy we copy all pages, becauce of the parent reference
    // The trick is to remove parent before deep copy
    if (page_object->Contains(constant::Name::Parent)) {
        bool removed = page_object->Remove(constant::Name::Parent);
        assert(removed && "Could not remove parent"); UNUSED(removed);
    }

    auto new_objects = m_holder->DeepCopyObject(page_object);
    auto new_page_object = new_objects[0];

    assert(ObjectUtils::IsType<DictionaryObjectPtr>(new_page_object) && "Page object is not dictionary");
    if (!ObjectUtils::IsType<DictionaryObjectPtr>(new_page_object)) {
        LOG_ERROR_AND_THROW(syntax::ObjectMissingException, "Cloned page object is not dictionary");
    }

    DictionaryObjectPtr new_dictionary = ObjectUtils::ConvertTo<DictionaryObjectPtr>(new_page_object);
    PageObjectPtr new_page = make_deferred<PageObject>(new_dictionary);

    // Insert into our page tree
    // The parent we removed in optimization will be set inside
    original_pages->Append(new_page);

    MergePageDestinations(other, other_page, new_page);
}

void Document::MergePageDestinations(DocumentPtr other, PageObjectPtr other_page, PageObjectPtr merged_page) {
    OutputCatalogPtr other_catalog;
    bool has_other_catalog = other->GetDocumentCatalog(other_catalog);
    if (!has_other_catalog) {
        return;
    }

    OutputNamedDestinationsPtr other_destinations;
    OutputNameDictionaryPtr other_name_dictionary;

    bool has_other_destinations = other_catalog->Destinations(other_destinations);
    bool has_other_name_dictionary = other_catalog->Names(other_name_dictionary);

    if (has_other_destinations) {
        MergeNameDestinations(other_destinations, other_page, merged_page);
    }

    if (has_other_name_dictionary) {
        OutputNameTreePtr<DestinationPtr> other_string_destinations;
        bool other_has_string_destinations = other_name_dictionary->Dests(other_string_destinations);
        if (other_has_string_destinations) {
            MergeStringDestinations(other_string_destinations, other_page, merged_page);
        }
    }
}

syntax::DictionaryObjectPtr Document::CreateSignatureDictionary(DocumentSignatureSettingsPtr options) {

    OutputPointer<ISigningKeyPtr> key;
    OutputPointer<syntax::HexadecimalStringObjectPtr> certificate;
    OutputPointer<syntax::LiteralStringObjectPtr> name;
    OutputPointer<syntax::LiteralStringObjectPtr> location;
    OutputPointer<syntax::LiteralStringObjectPtr> reason;
    OutputPointer<DatePtr> signing_time;

    bool has_key = options->GetSigningKey(key);
    bool has_time = options->GetSigningTime(signing_time);
    bool has_certificate = options->GetCertificate(certificate);
    bool has_name = options->GetName(name);
    bool has_location = options->GetLocation(location);
    bool has_reason = options->GetReason(reason);

    if (!has_key) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Signing key is not set");
    }

    // Create new signature dictionary
    DictionaryObjectPtr signature_dictionary;
    signature_dictionary->Insert(constant::Name::Type, NameObject::CreateFromDecoded("Sig"));

    if (has_certificate) {
        signature_dictionary->Insert(constant::Name::Cert, *certificate);
    }

    if (has_name) {
        signature_dictionary->Insert(constant::Name::Name, *name);
    }

    if (has_location) {
        signature_dictionary->Insert(constant::Name::Location, *location);
    }

    if (has_reason) {
        signature_dictionary->Insert(constant::Name::Reason, *reason);
    }

    if (has_time) {
        signature_dictionary->Insert(constant::Name::M, signing_time->GetObject());
    }

    // The settings may be reused for another signature, so the dictionary gets its own copy
    signature_dictionary->Insert(constant::Name::Filter, constant::Name::AdobePPKLite.Clone());
    signature_dictionary->Insert(constant::Name::SubFilter, options->GetSubFilter()->Clone());

    // TODO hardcoded value
    std::string byte_range_value(100, ' ');
    SerializationOverrideAttributePtr byte_range_attribute = make_deferred<SerializationOverrideAttribute>(byte_range_value);

    // Leave byte ranges empty for now
    ArrayObjectPtr<IntegerObjectPtr> byte_ranges;
    byte_ranges->AddAttribute(byte_range_attribute);

    // The placeholder lies inside the signed range, so its size is fixed here
    // rather than measured afterwards. The signature is serialized as a
    // hexadecimal string, hence two characters per byte plus the delimiters.
    auto reserved_signature_size = options->GetReservedSignatureSize();
    auto reserved_hex_size = SafeAddition<types::size_type>(reserved_signature_size, reserved_signature_size);
    auto contents_placeholder_size = SafeAddition<types::size_type>(reserved_hex_size, 2);

    std::string contents_value(contents_placeholder_size, ' ');
    SerializationOverrideAttributePtr contents_attribute = make_deferred<SerializationOverrideAttribute>(contents_value);
    HexadecimalStringObjectPtr signature_contents = make_deferred<HexadecimalStringObject>();
    signature_contents->AddAttribute(contents_attribute);

    signature_dictionary->Insert(constant::Name::ByteRange, byte_ranges);
    signature_dictionary->Insert(constant::Name::Contents, signature_contents);

    auto dictionary_entry = m_holder->AllocateNewEntry();
    dictionary_entry->SetReference(signature_dictionary);
    dictionary_entry->SetFile(m_holder);
    dictionary_entry->SetInitialized();

    return signature_dictionary;
}

void Document::UpdateSignatureFlags(InteractiveFormPtr interactive_form) {
    auto signature_flags = interactive_form->CreateSignatureFlags();
    signature_flags->SetSignaturesExist(true);
    signature_flags->SetAppendOnly(true);
}

void Document::EnsureSignaturesSurvive() {

    // A certification signature that permits no changes is broken by any
    // later revision, an incremental update too (12.8.2.2)
    auto certification_level = DigitalSignature::CertificationLevel::Undefined;
    bool is_certified = GetCertificationLevel(certification_level);
    if (is_certified && certification_level == DigitalSignature::CertificationLevel::NoChanges) {
        LOG_ERROR_AND_THROW(NotSupportedException, "The document is certified with a signature that permits no changes");
    }

    // An incremental update keeps the signed bytes unchanged
    bool has_original_revision = HasOriginalRevision();
    if (has_original_revision) {
        return;
    }

    bool has_signature = HasSignature();
    if (has_signature) {
        LOG_ERROR_AND_THROW(NotSupportedException, "The document already carries a signature, but it has no revision an incremental update could be appended to");
    }
}

bool Document::HasOriginalRevision() const {

    // A recovered file has no cross-reference section /Prev could refer to
    bool is_recovered = m_holder->IsRecovered();
    if (is_recovered) {
        return false;
    }

    // The original bytes keep their encryption, so an update cannot change it
    bool is_encryption_dirty = m_holder->IsEncryptionDirty();
    if (is_encryption_dirty) {
        return false;
    }

    auto chain = m_holder->GetXrefChain();
    if (chain->Empty()) {
        return false;
    }

    // A new document has its section only in memory, without an offset in the file
    auto newest_xref = chain->Begin()->Value();
    auto newest_offset = newest_xref->GetOffset();
    return (newest_offset != constant::BAD_OFFSET);
}

bool Document::GetCertificationLevel(DigitalSignature::CertificationLevel& result) {

    OutputCatalogPtr catalog;
    if (!GetDocumentCatalog(catalog)) {
        return false;
    }

    OuputDigitalSignaturePtr certification_signature;
    if (!catalog->GetCertificationSignature(certification_signature)) {
        return false;
    }

    return certification_signature->GetCertificationLevel(result);
}

bool Document::HasSignature() {

    OutputCatalogPtr catalog;
    if (!GetDocumentCatalog(catalog)) {
        return false;
    }

    OuputInteractiveFormPtr interactive_form;
    if (!catalog->AcroForm(interactive_form)) {
        return false;
    }

    OutputFieldTreePtr field_tree;
    if (!interactive_form->GetFieldTree(field_tree)) {
        return false;
    }

    auto field_count = field_tree->GetFieldCount();
    for (types::size_type index = 0; index < field_count; ++index) {
        auto field = field_tree->GetField(index);
        if (field->GetFieldType() != Field::Type::Signature) {
            continue;
        }

        auto field_dictionary = field->GetObject();
        bool is_field_signed = IsFieldSigned(field_dictionary);
        if (is_field_signed) {
            return true;
        }
    }

    return false;
}

bool Document::IsFieldSigned(syntax::DictionaryObjectPtr field_dictionary) {
    if (!field_dictionary->Contains(constant::Name::V)) {
        return false;
    }

    auto signature_value = field_dictionary->Find(constant::Name::V);
    bool is_null = syntax::ObjectUtils::IsType<syntax::NullObjectPtr>(signature_value);
    return !is_null;
}

void Document::WriteSignedDocument(FilePtr destination, syntax::DictionaryObjectPtr signature_dictionary, DocumentSignatureSettingsPtr options) {

    OutputPointer<ISigningKeyPtr> key;
    bool has_key = options->GetSigningKey(key);
    if (!has_key) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Signing key is not set");
    }

    auto digest = options->GetDigest();

    // TODO:
    // Move the signature creation logic to new callback IFileWriterObserver::OnAfterXrefClone
    // The reason for this is to allow subsequent signing of the same document in case error occurs

    DocumentSignerPtr signer = make_deferred<DocumentSigner>(key, digest, signature_dictionary);

    FileWriter writer;
    writer.Subscribe(signer);

    // An incremental update keeps the signed bytes of earlier signatures unchanged (12.8.1)
    bool has_original_revision = HasOriginalRevision();
    if (has_original_revision) {
        writer.WriteIncremental(m_holder, destination);
        return;
    }

    // Without an original revision the document is written whole.
    // Sign and SignField refuse that for a document carrying a signature.
    writer.Write(m_holder, destination);
}

void Document::Sign(FilePtr destination, DocumentSignatureSettingsPtr options) {

    // Checked before the document is changed
    EnsureSignaturesSurvive();

    auto signature_dictionary = CreateSignatureDictionary(options);

    // Create signature annotation
    OutputCatalogPtr catalog;
    bool has_catalog = GetDocumentCatalog(catalog);
    if (!has_catalog) {
        catalog = CreateCatalog();
        assert(!catalog.empty() && "CreateCatalog returned empty result");
    }

    OutputPageTreePtr page_tree;
    bool has_pages = catalog->Pages(page_tree);
    if (!has_pages) {
        LOG_ERROR_AND_THROW(syntax::ObjectMissingException, "Cannot sign document without pages");
    }

    auto page_count = page_tree->PageCount();
    if (page_count == 0) {
        LOG_ERROR_AND_THROW(syntax::ObjectMissingException, "Cannot sign document without pages");
    }

    auto first_page = page_tree->Page(1);
    auto first_page_object = first_page->GetObject();

    if (!first_page_object->Contains(constant::Name::Annots)) {
        MixedArrayObjectPtr first_page_annotations;
        first_page_object->Insert(constant::Name::Annots, first_page_annotations);
    }

    auto first_page_annotations = first_page_object->FindAs<syntax::MixedArrayObjectPtr>(constant::Name::Annots);

    MixedArrayObjectPtr annotation_rectangle;
    annotation_rectangle->Append(make_deferred<IntegerObject>(0));
    annotation_rectangle->Append(make_deferred<IntegerObject>(0));
    annotation_rectangle->Append(make_deferred<IntegerObject>(0));
    annotation_rectangle->Append(make_deferred<IntegerObject>(0));

    DictionaryObjectPtr signature_annotation;
    signature_annotation->Insert(constant::Name::Type, NameObject::CreateFromDecoded("Annot"));
    signature_annotation->Insert(constant::Name::Subtype, NameObject::CreateFromDecoded("Widget"));
    signature_annotation->Insert(constant::Name::Rect, annotation_rectangle);

    auto first_page_reference = make_deferred<syntax::IndirectReferenceObject>(first_page_object);
    signature_annotation->Insert(constant::Name::P, first_page_reference);

    auto annotation_entry = m_holder->AllocateNewEntry();
    annotation_entry->SetReference(signature_annotation);
    annotation_entry->SetFile(m_holder);
    annotation_entry->SetInitialized();

    auto signature_annotation_reference = make_deferred<syntax::IndirectReferenceObject>(signature_annotation);
    first_page_annotations->Append(signature_annotation_reference);

    // Create new signature field
    signature_annotation->Insert(constant::Name::FT, NameObject::CreateFromDecoded("Sig"));

    auto signature_dictionary_reference = make_deferred<syntax::IndirectReferenceObject>(signature_dictionary);
    signature_annotation->Insert(constant::Name::V, signature_dictionary_reference);

    OuputInteractiveFormPtr interactive_form;
    if (!catalog->AcroForm(interactive_form)) {
        interactive_form = CreateAcroForm(catalog);
    }

    UpdateSignatureFlags(interactive_form);

    // The signature field joins the hierarchy the way any field does -
    // through the tree, so that a tree the caller already holds sees it
    OutputFieldTreePtr field_tree;
    if (!interactive_form->GetFieldTree(field_tree)) {
        field_tree = FieldTree::Create(m_holder);
        interactive_form->SetFieldTree(field_tree);
    }

    // Fully qualified names shall be unique (12.7.3.2) and the tree
    // refuses a duplicate - carried by a terminal or a group alike - so a
    // document signed before, or one with a group of that name, gets the
    // next number. The probe asks the same authority the refusal uses.
    std::string signature_field_name;
    for (types::size_type ordinal = 1;; ++ordinal) {
        signature_field_name = fmt::format("Signature{}", ordinal);
        if (!field_tree->ContainsName(signature_field_name)) {
            break;
        }
    }

    signature_annotation->Insert(constant::Name::T, LiteralStringObject::CreateFromDecoded(signature_field_name));

    auto signature_field = Field::Create(signature_annotation);
    field_tree->AddRootChild(signature_field);

    WriteSignedDocument(destination, signature_dictionary, options);
}

void Document::SignField(FilePtr destination, std::string_view qualified_name, DocumentSignatureSettingsPtr options) {

    // Checked before the document is changed
    EnsureSignaturesSurvive();

    OutputCatalogPtr catalog;
    if (!GetDocumentCatalog(catalog)) {
        LOG_ERROR_AND_THROW(syntax::ObjectMissingException, "Cannot sign a field in a document without a catalog");
    }

    OuputInteractiveFormPtr interactive_form;
    if (!catalog->AcroForm(interactive_form)) {
        LOG_ERROR_AND_THROW(syntax::ObjectMissingException, "The document has no interactive form");
    }

    OutputFieldTreePtr field_tree;
    if (!interactive_form->GetFieldTree(field_tree)) {
        LOG_ERROR_AND_THROW(syntax::ObjectMissingException, "The interactive form has no field hierarchy");
    }

    // Resolving the field here is what establishes that it belongs to this
    // document and is reachable from the form - neither has to be checked
    OuputFieldPtr field;
    if (!field_tree->TryFindField(qualified_name, field)) {
        LOG_ERROR_AND_THROW(syntax::ObjectMissingException, "The document has no field named \"{}\"", qualified_name);
    }

    FieldPtr found_field = field;
    if (found_field->GetFieldType() != Field::Type::Signature) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "The field \"{}\" is not a signature field", qualified_name);
    }

    auto field_dictionary = found_field->GetObject();

    // A field carries one signature, signing it again would replace the first
    bool is_field_signed = IsFieldSigned(field_dictionary);
    if (is_field_signed) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "The field \"{}\" is signed already", qualified_name);
    }

    auto signature_dictionary = CreateSignatureDictionary(options);

    auto signature_dictionary_reference = make_deferred<syntax::IndirectReferenceObject>(signature_dictionary);
    field_dictionary->Insert(constant::Name::V, signature_dictionary_reference, true);

    UpdateSignatureFlags(interactive_form);

    WriteSignedDocument(destination, signature_dictionary, options);
}

void Document::AddEncryption(DocumentEncryptionSettingsPtr settings) {

    // Document encryption is a licensed feature
    if (!LicenseInfo::IsValid()) {
        LOG_ERROR_AND_THROW(LicenseRequiredException, "Document encryption is a licensed feature");
    }

    // Terminate in case the document is already encrypted
    if (m_holder->IsEncrypted()) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Cannot encrypt an encrypted document, please remove the encryption first");
    }

    // Initialize all entries, to load them into cache
    // Once loaded, the objects won't ask for decryption when accessing from file save
    ForceObjectInitialization();

    // Find the proper xref section
    auto xref_chain = m_holder->GetXrefChain();
    auto xref_iterator = xref_chain->Begin();
    auto xref = xref_iterator->Value();

    // Find the trailer dictionary
    auto trailer_dictionary = xref->GetTrailerDictionary();

    if (!trailer_dictionary->Contains(constant::Name::ID)) {

        // Generate a unique document ID
        auto document_ids = GenerateDocumentId();

        trailer_dictionary->Insert(constant::Name::ID, document_ids);
    }

    auto document_ids = trailer_dictionary->FindAs<MixedArrayObjectPtr>(constant::Name::ID);
    if (document_ids->GetSize() < 2) {
        // TODO: Generate document ID
        LOG_ERROR_AND_THROW(CryptoErrorException, "The target document has invalid ID: {}", document_ids->ToPdf());
    }

    // Identify the document ID object - it could be other types than string
    auto document_id_obj = document_ids[0];

    BufferPtr document_id_buffer;
    if (ObjectUtils::IsType<StringObjectPtr>(document_id_obj)) {
        auto document_id_string = ObjectUtils::ConvertTo<StringObjectPtr>(document_id_obj);
        document_id_buffer = document_id_string->GetValue();
    }

    if (document_id_buffer->empty()) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt document with empty document ID");
    }

    auto permissions_flags = settings->GetUserPermissions();
    auto permission_value = DocumentEncryptionSettings::GetPermissionInteger(permissions_flags);

    auto user_password = settings->GetUserPassword();
    auto owner_password = settings->GetOwnerPassword();

    // Without an owner password, the user password is also the owner password
    auto effective_owner_password = EncryptionUtils::GetEffectiveOwnerPassword(user_password, owner_password);

    auto encryption_dictionary = EncryptionUtils::CreateEncryptionDictionary(
        document_id_buffer,
        user_password,
        owner_password,
        settings->GetEncryptionAlgorithm(),
        settings->GetKeyLength(),
        permission_value);

    // Mark this entry as encryption exempted
    encryption_dictionary->SetEncryptionExempted();

    // Create new xref entry for the encryption dictionary
    auto encryption_entry = m_holder->AllocateNewEntry();
    encryption_entry->SetReference(encryption_dictionary);
    encryption_entry->SetFile(m_holder);
    encryption_entry->SetInitialized();

    // Insert indirect reference to the as the document encryption dictionary
    auto encryption_dictionary_reference = make_deferred<syntax::IndirectReferenceObject>(encryption_dictionary);

    // Add association to the trailer dictionary
    trailer_dictionary->Insert(constant::Name::Encrypt, encryption_dictionary_reference);

    // The encryption dictionary needs to be set explicitly as it is only initialized during the parse process
    m_holder->SetEncryptionDictionary(encryption_dictionary);

    // The document needs to have encryption/decryption key initialized.
    // Whoever adds the encryption knows the owner password, so the file is unlocked with owner access.
    bool password_set = m_holder->SetEncryptionPassword(effective_owner_password);

    if (!password_set) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not verify the encryption password");
    }
}

DocumentEncryptionSettings::UserAccessPermissionFlags Document::GetUserAccessPermissions() const {
    auto permissions = m_holder->GetUserAccessPermissions();
    return DocumentEncryptionSettings::GetPermissionFlags(permissions);
}

void Document::RemoveEncryption() {

    // Document encryption is a licensed feature
    if (!LicenseInfo::IsValid()) {
        LOG_ERROR_AND_THROW(LicenseRequiredException, "Document encryption is a licensed feature");
    }

    // Terminate in case the document is not encrypted, treat as success
    if (!m_holder->IsEncrypted()) {
        return;
    }

    // TODO: Check if the password is owner only

    // Initialize all entries, to decrypt them forcefully
    ForceObjectInitialization();

    auto xref_chain = m_holder->GetXrefChain();
    auto xref_iterator = xref_chain->Begin();
    auto xref = xref_iterator->Value();

    // Remove the encryption dictionary
    auto trailer_dictionary = xref->GetTrailerDictionary();
    trailer_dictionary->Remove(constant::Name::Encrypt);

    // Reset the cached encryption dictionary object
    m_holder->SetEncryptionDictionary(NullObject::GetInstance());
}

void Document::ForceObjectInitialization() {

    auto xref_chain = m_holder->GetXrefChain();

    // Initialize all entries, to decrypt them forcefully
    for (auto& xref : xref_chain) {
        for (auto& [obj_num, xref_entry] : xref) {

            // Accept only used entries
            if (!ConvertUtils<XrefEntryBasePtr>::IsType<XrefUsedEntryBasePtr>(xref_entry)) {
                continue;
            }

            // Convert to used entry
            auto used_entry = ConvertUtils<XrefEntryBasePtr>::ConvertTo<XrefUsedEntryBasePtr>(xref_entry);
            auto used_entry_object = used_entry->GetReference();

            ForceObjectInitialization(used_entry_object);

            // The object with all references has been initialized by now
        }
    }
}

void Document::ForceObjectInitialization(ObjectPtr obj) {

    // The stream content has to be handled specifically
    if (ConvertUtils<ObjectPtr>::IsType<StreamObjectPtr>(obj)) {

        // Force the object body initialization
        auto used_stream_object = ConvertUtils<ObjectPtr>::ConvertTo<StreamObjectPtr>(obj);
        used_stream_object->ForceBodyInitialization();

        // Initialize stream dictionary entries
        ForceObjectInitialization(used_stream_object->GetHeader());
    }

    // Dictionary may contain other strings and references
    if (ConvertUtils<ObjectPtr>::IsType<DictionaryObjectPtr>(obj)) {

        // Force the object body initialization
        auto used_dictionary_object = ConvertUtils<ObjectPtr>::ConvertTo<DictionaryObjectPtr>(obj);

        // Initialize also dictionary entries
        for (auto& item : used_dictionary_object) {
            ForceObjectInitialization(item.second);
        }
    }

    // Array may contain other strings and references
    if (ConvertUtils<ObjectPtr>::IsType<MixedArrayObjectPtr>(obj)) {

        auto used_array_object = ConvertUtils<ObjectPtr>::ConvertTo<MixedArrayObjectPtr>(obj);

        // Initialize also array entries
        for (auto& item : used_array_object) {
            ForceObjectInitialization(item);
        }
    }

    // The string values needs to be initialized as well before settings the encryption dictionary
    if (ConvertUtils<ObjectPtr>::IsType<StringObjectPtr>(obj)) {

        // Force the string value initialization
        auto used_string_object = ConvertUtils<ObjectPtr>::ConvertTo<StringObjectPtr>(obj);
        used_string_object->GetValue();
    }
}

} // semantics
} // vanillapdf
