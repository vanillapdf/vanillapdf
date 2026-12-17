#include "precompiled.h"

#include "semantics/objects/digital_signature.h"
#include "semantics/utils/byte_range.h"
#include "semantics/utils/semantic_exceptions.h"

#include "syntax/utils/name_constants.h"
#include "syntax/exceptions/syntax_exceptions.h"

namespace vanillapdf {
namespace semantics {

DigitalSignature::DigitalSignature(syntax::DictionaryObjectPtr root) : HighLevelObject(root) {}

syntax::HexadecimalStringObjectPtr DigitalSignature::Contents() {
    return _obj->FindAs<syntax::HexadecimalStringObjectPtr>(constant::Name::Contents);
}

syntax::NameObjectPtr DigitalSignature::Filter() {
    return _obj->FindAs<syntax::NameObjectPtr>(constant::Name::Filter);
}

bool DigitalSignature::ByteRange(OuputByteRangeCollectionPtr& result) {
    if (!_obj->Contains(constant::Name::ByteRange)) {
        return false;
    }

    auto ranges_array = _obj->FindAs<syntax::ArrayObjectPtr<syntax::IntegerObjectPtr>>(constant::Name::ByteRange);
    auto ranges_obj = make_deferred<ByteRangeCollection>(ranges_array);
    result = ranges_obj;
    return true;
}

bool DigitalSignature::Reason(syntax::OutputStringObjectPtr& result) {
    if (!_obj->Contains(constant::Name::Reason)) {
        return false;
    }

    result = _obj->FindAs<syntax::StringObjectPtr>(constant::Name::Reason);
    return true;
}

bool DigitalSignature::Location(syntax::OutputStringObjectPtr& result) {
    if (!_obj->Contains(constant::Name::Location)) {
        return false;
    }

    result = _obj->FindAs<syntax::StringObjectPtr>(constant::Name::Location);
    return true;
}

bool DigitalSignature::ContactInfo(syntax::OutputStringObjectPtr& result) {
    if (!_obj->Contains(constant::Name::ContactInfo)) {
        return false;
    }

    result = _obj->FindAs<syntax::StringObjectPtr>(constant::Name::ContactInfo);
    return true;
}

bool DigitalSignature::SigningTime(OutputDatePtr& result) {
    if (!_obj->Contains(constant::Name::M)) {
        return false;
    }

    auto date_string = _obj->FindAs<syntax::StringObjectPtr>(constant::Name::M);
    auto date_obj = make_deferred<semantics::Date>(date_string);
    result = date_obj;
    return true;
}

bool DigitalSignature::Name(syntax::OutputStringObjectPtr& result) {
    if (!_obj->Contains(constant::Name::Name)) {
        return false;
    }

    result = _obj->FindAs<syntax::StringObjectPtr>(constant::Name::Name);
    return true;
}

bool DigitalSignature::Revision(syntax::OutputIntegerObjectPtr& result) {
    if (!_obj->Contains(constant::Name::R)) {
        return false;
    }

    result = _obj->FindAs<syntax::IntegerObjectPtr>(constant::Name::R);
    return true;
}

bool DigitalSignature::SubFilter(syntax::OutputNameObjectPtr& result) {
    if (!_obj->Contains(constant::Name::SubFilter)) {
        return false;
    }

    result = _obj->FindAs<syntax::NameObjectPtr>(constant::Name::SubFilter);
    return true;
}

bool DigitalSignature::Certificate(syntax::OutputStringObjectPtr& result) {
    if (!_obj->Contains(constant::Name::Cert)) {
        return false;
    }

    result = _obj->FindAs<syntax::StringObjectPtr>(constant::Name::Cert);
    return true;
}

bool DigitalSignature::GetCertificationLevel(CertificationLevel& result) const {
    if (!_obj->Contains(constant::Name::Reference)) {
        return false;
    }

    auto references = _obj->FindAs<syntax::ArrayObjectPtr<syntax::DictionaryObjectPtr>>(constant::Name::Reference);
    auto reference_count = references->GetSize();

    for (types::size_type index = 0; index < reference_count; ++index) {
        auto reference = references->GetValue(index);
        if (!reference->Contains(constant::Name::TransformMethod)) {
            continue;
        }

        auto transform_method = reference->FindAs<syntax::NameObjectPtr>(constant::Name::TransformMethod);
        if (transform_method != constant::Name::DocMDP) {
            continue;
        }

        // The default access permissions are 2 (Table 254)
        types::big_int permissions = 2;
        if (reference->Contains(constant::Name::TransformParams)) {
            auto transform_params = reference->FindAs<syntax::DictionaryObjectPtr>(constant::Name::TransformParams);
            if (transform_params->Contains(constant::Name::P)) {
                auto permissions_object = transform_params->FindAs<syntax::IntegerObjectPtr>(constant::Name::P);
                permissions = permissions_object->GetIntegerValue();
            }
        }

        switch (permissions) {
            case 1:
                result = CertificationLevel::NoChanges;
                return true;
            case 2:
                result = CertificationLevel::FormFillingAndSigning;
                return true;
            case 3:
                result = CertificationLevel::FormFillingSigningAndAnnotations;
                return true;
            default:
                LOG_ERROR_AND_THROW(syntax::ParseException, "Unknown DocMDP access permissions: {}", permissions);
        }
    }

    return false;
}

} // semantics
} // vanillapdf
