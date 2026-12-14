#ifndef _SEMANTICS_FWD_H
#define _SEMANTICS_FWD_H

#include "utils/deferred.h"

#include "syntax/utils/syntax_fwd.h"
#include "syntax/utils/output_pointer.h"

namespace vanillapdf {
namespace semantics {

using syntax::OutputPointer;

template <typename KeyT, typename ValueT>
class TreeBase;

template <typename KeyT, typename ValueT>
using TreeBasePtr = DeferredContainer<TreeBase<KeyT, ValueT>>;

class TreeNodeBase; using TreeNodeBasePtr = Deferred<TreeNodeBase>;
class TreeNodeRoot; using TreeNodeRootPtr = Deferred<TreeNodeRoot>;
class TreeNodeIntermediate; using TreeNodeIntermediatePtr = Deferred<TreeNodeIntermediate>;
class TreeNodeLeaf; using TreeNodeLeafPtr = Deferred<TreeNodeLeaf>;

template <typename ValueT>
class NameTree;

template <typename ValueT>
using NameTreePtr = DeferredContainer<NameTree<ValueT>>;

template <typename ValueT>
using OutputNameTreePtr = OutputPointer<NameTreePtr<ValueT>>;

template <typename ValueT>
class NumberTree;
template <typename ValueT>
using NumberTreePtr = DeferredContainer<NumberTree<ValueT>>;

class Document; using DocumentPtr = Deferred<Document>; using OutputDocumentPtr = OutputPointer<DocumentPtr>;
class Catalog; using CatalogPtr = Deferred<Catalog>; using OutputCatalogPtr = OutputPointer<CatalogPtr>;
class DocumentInfo; using DocumentInfoPtr = Deferred<DocumentInfo>; using OutputDocumentInfoPtr = OutputPointer<DocumentInfoPtr>;
class PageNodeBase; using PageNodeBasePtr = Deferred<PageNodeBase>;
class PageTree; using PageTreePtr = Deferred<PageTree>; using OutputPageTreePtr = OutputPointer<PageTreePtr>;
class PageTreeNode; using PageTreeNodePtr = Deferred<PageTreeNode>;
class PageObject; using PageObjectPtr = Deferred<PageObject>; using OutputPageObjectPtr = OutputPointer<PageObjectPtr>;

class ResourceDictionary; using ResourceDictionaryPtr = Deferred<ResourceDictionary>; using OutputResourceDictionaryPtr = OutputPointer<ResourceDictionaryPtr>;

class Rectangle; using RectanglePtr = Deferred<Rectangle>; using OutputRectanglePtr = OutputPointer<RectanglePtr>;
class Matrix; using MatrixPtr = Deferred<Matrix>; using OutputMatrixPtr = OutputPointer<MatrixPtr>;
class Date; using DatePtr = Deferred<Date>; using OutputDatePtr = OutputPointer<DatePtr>;
class Color; using ColorPtr = Deferred<Color>; using OutputColorPtr = OutputPointer<ColorPtr>;
class Tree;

class ContentStream; using ContentStreamPtr = Deferred<ContentStream>;
class PageContents; using PageContentsPtr = Deferred<PageContents>; using OutputPageContentsPtr = OutputPointer<PageContentsPtr>;

class OutlineItemColor; using OutlineItemColorPtr = Deferred<OutlineItemColor>; using OutputOutlineItemColorPtr = OutputPointer<OutlineItemColorPtr>;
class OutlineItemFlags; using OutlineItemFlagsPtr = Deferred<OutlineItemFlags>; using OutputOutlineItemFlagsPtr = OutputPointer<OutlineItemFlagsPtr>;
class OutlineBase; using OutlineBasePtr = Deferred<OutlineBase>;
class Outline; using OutlinePtr = Deferred<Outline>; using OutputOutlinePtr = OutputPointer<OutlinePtr>;
class OutlineItem; using OutlineItemPtr = Deferred<OutlineItem>; using OutputOutlineItemPtr = OutputPointer<OutlineItemPtr>;
class PageRange; using PageRangePtr = Deferred<PageRange>; using OutputPageRangePtr = OutputPointer<PageRangePtr>;
class ViewerPreferences; using ViewerPreferencesPtr = Deferred<ViewerPreferences>; using OutputViewerPreferencesPtr = OutputPointer<ViewerPreferencesPtr>;
class DeveloperExtension; using DeveloperExtensionPtr = Deferred<DeveloperExtension>; using OutputDeveloperExtensionPtr = OutputPointer<DeveloperExtensionPtr>;
class DeveloperExtensions; using DeveloperExtensionsPtr = Deferred<DeveloperExtensions>; using OutputDeveloperExtensionsPtr = OutputPointer<DeveloperExtensionsPtr>;
class PageLabel; using PageLabelPtr = Deferred<PageLabel>; using OutputPageLabelPtr = OutputPointer<PageLabelPtr>;
class PageLabels; using PageLabelsPtr = Deferred<PageLabels>; using OutputPageLabelsPtr = OutputPointer<PageLabelsPtr>;
class NameDictionary; using NameDictionaryPtr = Deferred<NameDictionary>; using OutputNameDictionaryPtr = OutputPointer<NameDictionaryPtr>;

// Destinations
class DestinationBase; using DestinationPtr = Deferred<DestinationBase>; using OutputDestinationPtr = OutputPointer<DestinationPtr>;
class XYZDestination; using XYZDestinationPtr = Deferred<XYZDestination>;
class FitDestination; using FitDestinationPtr = Deferred<FitDestination>;
class FitHorizontalDestination; using FitHorizontalDestinationPtr = Deferred<FitHorizontalDestination>;
class FitVerticalDestination; using FitVerticalDestinationPtr = Deferred<FitVerticalDestination>;
class FitRectangleDestination; using FitRectangleDestinationPtr = Deferred<FitRectangleDestination>;
class FitBoundingBoxDestination; using FitBoundingBoxDestinationPtr = Deferred<FitBoundingBoxDestination>;
class FitBoundingBoxHorizontalDestination; using FitBoundingBoxHorizontalDestinationPtr = Deferred<FitBoundingBoxHorizontalDestination>;
class FitBoundingBoxVerticalDestination; using FitBoundingBoxVerticalDestinationPtr = Deferred<FitBoundingBoxVerticalDestination>;
class NamedDestinations; using NamedDestinationsPtr = DeferredContainer<NamedDestinations>; using OutputNamedDestinationsPtr = OutputPointer<NamedDestinationsPtr>;

// Actions
class ActionBase; using ActionPtr = Deferred<ActionBase>; using OutputActionPtr = OutputPointer<ActionPtr>;
class GoToAction; using GoToActionPtr = Deferred<GoToAction>;
class URIAction; using URIActionPtr = Deferred<URIAction>;
class GoToRemoteAction; using GoToRemoteActionPtr = Deferred<GoToRemoteAction>;
class NamedAction; using NamedActionPtr = Deferred<NamedAction>;
class JavaScriptAction; using JavaScriptActionPtr = Deferred<JavaScriptAction>;
class LaunchAction; using LaunchActionPtr = Deferred<LaunchAction>;

// Annotations
class AnnotationBase; using AnnotationPtr = Deferred<AnnotationBase>; using OutputAnnotationPtr = OutputPointer<AnnotationPtr>;
class MarkupAnnotationBase; using MarkupAnnotationPtr = Deferred<MarkupAnnotationBase>;
class LinkAnnotation; using LinkAnnotationPtr = Deferred<LinkAnnotation>;
class TextAnnotation; using TextAnnotationPtr = Deferred<TextAnnotation>;
class HighlightAnnotation; using HighlightAnnotationPtr = Deferred<HighlightAnnotation>;
class FreeTextAnnotation; using FreeTextAnnotationPtr = Deferred<FreeTextAnnotation>;
class UnderlineAnnotation; using UnderlineAnnotationPtr = Deferred<UnderlineAnnotation>;
class StrikeOutAnnotation; using StrikeOutAnnotationPtr = Deferred<StrikeOutAnnotation>;
class SquigglyAnnotation; using SquigglyAnnotationPtr = Deferred<SquigglyAnnotation>;
class InkAnnotation; using InkAnnotationPtr = Deferred<InkAnnotation>;
class WidgetAnnotation; using WidgetAnnotationPtr = Deferred<WidgetAnnotation>;
class AppearanceCharacteristics; using AppearanceCharacteristicsPtr = Deferred<AppearanceCharacteristics>; using OutputAppearanceCharacteristicsPtr = OutputPointer<AppearanceCharacteristicsPtr>;
class TransparencyGroup; using TransparencyGroupPtr = Deferred<TransparencyGroup>; using OutputTransparencyGroupPtr = OutputPointer<TransparencyGroupPtr>;
class PageAnnotations; using PageAnnotationsPtr = Deferred<PageAnnotations>; using OutputPageAnnotationsPtr = OutputPointer<PageAnnotationsPtr>;

// XObjects
class XObjectBase; using XObjectPtr = Deferred<XObjectBase>; using OutputXObjectPtr = OutputPointer<XObjectPtr>;
class FormXObject; using FormXObjectPtr = Deferred<FormXObject>; using OutputFormXObjectPtr = OutputPointer<FormXObjectPtr>;
class ImageXObject; using ImageXObjectPtr = Deferred<ImageXObject>;
class PostScriptXObject; using PostScriptXObjectPtr = Deferred<PostScriptXObject>;

// Fonts
class FontMap; using FontMapPtr = Deferred<FontMap>; using OutputFontMapPtr = OutputPointer<FontMapPtr>;
class FontBase; using FontPtr = Deferred<FontBase>; using OutputFontPtr = OutputPointer<FontPtr>;
class Type0Font; using Type0FontPtr = Deferred<Type0Font>;

// Character maps
class CharacterMapBase; using CharacterMapBasePtr = Deferred<CharacterMapBase>;
class EmbeddedCharacterMap; using EmbeddedCharacterMapPtr = Deferred<EmbeddedCharacterMap>;
class UnicodeCharacterMap; using UnicodeCharacterMapPtr = Deferred<UnicodeCharacterMap>; using OuputUnicodeCharacterMapPtr = OutputPointer<UnicodeCharacterMapPtr>;

// Fields
class Field; using FieldPtr = Deferred<Field>; using OuputFieldPtr = OutputPointer<FieldPtr>;
class FieldCollection; using FieldCollectionPtr = Deferred<FieldCollection>; using OuputFieldCollectionPtr = OutputPointer<FieldCollectionPtr>;
class FieldTree; using FieldTreePtr = Deferred<FieldTree>; using OutputFieldTreePtr = OutputPointer<FieldTreePtr>;
class ButtonField; using ButtonFieldPtr = Deferred<ButtonField>;
class TextField; using TextFieldPtr = Deferred<TextField>;
class ChoiceField; using ChoiceFieldPtr = Deferred<ChoiceField>;
class SignatureField; using SignatureFieldPtr = Deferred<SignatureField>;

// Digital signatures
class SignatureFlags; using SignatureFlagsPtr = Deferred<SignatureFlags>; using OutputSignatureFlagsPtr = OutputPointer<SignatureFlagsPtr>;
class DigitalSignature; using DigitalSignaturePtr = Deferred<DigitalSignature>; using OuputDigitalSignaturePtr = OutputPointer<DigitalSignaturePtr>;
class ByteRange; using ByteRangePtr = Deferred<ByteRange>;
class ByteRangeCollection; using ByteRangeCollectionPtr = Deferred<ByteRangeCollection>; using OuputByteRangeCollectionPtr = OutputPointer<ByteRangeCollectionPtr>;

// Interactive forms
class InteractiveForm; using InteractiveFormPtr = Deferred<InteractiveForm>; using OuputInteractiveFormPtr = OutputPointer<InteractiveFormPtr>;

// Encryption
class DocumentEncryptionSettings; using DocumentEncryptionSettingsPtr = Deferred<DocumentEncryptionSettings>;

// Utils
class DocumentSigner; using DocumentSignerPtr = Deferred<DocumentSigner>;
class DocumentSignatureSettings; using DocumentSignatureSettingsPtr = Deferred<DocumentSignatureSettings>;

} // semantics
} // vanillapdf

#endif /* _SEMANTICS_FWD_H */
