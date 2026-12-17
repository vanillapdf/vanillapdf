#ifndef _ANNOTATIONS_H
#define _ANNOTATIONS_H

#include "semantics/utils/semantics_fwd.h"

#include "semantics/objects/high_level_object.h"
#include "semantics/objects/destinations.h"

namespace vanillapdf {
namespace semantics {

class AnnotationBase : public HighLevelObject<syntax::DictionaryObjectPtr> {
public:
    enum Type {
        Undefined = 0,
        Text,
        Link,
        FreeText,
        Line,
        Square,
        Circle,
        Polygon,
        PolyLine,
        Highlight,
        Underline,
        Squiggly,
        StrikeOut,
        RubberStamp,
        Caret,
        Ink,
        Popup,
        FileAttachment,
        Sound,
        Movie,
        Widget,
        Screen,
        PrinterMark,
        TrapNetwork,
        Watermark,
        TripleD,
        Redaction
    };

    // Slots of the appearance dictionary (Table 168)
    enum class AppearanceType {
        Undefined = 0,
        Normal,
        Rollover,
        Down
    };

    enum Flags : int32_t {
        None = 0,
        Invisible = 1,
        Hidden = 2,
        Print = 4,
        NoZoom = 8,
        NoRotate = 16,
        NoView = 32,
        ReadOnly = 64,
        Locked = 128,
        ToggleNoView = 256,
        LockedContents = 512
    };

public:
    explicit AnnotationBase(syntax::DictionaryObjectPtr root);
    static std::unique_ptr<AnnotationBase> Create(syntax::DictionaryObjectPtr root);

    virtual AnnotationBase::Type GetAnnotationType() const noexcept = 0;

    // Common property accessors (Table 164 - Annotation dictionary)
    bool GetRect(OutputRectanglePtr& result) const;
    void SetRect(RectanglePtr rect);
    bool GetContents(syntax::OutputStringObjectPtr& result) const;
    void SetContents(syntax::StringObjectPtr contents);
    bool GetColor(OutputColorPtr& result) const;
    void SetColor(ColorPtr color);
    Flags GetFlags() const;
    void SetFlags(Flags flags);

    // The page the annotation is associated with (/P, Table 164). The entry
    // is optional; the page's /Annots is what places the annotation on it,
    // and the setter does not change /Annots. The page shall be an indirect
    // object, because /P holds a reference to it.
    bool GetPage(OutputPageObjectPtr& result) const;
    void SetPage(PageObjectPtr page);

    // Appearance dictionary (/AP, Table 168). A slot holds either a single
    // appearance stream, or - for annotations with appearance states, such as
    // check box and radio button widgets - a subdictionary of streams keyed by
    // state. GetAppearance returns the appearance currently in effect,
    // resolving the latter through /AS.
    bool GetAppearance(AppearanceType type, OutputFormXObjectPtr& result) const;

    // Writes a single appearance stream into the slot. Throws
    // NotSupportedException when the slot already holds appearance states, as
    // overwriting it would drop them - the state-aware setter is tracked
    // separately.
    void SetAppearance(AppearanceType type, FormXObjectPtr appearance);

    // Appearance state (/AS) - the key selecting the current stream from a
    // state subdictionary
    bool GetAppearanceState(syntax::OutputNameObjectPtr& result) const;
    void SetAppearanceState(syntax::NameObjectPtr value);

protected:
    // Maps an appearance slot to its entry name within the /AP dictionary
    static const syntax::NameObject& GetAppearanceEntryName(AppearanceType type);

    static syntax::DictionaryObjectPtr CreateBaseDictionary(
        const syntax::NameObjectPtr& subtype, RectanglePtr rect);

    // Creates the annotation dictionary as an indirect object of the document,
    // with an empty rectangle. Annotations are referenced from the page /Annots
    // array, and markup annotations also from /Popup, /IRT and the /Parent of
    // their popup, which is possible only for an indirect object.
    static syntax::DictionaryObjectPtr CreateDocumentDictionary(
        DocumentPtr document, const syntax::NameObjectPtr& subtype);
};

// Markup annotations (12.5.6.2) are the annotation types that carry the
// entries of Table 170: the author, the dates, and the relationship to
// another annotation that makes them a reply or a group.
class MarkupAnnotationBase : public AnnotationBase {
public:
    // Relationship to the annotation of /IRT (/RT entry)
    enum class ReplyType {
        Undefined = 0,

        // R: the annotation is a reply to the /IRT annotation
        Reply,

        // Group: the annotation is grouped with the /IRT annotation
        Group
    };

public:
    explicit MarkupAnnotationBase(syntax::DictionaryObjectPtr root);

    bool GetAuthor(syntax::OutputStringObjectPtr& result) const;
    void SetAuthor(syntax::StringObjectPtr author);
    bool GetModificationDate(OutputDatePtr& result) const;
    void SetModificationDate(DatePtr date);
    bool GetCreationDate(OutputDatePtr& result) const;
    void SetCreationDate(DatePtr date);

    // The annotation this one is a reply to, or is grouped with (/IRT)
    bool GetInReplyTo(OutputAnnotationPtr& result) const;

    // Stores an indirect reference to the annotation, which has to be an
    // indirect object of the document. Throws InvalidParameterException otherwise.
    void SetInReplyTo(AnnotationPtr value);

    // Returns false when the entry is absent, in which case the
    // specification defines the relationship as Reply
    bool GetReplyType(ReplyType& result) const;
    void SetReplyType(ReplyType value);
};

class TextAnnotation : public MarkupAnnotationBase {
public:
    explicit TextAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    static TextAnnotationPtr Create(DocumentPtr document);
    static TextAnnotationPtr Create(RectanglePtr rect);
    static TextAnnotationPtr Create(RectanglePtr rect, syntax::StringObjectPtr contents);

    // Review state of a text annotation that is a reply (Table 172, 12.5.6.3).
    // The state belongs to a state model, such as Marked (Marked, Unmarked)
    // or Review (Accepted, Rejected, Cancelled, Completed, None).
    bool GetState(syntax::OutputStringObjectPtr& result) const;
    void SetState(syntax::StringObjectPtr state);
    bool GetStateModel(syntax::OutputStringObjectPtr& result) const;
    void SetStateModel(syntax::StringObjectPtr state_model);
};

class LinkAnnotation : public AnnotationBase {
public:
    explicit LinkAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    bool Destination(OutputDestinationPtr& result) const;
    bool Action(OutputActionPtr& result) const;
};

class FreeTextAnnotation : public MarkupAnnotationBase {
public:
    explicit FreeTextAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    static FreeTextAnnotationPtr Create(DocumentPtr document);
    static FreeTextAnnotationPtr Create(RectanglePtr rect,
        syntax::StringObjectPtr contents,
        syntax::StringObjectPtr defaultAppearance);

    bool GetDefaultAppearance(syntax::OutputStringObjectPtr& result) const;
    void SetDefaultAppearance(syntax::StringObjectPtr da);
};

class LineAnnotation : public MarkupAnnotationBase {
public:
    explicit LineAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class SquareAnnotation : public MarkupAnnotationBase {
public:
    explicit SquareAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class CircleAnnotation : public MarkupAnnotationBase {
public:
    explicit CircleAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class PolygonAnnotation : public MarkupAnnotationBase {
public:
    explicit PolygonAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class PolyLineAnnotation : public MarkupAnnotationBase {
public:
    explicit PolyLineAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class HighlightAnnotation : public MarkupAnnotationBase {
public:
    explicit HighlightAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    static HighlightAnnotationPtr Create(DocumentPtr document);
    static HighlightAnnotationPtr Create();
    static HighlightAnnotationPtr CreateFromRect(RectanglePtr rect);

    bool GetQuadPoints(syntax::MixedArrayObjectPtr& result) const;
    void SetQuadPoints(syntax::MixedArrayObjectPtr quadPoints);
};

class UnderlineAnnotation : public MarkupAnnotationBase {
public:
    explicit UnderlineAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    static UnderlineAnnotationPtr Create(DocumentPtr document);
    static UnderlineAnnotationPtr Create();
    static UnderlineAnnotationPtr CreateFromRect(RectanglePtr rect);

    bool GetQuadPoints(syntax::MixedArrayObjectPtr& result) const;
    void SetQuadPoints(syntax::MixedArrayObjectPtr quadPoints);
};

class SquigglyAnnotation : public MarkupAnnotationBase {
public:
    explicit SquigglyAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    static SquigglyAnnotationPtr Create(DocumentPtr document);
    static SquigglyAnnotationPtr Create();
    static SquigglyAnnotationPtr CreateFromRect(RectanglePtr rect);

    bool GetQuadPoints(syntax::MixedArrayObjectPtr& result) const;
    void SetQuadPoints(syntax::MixedArrayObjectPtr quadPoints);
};

class StrikeOutAnnotation : public MarkupAnnotationBase {
public:
    explicit StrikeOutAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    static StrikeOutAnnotationPtr Create(DocumentPtr document);
    static StrikeOutAnnotationPtr Create();
    static StrikeOutAnnotationPtr CreateFromRect(RectanglePtr rect);

    bool GetQuadPoints(syntax::MixedArrayObjectPtr& result) const;
    void SetQuadPoints(syntax::MixedArrayObjectPtr quadPoints);
};

class RubberStampAnnotation : public MarkupAnnotationBase {
public:
    explicit RubberStampAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class CaretAnnotation : public MarkupAnnotationBase {
public:
    explicit CaretAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class InkAnnotation : public MarkupAnnotationBase {
public:
    explicit InkAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    static InkAnnotationPtr Create(DocumentPtr document);
    static InkAnnotationPtr Create();
    static InkAnnotationPtr CreateFromRect(RectanglePtr rect);

    bool GetInkList(syntax::MixedArrayObjectPtr& result) const;
    void SetInkList(syntax::MixedArrayObjectPtr inkList);
};

class PopupAnnotation : public AnnotationBase {
public:
    explicit PopupAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class FileAttachmentAnnotation : public MarkupAnnotationBase {
public:
    explicit FileAttachmentAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class SoundAnnotation : public MarkupAnnotationBase {
public:
    explicit SoundAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class MovieAnnotation : public AnnotationBase {
public:
    explicit MovieAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class WidgetAnnotation : public AnnotationBase {
public:
    explicit WidgetAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;

    // Widgets are attached by indirect reference from the page /Annots array
    // and, when merged with a field, from the field tree - so the dictionary
    // is registered in the document on creation, same as FormXObject::Create
    static WidgetAnnotationPtr Create(DocumentPtr document);

    // Appearance characteristics dictionary (Table 189)
    bool GetAppearanceCharacteristics(OutputAppearanceCharacteristicsPtr& result) const;
    void SetAppearanceCharacteristics(AppearanceCharacteristicsPtr value);
};

class ScreenAnnotation : public AnnotationBase {
public:
    explicit ScreenAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class PrinterMarkAnnotation : public AnnotationBase {
public:
    explicit PrinterMarkAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class TrapNetworkAnnotation : public AnnotationBase {
public:
    explicit TrapNetworkAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class WatermarkAnnotation : public AnnotationBase {
public:
    explicit WatermarkAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

class TripleDAnnotation : public AnnotationBase {
public:
    explicit TripleDAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};

// A markup annotation since PDF 2.0 (ISO 32000-2, Table 172)
class RedactionAnnotation : public MarkupAnnotationBase {
public:
    explicit RedactionAnnotation(syntax::DictionaryObjectPtr root);
    virtual AnnotationBase::Type GetAnnotationType() const noexcept override;
};


class PageAnnotations : public HighLevelObject<syntax::ArrayObjectPtr<syntax::DictionaryObjectPtr>> {
public:
    explicit PageAnnotations(syntax::ArrayObjectPtr<syntax::DictionaryObjectPtr> root);
    PageAnnotations();

    types::size_type GetSize() const;
    AnnotationPtr At(types::size_type index) const;
    void Append(AnnotationPtr annotation);
    bool Remove(types::size_type index);
};

inline AnnotationBase::Type TextAnnotation::GetAnnotationType() const noexcept { return Type::Text; }
inline AnnotationBase::Type LinkAnnotation::GetAnnotationType() const noexcept { return Type::Link; }
inline AnnotationBase::Type FreeTextAnnotation::GetAnnotationType() const noexcept { return Type::FreeText; }
inline AnnotationBase::Type LineAnnotation::GetAnnotationType() const noexcept { return Type::Line; }
inline AnnotationBase::Type SquareAnnotation::GetAnnotationType() const noexcept { return Type::Square; }
inline AnnotationBase::Type CircleAnnotation::GetAnnotationType() const noexcept { return Type::Circle; }
inline AnnotationBase::Type PolygonAnnotation::GetAnnotationType() const noexcept { return Type::Polygon; }
inline AnnotationBase::Type PolyLineAnnotation::GetAnnotationType() const noexcept { return Type::PolyLine; }
inline AnnotationBase::Type HighlightAnnotation::GetAnnotationType() const noexcept { return Type::Highlight; }
inline AnnotationBase::Type UnderlineAnnotation::GetAnnotationType() const noexcept { return Type::Underline; }
inline AnnotationBase::Type SquigglyAnnotation::GetAnnotationType() const noexcept { return Type::Squiggly; }
inline AnnotationBase::Type StrikeOutAnnotation::GetAnnotationType() const noexcept { return Type::StrikeOut; }
inline AnnotationBase::Type RubberStampAnnotation::GetAnnotationType() const noexcept { return Type::RubberStamp; }
inline AnnotationBase::Type CaretAnnotation::GetAnnotationType() const noexcept { return Type::Caret; }
inline AnnotationBase::Type InkAnnotation::GetAnnotationType() const noexcept { return Type::Ink; }
inline AnnotationBase::Type PopupAnnotation::GetAnnotationType() const noexcept { return Type::Popup; }
inline AnnotationBase::Type FileAttachmentAnnotation::GetAnnotationType() const noexcept { return Type::FileAttachment; }
inline AnnotationBase::Type SoundAnnotation::GetAnnotationType() const noexcept { return Type::Sound; }
inline AnnotationBase::Type MovieAnnotation::GetAnnotationType() const noexcept { return Type::Movie; }
inline AnnotationBase::Type WidgetAnnotation::GetAnnotationType() const noexcept { return Type::Widget; }
inline AnnotationBase::Type ScreenAnnotation::GetAnnotationType() const noexcept { return Type::Screen; }
inline AnnotationBase::Type PrinterMarkAnnotation::GetAnnotationType() const noexcept { return Type::PrinterMark; }
inline AnnotationBase::Type TrapNetworkAnnotation::GetAnnotationType() const noexcept { return Type::TrapNetwork; }
inline AnnotationBase::Type WatermarkAnnotation::GetAnnotationType() const noexcept { return Type::Watermark; }
inline AnnotationBase::Type TripleDAnnotation::GetAnnotationType() const noexcept { return Type::TripleD; }
inline AnnotationBase::Type RedactionAnnotation::GetAnnotationType() const noexcept { return Type::Redaction; }

} // semantics
} // vanillapdf

#endif /* _ANNOTATIONS_H */
