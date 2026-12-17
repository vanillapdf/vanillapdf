#include "precompiled.h"

#include "semantics/objects/catalog.h"
#include "semantics/objects/actions.h"
#include "semantics/objects/page_tree.h"
#include "semantics/objects/outline.h"
#include "semantics/objects/name_dictionary.h"
#include "semantics/objects/digital_signature.h"

#include "syntax/exceptions/syntax_exceptions.h"
#include "syntax/objects/dictionary_object.h"
#include "syntax/objects/name_object.h"
#include "syntax/objects/boolean_object.h"

#include "syntax/utils/name_constants.h"

#include "semantics/utils/semantic_exceptions.h"
#include "semantics/utils/semantic_utils.h"

namespace vanillapdf {
namespace semantics {

using namespace syntax;

Catalog::Catalog(syntax::DictionaryObjectPtr root) : HighLevelObject(root) {
    m_access_lock = std::unique_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());

    if (root->Contains(constant::Name::Type)) {
        auto type = root->FindAs<syntax::NameObjectPtr>(constant::Name::Type);
        if (type != constant::Name::Catalog) {
            throw SemanticContextExceptionFactory::Construct<syntax::DictionaryObject, Catalog>(root);
        }
    }
}

bool Catalog::Version(vanillapdf::Version& result) const {
    if (!_obj->Contains(constant::Name::Version)) {
        return false;
    }

    auto ver = _obj->FindAs<syntax::NameObjectPtr>(constant::Name::Version);
    result = SemanticUtils::GetVersionFromName(ver);
    return true;
}

bool Catalog::Extensions(OutputDeveloperExtensionsPtr& result) const {
    if (!_obj->Contains(constant::Name::Extensions)) {
        return false;
    }

    auto extensions = make_deferred<DeveloperExtensions>(_obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Extensions));
    result = extensions;
    return true;
}

bool Catalog::Pages(OutputPageTreePtr& result) const {
    return m_pages.GetOrCreate(result, this, &Catalog::ResolvePages);
}

bool Catalog::ResolvePages(OutputPageTreePtr& result) const {
    if (!_obj->Contains(constant::Name::Pages)) {
        return false;
    }

    auto pages_obj = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Pages);
    result = make_deferred<PageTree>(pages_obj);
    return true;
}

bool Catalog::PageLabels(OutputPageLabelsPtr& result) const {
    if (!_obj->Contains(constant::Name::PageLabels)) {
        return false;
    }

    auto labels_dictionary = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::PageLabels);
    result = make_deferred<semantics::PageLabels>(labels_dictionary);
    return true;
}

bool Catalog::GetCertificationSignature(OuputDigitalSignaturePtr& result) const {
    if (!_obj->Contains(constant::Name::Perms)) {
        return false;
    }

    auto permissions_dictionary = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Perms);
    if (!permissions_dictionary->Contains(constant::Name::DocMDP)) {
        return false;
    }

    auto signature_dictionary = permissions_dictionary->FindAs<syntax::DictionaryObjectPtr>(constant::Name::DocMDP);
    result = make_deferred<DigitalSignature>(signature_dictionary);
    return true;
}

bool Catalog::PageLayout(Catalog::PageLayoutType& result) const {
    if (!_obj->Contains(constant::Name::PageLayout)) {
        return false;
    }

    auto layout = _obj->FindAs<syntax::NameObjectPtr>(constant::Name::PageLayout);
    if (layout == constant::Name::SinglePage) {
        result = PageLayoutType::SinglePage;
    } else if (layout == constant::Name::OneColumn) {
        result = PageLayoutType::OneColumn;
    } else if (layout == constant::Name::TwoColumnLeft) {
        result = PageLayoutType::TwoColumnLeft;
    } else if (layout == constant::Name::TwoColumnRight) {
        result = PageLayoutType::TwoColumnRight;
    } else if (layout == constant::Name::TwoPageLeft) {
        result = PageLayoutType::TwoPageLeft;
    } else if (layout == constant::Name::TwoPageRight) {
        result = PageLayoutType::TwoPageRight;
    } else {
        LOG_ERROR_AND_THROW(syntax::ParseException, "Unknown value in PageLayout entry: {}", layout->ToString());
    }

    return true;
}

bool Catalog::NeedsRendering(syntax::BooleanObjectPtr& result) const {
    if (!_obj->Contains(constant::Name::NeedsRendering)) {
        return false;
    }

    result = _obj->FindAs<syntax::BooleanObjectPtr>(constant::Name::NeedsRendering);
    return true;
}

bool Catalog::Names(OutputNameDictionaryPtr& result) const {
    if (!_obj->Contains(constant::Name::Names)) {
        return false;
    }

    auto names = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Names);
    NameDictionaryPtr dictionary = make_deferred<NameDictionary>(names);
    result = dictionary;
    return true;
}

void Catalog::SetNames(NameDictionaryPtr value) {
    auto names_dict = value->GetObject();
    _obj->Insert(constant::Name::Names, names_dict);
}

bool Catalog::Destinations(OutputNamedDestinationsPtr& result) const {
    if (!_obj->Contains(constant::Name::Dests)) {
        return false;
    }

    auto dests = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Dests);
    auto named_dests = make_deferred_container<NamedDestinations>(dests);
    result = named_dests;
    return true;
}

bool Catalog::ViewerPreferences(OutputViewerPreferencesPtr& result) const {
    if (!_obj->Contains(constant::Name::ViewerPreferences)) {
        return false;
    }

    auto prefs = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::ViewerPreferences);
    auto viewer_prefs = make_deferred<semantics::ViewerPreferences>(prefs);
    result = viewer_prefs;
    return true;
}

bool Catalog::PageMode(PageModeType& result) const {
    if (!_obj->Contains(constant::Name::PageMode)) {
        return false;
    }

    auto page_mode = _obj->FindAs<syntax::NameObjectPtr>(constant::Name::PageMode);
    if (page_mode == constant::Name::UseNone) {
        result = PageModeType::UseNone;
    } else if (page_mode == constant::Name::UseOutlines) {
        result = PageModeType::UseOutlines;
    } else if (page_mode == constant::Name::UseThumbs) {
        result = PageModeType::UseThumbs;
    } else if (page_mode == constant::Name::FullScreen) {
        result = PageModeType::FullScreen;
    } else if (page_mode == constant::Name::UseOC) {
        result = PageModeType::UseOC;
    } else if (page_mode == constant::Name::UseAttachments) {
        result = PageModeType::UseAttachments;
    } else {
        LOG_ERROR_AND_THROW(syntax::ParseException, "Unknown page mode type: {}", page_mode->ToString());
    }

    return true;
}

bool Catalog::Outlines(OutputOutlinePtr& result) const {
    if (!_obj->Contains(constant::Name::Outlines)) {
        return false;
    }

    auto outline_obj = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::Outlines);
    auto outlines = make_deferred<Outline>(outline_obj);
    result = outlines;
    return true;
}

bool Catalog::AcroForm(OuputInteractiveFormPtr& result) const {
    ACCESS_LOCK_GUARD(m_access_lock);

    if (!m_acro_form.empty()) {
        result = m_acro_form;
        return true;
    }

    if (!_obj->Contains(constant::Name::AcroForm)) {
        return false;
    }

    auto form_obj = _obj->FindAs<syntax::DictionaryObjectPtr>(constant::Name::AcroForm);
    m_acro_form = make_deferred<InteractiveForm>(form_obj);

    result = m_acro_form;
    return true;
}

void Catalog::SetAcroForm(InteractiveFormPtr value) {
    ACCESS_LOCK_GUARD(m_access_lock);

    // The form is an indirect object, so the catalog stores a reference to it
    auto form_object = value->GetObject();
    IndirectReferenceObjectPtr reference = make_deferred<syntax::IndirectReferenceObject>(form_object);

    _obj->Insert(constant::Name::AcroForm, reference, true);

    // The installed instance is the one handed out from now on, so that the
    // caller's handle and everyone reaching the form through the catalog -
    // Document::Sign included - share a single form, and with it a single
    // field tree
    m_acro_form = value;
}

bool Catalog::GetOpenAction(syntax::ObjectPtr& result) const {
    if (!_obj->Contains(constant::Name::OpenAction)) {
        return false;
    }

    result = _obj->Find(constant::Name::OpenAction);
    return true;
}

PageTreePtr Catalog::CreatePages() {
    auto weak_file = _obj->GetFile();
    auto file = weak_file.GetReference();
    auto entry = file->AllocateNewEntry();

    DictionaryObjectPtr raw_dictionary;

    NameObjectPtr object_type = make_deferred<NameObject>(constant::Name::Pages);
    IntegerObjectPtr kid_count = make_deferred<IntegerObject>(0);

    raw_dictionary->Insert(constant::Name::Type, object_type);
    raw_dictionary->Insert(constant::Name::Count, kid_count);

    raw_dictionary->SetFile(file);
    raw_dictionary->SetInitialized();
    entry->SetReference(raw_dictionary);
    entry->SetInitialized();

    IndirectReferenceObjectPtr ref = make_deferred<IndirectReferenceObject>(raw_dictionary);
    _obj->Insert(constant::Name::Pages, ref);

    return make_deferred<PageTree>(raw_dictionary);
}

} // semantics
} // vanillapdf
