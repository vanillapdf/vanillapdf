#ifndef _DIGITAL_SIGNATURE_H
#define _DIGITAL_SIGNATURE_H

#include "semantics/utils/semantics_fwd.h"

#include "semantics/objects/high_level_object.h"
#include "semantics/objects/date.h"

namespace vanillapdf {
namespace semantics {

class DigitalSignature : public HighLevelObject<syntax::DictionaryObjectPtr> {
public:
    // Access permissions of a certification signature (/P of the DocMDP
    // transform parameters, Table 254)
    enum class CertificationLevel {
        Undefined = 0,

        // 1: no changes to the document are permitted
        NoChanges,

        // 2: filling in forms, instantiating page templates and signing
        FormFillingAndSigning,

        // 3: the changes of 2, and annotation creation, deletion and modification
        FormFillingSigningAndAnnotations
    };

public:
    explicit DigitalSignature(syntax::DictionaryObjectPtr root);

    syntax::HexadecimalStringObjectPtr Contents();
    syntax::NameObjectPtr Filter();

    bool ByteRange(OuputByteRangeCollectionPtr& result);
    bool Reason(syntax::OutputStringObjectPtr& result);
    bool Location(syntax::OutputStringObjectPtr& result);
    bool ContactInfo(syntax::OutputStringObjectPtr& result);
    bool SigningTime(OutputDatePtr& result);
    bool Name(syntax::OutputStringObjectPtr& result);
    bool Revision(syntax::OutputIntegerObjectPtr& result);
    bool SubFilter(syntax::OutputNameObjectPtr& result);
    bool Certificate(syntax::OutputStringObjectPtr& result);

    // The access permissions of the DocMDP signature reference (/Reference,
    // Table 253). Returns false when the signature has no DocMDP reference,
    // so it is not a certification signature. A reference without /P has the
    // default permissions FormFillingAndSigning. Throws ParseException for a
    // /P that is not 1, 2 or 3.
    bool GetCertificationLevel(CertificationLevel& result) const;
};

} // semantics
} // vanillapdf

#endif /* _DIGITAL_SIGNATURE_H */