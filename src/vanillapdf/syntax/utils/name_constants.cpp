#include "precompiled.h"

#include "syntax/utils/name_constants.h"
#include "vanillapdf/utils/c_name_constants.h"

namespace vanillapdf {
namespace constant {
namespace Name {

const syntax::NameObject AdbePkcs7s3 = syntax::NameObject::CreateFromDecoded("adbe.pkcs7.s3");
const syntax::NameObject AdbePkcs7s4 = syntax::NameObject::CreateFromDecoded("adbe.pkcs7.s4");
const syntax::NameObject AdbePkcs7s5 = syntax::NameObject::CreateFromDecoded("adbe.pkcs7.s5");

const syntax::NameObject AdbePkcs7Detached = syntax::NameObject::CreateFromDecoded("adbe.pkcs7.detached");
const syntax::NameObject EtsiCadesDetached = syntax::NameObject::CreateFromDecoded("ETSI.CAdES.detached");
const syntax::NameObject EtsiRfc3161 = syntax::NameObject::CreateFromDecoded("ETSI.RFC3161");

const syntax::NameObject EntrustPPKEF = syntax::NameObject::CreateFromDecoded("Entrust.PPKEF");
const syntax::NameObject AdobePPKLite = syntax::NameObject::CreateFromDecoded("Adobe.PPKLite");
const syntax::NameObject AdobePubSec = syntax::NameObject::CreateFromDecoded("Adobe.PubSec");

// Annotation subtypes whose PDF name differs from the C++ identifier (ISO 32000-1, Table 169).
// "3D" is not a valid identifier, and the other two have short names in the specification.
const syntax::NameObject RubberStamp = syntax::NameObject::CreateFromDecoded("Stamp");
const syntax::NameObject TrapNetwork = syntax::NameObject::CreateFromDecoded("TrapNet");
const syntax::NameObject TripleD = syntax::NameObject::CreateFromDecoded("3D");

} // Name
} // constant
} // vanillapdf

VANILLAPDF_API const NameObjectHandle* NameConstant_AdbePkcs7s3 = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::AdbePkcs7s3);
VANILLAPDF_API const NameObjectHandle* NameConstant_AdbePkcs7s4 = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::AdbePkcs7s4);
VANILLAPDF_API const NameObjectHandle* NameConstant_AdbePkcs7s5 = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::AdbePkcs7s5);

VANILLAPDF_API const NameObjectHandle* NameConstant_AdbePkcs7Detached = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::AdbePkcs7Detached);
VANILLAPDF_API const NameObjectHandle* NameConstant_EtsiCadesDetached = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::EtsiCadesDetached);
VANILLAPDF_API const NameObjectHandle* NameConstant_EtsiRfc3161 = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::EtsiRfc3161);

VANILLAPDF_API const NameObjectHandle* NameConstant_EntrustPPKEF = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::EntrustPPKEF);
VANILLAPDF_API const NameObjectHandle* NameConstant_AdobePPKLite = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::AdobePPKLite);
VANILLAPDF_API const NameObjectHandle* NameConstant_AdobePubSec = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::AdobePubSec);

VANILLAPDF_API const NameObjectHandle* NameConstant_RubberStamp = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::RubberStamp);
VANILLAPDF_API const NameObjectHandle* NameConstant_TrapNetwork = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::TrapNetwork);
VANILLAPDF_API const NameObjectHandle* NameConstant_TripleD = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::TripleD);

#define DECLARE_CONST_NAME(name) \
    namespace vanillapdf { namespace constant { namespace Name { \
    const syntax::NameObject name = syntax::NameObject::CreateFromDecoded(#name); \
    } /* Name */ } /* constant */ } /* vanillapdf */ \
    VANILLAPDF_API const NameObjectHandle* NameConstant_##name = reinterpret_cast<const NameObjectHandle*>(&vanillapdf::constant::Name::name);

DECLARE_CONST_NAME(A);
DECLARE_CONST_NAME(AA);
DECLARE_CONST_NAME(ASCII85Decode);
DECLARE_CONST_NAME(ASCIIHexDecode);
DECLARE_CONST_NAME(AcroForm);
DECLARE_CONST_NAME(BaseVersion);
DECLARE_CONST_NAME(BitsPerComponent);
DECLARE_CONST_NAME(Catalog);
DECLARE_CONST_NAME(Collection);
DECLARE_CONST_NAME(Colors);
DECLARE_CONST_NAME(Columns);
DECLARE_CONST_NAME(Container);
DECLARE_CONST_NAME(Contents);
DECLARE_CONST_NAME(Count);
DECLARE_CONST_NAME(DecodeParms);
DECLARE_CONST_NAME(Dests);
DECLARE_CONST_NAME(DeveloperExtensions);
DECLARE_CONST_NAME(EarlyChange);
DECLARE_CONST_NAME(Extends);
DECLARE_CONST_NAME(ExtensionLevel);
DECLARE_CONST_NAME(Extensions);
DECLARE_CONST_NAME(Filter);
DECLARE_CONST_NAME(First);
DECLARE_CONST_NAME(FlateDecode);
DECLARE_CONST_NAME(GoTo);
DECLARE_CONST_NAME(GoToR);
DECLARE_CONST_NAME(Index);
DECLARE_CONST_NAME(Kids);
DECLARE_CONST_NAME(Lang);
DECLARE_CONST_NAME(Launch);
DECLARE_CONST_NAME(Legal);
DECLARE_CONST_NAME(Length);
DECLARE_CONST_NAME(Limits);
DECLARE_CONST_NAME(MediaBox);
DECLARE_CONST_NAME(Metadata);
DECLARE_CONST_NAME(N);
DECLARE_CONST_NAME(Named);
DECLARE_CONST_NAME(Names);
DECLARE_CONST_NAME(NeedsRendering);
DECLARE_CONST_NAME(Nums);
DECLARE_CONST_NAME(OCProperties);
DECLARE_CONST_NAME(ObjStm);
DECLARE_CONST_NAME(OpenAction);
DECLARE_CONST_NAME(Outlines);
DECLARE_CONST_NAME(OutputIntents);
DECLARE_CONST_NAME(P);
DECLARE_CONST_NAME(Page);
DECLARE_CONST_NAME(PageLabel);
DECLARE_CONST_NAME(PageLabels);
DECLARE_CONST_NAME(PageLayout);
DECLARE_CONST_NAME(PageMode);
DECLARE_CONST_NAME(Pages);
DECLARE_CONST_NAME(Parent);
DECLARE_CONST_NAME(Perms);
DECLARE_CONST_NAME(PieceInfo);
DECLARE_CONST_NAME(Predictor);
DECLARE_CONST_NAME(Prev);
DECLARE_CONST_NAME(Requirements);
DECLARE_CONST_NAME(Resources);
DECLARE_CONST_NAME(Root);
DECLARE_CONST_NAME(S);
DECLARE_CONST_NAME(St);
DECLARE_CONST_NAME(Size);
DECLARE_CONST_NAME(SinglePage);
DECLARE_CONST_NAME(OneColumn);
DECLARE_CONST_NAME(TwoColumnLeft);
DECLARE_CONST_NAME(TwoColumnRight);
DECLARE_CONST_NAME(TwoPageLeft);
DECLARE_CONST_NAME(TwoPageRight);
DECLARE_CONST_NAME(SpiderInfo);
DECLARE_CONST_NAME(StructTreeRoot);
DECLARE_CONST_NAME(Threads);
DECLARE_CONST_NAME(Type);
DECLARE_CONST_NAME(URI);
DECLARE_CONST_NAME(Version);
DECLARE_CONST_NAME(ViewerPreferences);
DECLARE_CONST_NAME(W);
DECLARE_CONST_NAME(XRefStm);
DECLARE_CONST_NAME(HideToolbar);
DECLARE_CONST_NAME(HideMenubar);
DECLARE_CONST_NAME(HideWindowUI);
DECLARE_CONST_NAME(FitWindow);
DECLARE_CONST_NAME(CenterWindow);
DECLARE_CONST_NAME(DisplayDocTitle);
DECLARE_CONST_NAME(NonFullScreenPageMode);
DECLARE_CONST_NAME(Direction);
DECLARE_CONST_NAME(ViewArea);
DECLARE_CONST_NAME(ViewClip);
DECLARE_CONST_NAME(PrintArea);
DECLARE_CONST_NAME(PrintClip);
DECLARE_CONST_NAME(PrintScaling);
DECLARE_CONST_NAME(Duplex);
DECLARE_CONST_NAME(PickTrayByPDFSize);
DECLARE_CONST_NAME(PrintPageRange);
DECLARE_CONST_NAME(NumCopies);
DECLARE_CONST_NAME(UseNone);
DECLARE_CONST_NAME(UseOutlines);
DECLARE_CONST_NAME(UseThumbs);
DECLARE_CONST_NAME(UseOC);
DECLARE_CONST_NAME(L2R);
DECLARE_CONST_NAME(R2L);
DECLARE_CONST_NAME(AppDefault);
DECLARE_CONST_NAME(None);
DECLARE_CONST_NAME(Simplex);
DECLARE_CONST_NAME(DuplexFlipShortEdge);
DECLARE_CONST_NAME(DuplexFlipLongEdge);
DECLARE_CONST_NAME(FullScreen);
DECLARE_CONST_NAME(UseAttachments);
DECLARE_CONST_NAME(Last);
DECLARE_CONST_NAME(Next);
DECLARE_CONST_NAME(Dest);
DECLARE_CONST_NAME(C);
DECLARE_CONST_NAME(F);
DECLARE_CONST_NAME(U);
DECLARE_CONST_NAME(O);
DECLARE_CONST_NAME(R);
DECLARE_CONST_NAME(V);
DECLARE_CONST_NAME(ID);
DECLARE_CONST_NAME(Standard);
DECLARE_CONST_NAME(Title);
DECLARE_CONST_NAME(Encrypt);
DECLARE_CONST_NAME(CF);
DECLARE_CONST_NAME(StmF);
DECLARE_CONST_NAME(StrF);
DECLARE_CONST_NAME(EFF);
DECLARE_CONST_NAME(CFM);
DECLARE_CONST_NAME(V2);
DECLARE_CONST_NAME(AESV2);
DECLARE_CONST_NAME(AESV3);
DECLARE_CONST_NAME(StdCF);
DECLARE_CONST_NAME(Crypt);
DECLARE_CONST_NAME(Identity);
DECLARE_CONST_NAME(Name);
DECLARE_CONST_NAME(SubFilter);
DECLARE_CONST_NAME(Recipients);
DECLARE_CONST_NAME(DefaultCryptFilter);
DECLARE_CONST_NAME(AuthEvent);
DECLARE_CONST_NAME(DocOpen);
DECLARE_CONST_NAME(EncryptMetadata);
DECLARE_CONST_NAME(OE);
DECLARE_CONST_NAME(UE);
DECLARE_CONST_NAME(Info);
DECLARE_CONST_NAME(Author);
DECLARE_CONST_NAME(Subject);
DECLARE_CONST_NAME(Keywords);
DECLARE_CONST_NAME(Creator);
DECLARE_CONST_NAME(Producer);
DECLARE_CONST_NAME(CreationDate);
DECLARE_CONST_NAME(ModDate);
DECLARE_CONST_NAME(Trapped);
DECLARE_CONST_NAME(Unknown);
DECLARE_CONST_NAME(True);
DECLARE_CONST_NAME(False);
DECLARE_CONST_NAME(DCTDecode);
DECLARE_CONST_NAME(LZWDecode);
DECLARE_CONST_NAME(RunLengthDecode);
DECLARE_CONST_NAME(JS);
DECLARE_CONST_NAME(JPXDecode);
DECLARE_CONST_NAME(JavaScript);
DECLARE_CONST_NAME(XYZ);
DECLARE_CONST_NAME(Fit);
DECLARE_CONST_NAME(FitH);
DECLARE_CONST_NAME(FitV);
DECLARE_CONST_NAME(FitR);
DECLARE_CONST_NAME(FitB);
DECLARE_CONST_NAME(FitBH);
DECLARE_CONST_NAME(FitBV);
DECLARE_CONST_NAME(Subtype);
DECLARE_CONST_NAME(Annot);
DECLARE_CONST_NAME(Annots);
DECLARE_CONST_NAME(Link);
DECLARE_CONST_NAME(D);
DECLARE_CONST_NAME(Text);
DECLARE_CONST_NAME(FreeText);
DECLARE_CONST_NAME(Line);
DECLARE_CONST_NAME(Square);
DECLARE_CONST_NAME(Circle);
DECLARE_CONST_NAME(Polygon);
DECLARE_CONST_NAME(PolyLine);
DECLARE_CONST_NAME(Highlight);
DECLARE_CONST_NAME(Underline);
DECLARE_CONST_NAME(Squiggly);
DECLARE_CONST_NAME(StrikeOut);
DECLARE_CONST_NAME(Caret);
DECLARE_CONST_NAME(Ink);
DECLARE_CONST_NAME(Popup);
DECLARE_CONST_NAME(FileAttachment);
DECLARE_CONST_NAME(Sound);
DECLARE_CONST_NAME(Movie);
DECLARE_CONST_NAME(Widget);
DECLARE_CONST_NAME(Screen);
DECLARE_CONST_NAME(PrinterMark);
DECLARE_CONST_NAME(Watermark);
DECLARE_CONST_NAME(Redact);
DECLARE_CONST_NAME(XRef);
DECLARE_CONST_NAME(Font);
DECLARE_CONST_NAME(Type0);
DECLARE_CONST_NAME(Type1);
DECLARE_CONST_NAME(MMType1);
DECLARE_CONST_NAME(Type3);
DECLARE_CONST_NAME(TrueType);
DECLARE_CONST_NAME(CIDFontType0);
DECLARE_CONST_NAME(CIDFontType2);
DECLARE_CONST_NAME(ToUnicode);
DECLARE_CONST_NAME(CIDSystemInfo);
DECLARE_CONST_NAME(CMapName);
DECLARE_CONST_NAME(CMapType);
DECLARE_CONST_NAME(CMap);
DECLARE_CONST_NAME(Registry);
DECLARE_CONST_NAME(Ordering);
DECLARE_CONST_NAME(Supplement);
DECLARE_CONST_NAME(Ff);
DECLARE_CONST_NAME(FT);
DECLARE_CONST_NAME(Btn);
DECLARE_CONST_NAME(Tx);
DECLARE_CONST_NAME(Ch);
DECLARE_CONST_NAME(Sig);
DECLARE_CONST_NAME(Fields);
DECLARE_CONST_NAME(NeedAppearances);
DECLARE_CONST_NAME(DV);
DECLARE_CONST_NAME(TU);
DECLARE_CONST_NAME(Opt);
DECLARE_CONST_NAME(MaxLen);
DECLARE_CONST_NAME(AP);
DECLARE_CONST_NAME(AS);
DECLARE_CONST_NAME(ByteRange);
DECLARE_CONST_NAME(Reason);
DECLARE_CONST_NAME(Location);
DECLARE_CONST_NAME(M);
DECLARE_CONST_NAME(ContactInfo);
DECLARE_CONST_NAME(Cert);

// Signature references and permissions, see Tables 253, 254 and 258
DECLARE_CONST_NAME(Reference);
DECLARE_CONST_NAME(TransformMethod);
DECLARE_CONST_NAME(TransformParams);
DECLARE_CONST_NAME(DocMDP);

DECLARE_CONST_NAME(BaseFont);
DECLARE_CONST_NAME(Width);
DECLARE_CONST_NAME(Height);
DECLARE_CONST_NAME(ColorSpace);
DECLARE_CONST_NAME(RGB);
DECLARE_CONST_NAME(G);
DECLARE_CONST_NAME(CMYK);

// Inline image abbreviations, see 8.9.7
DECLARE_CONST_NAME(DP);
DECLARE_CONST_NAME(AHx);
DECLARE_CONST_NAME(A85);
DECLARE_CONST_NAME(LZW);
DECLARE_CONST_NAME(Fl);
DECLARE_CONST_NAME(RL);
DECLARE_CONST_NAME(CCF);
DECLARE_CONST_NAME(DCT);
DECLARE_CONST_NAME(DeviceRGB);
DECLARE_CONST_NAME(DeviceGray);
DECLARE_CONST_NAME(DeviceCMYK);
DECLARE_CONST_NAME(XObject);
DECLARE_CONST_NAME(Image);
DECLARE_CONST_NAME(ProcSet);
DECLARE_CONST_NAME(SigFlags);
DECLARE_CONST_NAME(Rect);
DECLARE_CONST_NAME(T);
DECLARE_CONST_NAME(QuadPoints);
DECLARE_CONST_NAME(DA);
DECLARE_CONST_NAME(Q);
DECLARE_CONST_NAME(Open);
DECLARE_CONST_NAME(IC);
DECLARE_CONST_NAME(InkList);
DECLARE_CONST_NAME(Form);
DECLARE_CONST_NAME(FormType);
DECLARE_CONST_NAME(PS);
DECLARE_CONST_NAME(BBox);
DECLARE_CONST_NAME(Matrix);
DECLARE_CONST_NAME(MK);
DECLARE_CONST_NAME(DR);

// Markup annotation entries, see Table 170
DECLARE_CONST_NAME(IRT);
DECLARE_CONST_NAME(RT);

// Text annotation entries, see Table 172
DECLARE_CONST_NAME(State);
DECLARE_CONST_NAME(StateModel);

// Appearance characteristics dictionary entries, see Table 189
DECLARE_CONST_NAME(BC);
DECLARE_CONST_NAME(BG);
DECLARE_CONST_NAME(CA);
DECLARE_CONST_NAME(RC);
DECLARE_CONST_NAME(AC);

// Page object entries, see Table 30
DECLARE_CONST_NAME(CropBox);
DECLARE_CONST_NAME(BleedBox);
DECLARE_CONST_NAME(TrimBox);
DECLARE_CONST_NAME(ArtBox);
DECLARE_CONST_NAME(Rotate);
DECLARE_CONST_NAME(UserUnit);
DECLARE_CONST_NAME(Group);

// Transparency group attributes, see Table 147
DECLARE_CONST_NAME(Transparency);
DECLARE_CONST_NAME(CS);
DECLARE_CONST_NAME(I);
DECLARE_CONST_NAME(K);
