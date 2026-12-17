#include "test.h"

error_type process_document(DocumentHandle* document, int nested) {
    CatalogHandle* catalog = NULL;
    DocumentInfoHandle* info = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS(Document_GetCatalog(document, &catalog));
    RETURN_ERROR_IF_NOT_SUCCESS(process_catalog(catalog, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(Catalog_Release(catalog));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Document_GetDocumentInfo(document, &info),
        process_document_info(info, nested + 1),
        DocumentInfo_Release(info));

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_object(ContentObjectHandle* obj, int nested) {
    ContentObjectType type;
    ContentObjectTextHandle* text_object = NULL;
    ContentObjectInlineImageHandle* image_object = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS(ContentObject_GetObjectType(obj, &type));
    switch (type) {
        case ContentObjectType_Text:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectText_FromContentObject(obj, &text_object));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_object_text(text_object, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectText_Release(text_object));
            break;
        case ContentObjectType_InlineImage:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectInlineImage_FromContentObject(obj, &image_object));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_object_inline_image(image_object, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectInlineImage_Release(image_object));
            break;
        default:
            print_spaces(nested + 1);
            print_text("Unrecognized content object type\n");
            return VANILLAPDF_TEST_ERROR_FAILURE;
    }

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_object_inline_image(ContentObjectInlineImageHandle* obj, int nested) {
    DictionaryObjectHandle* dictionary = NULL;
    BufferHandle* data = NULL;

    print_spaces(nested);
    print_text("Inline image object begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectInlineImage_GetDictionary(obj, &dictionary));
    RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectInlineImage_GetData(obj, &data));

    RETURN_ERROR_IF_NOT_SUCCESS(process_dictionary(dictionary, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(process_buffer(data, nested + 1));

    RETURN_ERROR_IF_NOT_SUCCESS(DictionaryObject_Release(dictionary));
    RETURN_ERROR_IF_NOT_SUCCESS(Buffer_Release(data));

    print_spaces(nested);
    print_text("Inline image object end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_object_text(ContentObjectTextHandle* obj, int nested) {
    size_type i = 0;
    size_type size = 0;

    print_spaces(nested);
    print_text("Text object begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectText_GetOperationsSize(obj, &size));

    print_spaces(nested + 1);
    unsigned long long converted_size = size;
    print_text("Operations: %llu\n", converted_size);

    for (i = 0; i < size; ++i) {
        ContentOperationHandle* operation = NULL;
        RETURN_ERROR_IF_NOT_SUCCESS(ContentObjectText_GetOperationAt(obj, i, &operation));
        RETURN_ERROR_IF_NOT_SUCCESS(process_content_operation(operation, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(ContentOperation_Release(operation));
    }

    print_spaces(nested);
    print_text("Text object end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_operation(ContentOperationHandle* obj, int nested) {
    ContentOperationType type = ContentOperationType_Undefined;
    ContentOperationGenericHandle* generic_operation = NULL;
    ContentOperationTextShowHandle* text_show_operation = NULL;
    ContentOperationTextFontHandle* text_font_operation = NULL;
    ContentOperationTextShowArrayHandle* text_show_array_operation = NULL;
    ContentOperationEndTextHandle* end_text_operation = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperation_GetOperationType(obj, &type));
    switch (type) {
        case ContentOperationType_Generic:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationGeneric_FromContentOperation(obj, &generic_operation));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_operation_generic(generic_operation, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationGeneric_Release(generic_operation));
            break;
        case ContentOperationType_TextShow:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextShow_FromContentOperation(obj, &text_show_operation));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_operation_textshow(text_show_operation, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextShow_Release(text_show_operation));
            break;
        case ContentOperationType_TextFont:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextFont_FromContentOperation(obj, &text_font_operation));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_operation_textfont(text_font_operation, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextFont_Release(text_font_operation));
            break;
        case ContentOperationType_TextShowArray:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextShowArray_FromContentOperation(obj, &text_show_array_operation));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_operation_textshowarray(text_show_array_operation, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextShowArray_Release(text_show_array_operation));
            break;
        case ContentOperationType_EndText:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationEndText_FromContentOperation(obj, &end_text_operation));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_operation_endtext(end_text_operation, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationEndText_Release(end_text_operation));
            break;
        default:
            print_spaces(nested + 1);
            print_text("Unrecognized content operation type\n");
            return VANILLAPDF_TEST_ERROR_FAILURE;
    }

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_operation_generic(ContentOperationGenericHandle* obj, int nested) {
    size_type i = 0;
    size_type size = 0;
    ContentOperatorHandle* oper = NULL;

    print_spaces(nested);
    print_text("Generic content operation begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationGeneric_GetOperator(obj, &oper));
    RETURN_ERROR_IF_NOT_SUCCESS(process_content_operator(oper, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperator_Release(oper));

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationGeneric_GetOperandsSize(obj, &size));

    print_spaces(nested + 1);
    unsigned long long converted_size = size;
    print_text("Operands: %llu\n", converted_size);

    for (i = 0; i < size; ++i) {
        ObjectHandle* operand = NULL;
        RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationGeneric_GetOperandAt(obj, i, &operand));
        RETURN_ERROR_IF_NOT_SUCCESS(process_object(operand, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(Object_Release(operand));
    }

    print_spaces(nested);
    print_text("Generic content operation end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_operation_endtext(ContentOperationEndTextHandle* obj, int nested) {
    print_spaces(nested);
    print_text("Content operation: ET\n");

    // This object has no more properties
    UNUSED(obj);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_operation_textshowarray(ContentOperationTextShowArrayHandle* obj, int nested) {
    ArrayObjectHandle* items_handle = NULL;

    print_spaces(nested);
    print_text("Text show array operation begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextShowArray_GetValue(obj, &items_handle));
    RETURN_ERROR_IF_NOT_SUCCESS(process_array(items_handle, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(ArrayObject_Release(items_handle));

    print_spaces(nested);
    print_text("Text show array operation end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_operation_textfont(ContentOperationTextFontHandle* obj, int nested) {
    NameObjectHandle* font_name = NULL;
    RealObjectHandle* font_scale = NULL;

    print_spaces(nested);
    print_text("Text font operation begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextFont_GetName(obj, &font_name));
    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextFont_GetScale(obj, &font_scale));
    RETURN_ERROR_IF_NOT_SUCCESS(process_name(font_name, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(process_real(font_scale, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(NameObject_Release(font_name));
    RETURN_ERROR_IF_NOT_SUCCESS(RealObject_Release(font_scale));

    print_spaces(nested);
    print_text("Text font operation end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_operation_textshow(ContentOperationTextShowHandle* obj, int nested) {
    StringObjectHandle* str = NULL;

    print_spaces(nested);
    print_text("Text show operation begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperationTextShow_GetValue(obj, &str));
    RETURN_ERROR_IF_NOT_SUCCESS(process_string(str, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(StringObject_Release(str));

    print_spaces(nested);
    print_text("Text show operation end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_operator(ContentOperatorHandle* obj, int nested) {
    ContentOperatorType type;
    BufferHandle* buffer = NULL;

    print_spaces(nested);
    print_text("Content operator begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperator_GetOperatorType(obj, &type));

    print_spaces(nested + 1);
    print_text("Type: %d\n", type);

    RETURN_ERROR_IF_NOT_SUCCESS(ContentOperator_GetValue(obj, &buffer));
    RETURN_ERROR_IF_NOT_SUCCESS(process_buffer(buffer, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(Buffer_Release(buffer));

    print_spaces(nested);
    print_text("Content operator end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_instruction(ContentInstructionHandle* obj, int nested) {
    ContentInstructionType type;
    ContentObjectHandle* object_handle = NULL;
    ContentOperationHandle* operation_handle = NULL;

    print_spaces(nested);
    print_text("Content instruction\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentInstruction_GetInstructionType(obj, &type));
    switch (type) {
        case ContentInstructionType_Object:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentObject_FromInstruction(obj, &object_handle));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_object(object_handle, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentObject_Release(object_handle));
            break;
        case ContentInstructionType_Operation:
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperation_FromInstruction(obj, &operation_handle));
            RETURN_ERROR_IF_NOT_SUCCESS(process_content_operation(operation_handle, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ContentOperation_Release(operation_handle));
            break;
        default:
            print_spaces(nested + 1);
            print_text("Unrecognized content instruction type\n");
            return VANILLAPDF_TEST_ERROR_FAILURE;
    }

    print_spaces(nested);
    print_text("Content instruction end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_content_instruction_collection(ContentInstructionCollectionHandle* obj, int nested) {
    size_type i = 0;
    size_type size = 0;

    print_spaces(nested);
    print_text("Contents begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ContentInstructionCollection_GetSize(obj, &size));

    print_spaces(nested + 1);
    unsigned long long converted_size = size;
    print_text("Size: %llu\n", converted_size);

    for (i = 0; i < size; ++i) {
        ContentInstructionHandle* instruction = NULL;
        RETURN_ERROR_IF_NOT_SUCCESS(ContentInstructionCollection_At(obj, i, &instruction));
        RETURN_ERROR_IF_NOT_SUCCESS(process_content_instruction(instruction, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(ContentInstruction_Release(instruction));
    }

    print_spaces(nested);
    print_text("Contents end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_contents(PageContentsHandle* obj, int nested) {
    ContentInstructionCollectionHandle* instruction_collection = NULL;

    print_spaces(nested);
    print_text("Contents begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(PageContents_GetInstructionCollection(obj, &instruction_collection));
    RETURN_ERROR_IF_NOT_SUCCESS(process_content_instruction_collection(instruction_collection, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(ContentInstructionCollection_Release(instruction_collection));

    print_spaces(nested);
    print_text("Contents end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_font_map(FontMapHandle* obj, int nested) {
    print_spaces(nested);
    print_text("Font map begin\n");

    // TODO font map properties
    UNUSED(obj);

    print_spaces(nested);
    print_text("Font map end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_resource_dictionary(ResourceDictionaryHandle* obj, int nested) {
    FontMapHandle* font_map = NULL;

    print_spaces(nested);
    print_text("Resource dictionary begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ResourceDictionary_GetFontMap(obj, &font_map),
        process_font_map(font_map, nested + 1),
        FontMap_Release(font_map));

    print_spaces(nested);
    print_text("Resource dictionary end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_rectangle(RectangleHandle* obj, int nested) {
    real_type lower_left_x = 0;
    real_type lower_left_y = 0;
    real_type upper_right_x = 0;
    real_type upper_right_y = 0;

    print_spaces(nested);
    print_text("Rectangle begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(Rectangle_GetLowerLeftXReal(obj, &lower_left_x));
    RETURN_ERROR_IF_NOT_SUCCESS(Rectangle_GetLowerLeftYReal(obj, &lower_left_y));
    RETURN_ERROR_IF_NOT_SUCCESS(Rectangle_GetUpperRightXReal(obj, &upper_right_x));
    RETURN_ERROR_IF_NOT_SUCCESS(Rectangle_GetUpperRightYReal(obj, &upper_right_y));

    print_spaces(nested + 1); print_text("Lower left X: %g\n", lower_left_x);
    print_spaces(nested + 1); print_text("Lower left Y: %g\n", lower_left_y);
    print_spaces(nested + 1); print_text("Upper right X: %g\n", upper_right_x);
    print_spaces(nested + 1); print_text("Upper right Y: %g\n", upper_right_y);

    print_spaces(nested);
    print_text("Rectangle end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_matrix(MatrixHandle* obj, int nested) {
    real_type a = 0;
    real_type b = 0;
    real_type c = 0;
    real_type d = 0;
    real_type e = 0;
    real_type f = 0;

    print_spaces(nested);
    print_text("Matrix begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(Matrix_GetA(obj, &a));
    RETURN_ERROR_IF_NOT_SUCCESS(Matrix_GetB(obj, &b));
    RETURN_ERROR_IF_NOT_SUCCESS(Matrix_GetC(obj, &c));
    RETURN_ERROR_IF_NOT_SUCCESS(Matrix_GetD(obj, &d));
    RETURN_ERROR_IF_NOT_SUCCESS(Matrix_GetE(obj, &e));
    RETURN_ERROR_IF_NOT_SUCCESS(Matrix_GetF(obj, &f));

    print_spaces(nested + 1); print_text("A: %g\n", a);
    print_spaces(nested + 1); print_text("B: %g\n", b);
    print_spaces(nested + 1); print_text("C: %g\n", c);
    print_spaces(nested + 1); print_text("D: %g\n", d);
    print_spaces(nested + 1); print_text("E: %g\n", e);
    print_spaces(nested + 1); print_text("F: %g\n", f);

    print_spaces(nested);
    print_text("Matrix end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_color(ColorHandle* obj, int nested) {
    ColorSpaceType color_space = ColorSpace_Transparent;
    real_type gray = 0;
    real_type red = 0;
    real_type green = 0;
    real_type blue = 0;
    real_type cyan = 0;
    real_type magenta = 0;
    real_type yellow = 0;
    real_type black = 0;

    print_spaces(nested);
    print_text("Color begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(Color_GetColorSpace(obj, &color_space));

    switch (color_space) {
        case ColorSpace_Transparent:
            print_spaces(nested + 1);
            print_text("Transparent\n");
            break;

        case ColorSpace_DeviceGray:
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetGray(obj, &gray));
            print_spaces(nested + 1); print_text("Gray: %g\n", gray);
            break;

        case ColorSpace_DeviceRGB:
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetRed(obj, &red));
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetGreen(obj, &green));
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetBlue(obj, &blue));
            print_spaces(nested + 1); print_text("Red: %g\n", red);
            print_spaces(nested + 1); print_text("Green: %g\n", green);
            print_spaces(nested + 1); print_text("Blue: %g\n", blue);
            break;

        case ColorSpace_DeviceCMYK:
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetCyan(obj, &cyan));
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetMagenta(obj, &magenta));
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetYellow(obj, &yellow));
            RETURN_ERROR_IF_NOT_SUCCESS(Color_GetBlack(obj, &black));
            print_spaces(nested + 1); print_text("Cyan: %g\n", cyan);
            print_spaces(nested + 1); print_text("Magenta: %g\n", magenta);
            print_spaces(nested + 1); print_text("Yellow: %g\n", yellow);
            print_spaces(nested + 1); print_text("Black: %g\n", black);
            break;

        default:
            print_spaces(nested + 1);
            print_text("Unrecognized color space\n");
            return VANILLAPDF_TEST_ERROR_FAILURE;
    }

    print_spaces(nested);
    print_text("Color end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_transparency_group_flag(const char* label, boolean_type value, int nested) {
    print_spaces(nested);
    print_text("%s: %d\n", label, value);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_transparency_group(TransparencyGroupHandle* obj, int nested) {
    boolean_type isolated = VANILLAPDF_RV_FALSE;
    boolean_type knockout = VANILLAPDF_RV_FALSE;

    print_spaces(nested);
    print_text("Transparency group begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(TransparencyGroup_GetIsolated(obj, &isolated),
        process_transparency_group_flag("Isolated", isolated, nested + 1));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(TransparencyGroup_GetKnockout(obj, &knockout),
        process_transparency_group_flag("Knockout", knockout, nested + 1));

    print_spaces(nested);
    print_text("Transparency group end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_form_xobject(FormXObjectHandle* obj, int nested) {
    RectangleHandle* bounding_box = NULL;
    MatrixHandle* matrix = NULL;
    ResourceDictionaryHandle* resources = NULL;
    TransparencyGroupHandle* group = NULL;

    print_spaces(nested);
    print_text("Form XObject begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FormXObject_GetGroup(obj, &group),
        process_transparency_group(group, nested + 1),
        TransparencyGroup_Release(group));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FormXObject_GetBoundingBox(obj, &bounding_box),
        process_rectangle(bounding_box, nested + 1),
        Rectangle_Release(bounding_box));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FormXObject_GetMatrix(obj, &matrix),
        process_matrix(matrix, nested + 1),
        Matrix_Release(matrix));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FormXObject_GetResources(obj, &resources),
        process_resource_dictionary(resources, nested + 1),
        ResourceDictionary_Release(resources));

    print_spaces(nested);
    print_text("Form XObject end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_appearance_characteristics(AppearanceCharacteristicsHandle* obj, int nested) {
    /* Rotation defaults to 0 degrees when the entry is absent (Table 189) */
    bigint_type rotation = 0;
    long long converted_rotation = 0;
    ColorHandle* border_color = NULL;
    ColorHandle* background_color = NULL;
    StringObjectHandle* normal_caption = NULL;
    StringObjectHandle* rollover_caption = NULL;
    StringObjectHandle* down_caption = NULL;

    print_spaces(nested);
    print_text("Appearance characteristics begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(AppearanceCharacteristics_GetRotation(obj, &rotation),
        VANILLAPDF_TEST_ERROR_SUCCESS);

    converted_rotation = rotation;
    print_spaces(nested + 1);
    print_text("Rotation: %lld\n", converted_rotation);

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(AppearanceCharacteristics_GetBorderColor(obj, &border_color),
        process_color(border_color, nested + 1),
        Color_Release(border_color));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(AppearanceCharacteristics_GetBackgroundColor(obj, &background_color),
        process_color(background_color, nested + 1),
        Color_Release(background_color));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(AppearanceCharacteristics_GetNormalCaption(obj, &normal_caption),
        process_string(normal_caption, nested + 1),
        StringObject_Release(normal_caption));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(AppearanceCharacteristics_GetRolloverCaption(obj, &rollover_caption),
        process_string(rollover_caption, nested + 1),
        StringObject_Release(rollover_caption));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(AppearanceCharacteristics_GetDownCaption(obj, &down_caption),
        process_string(down_caption, nested + 1),
        StringObject_Release(down_caption));

    print_spaces(nested);
    print_text("Appearance characteristics end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_widget_annotation(WidgetAnnotationHandle* obj, int nested) {
    AppearanceCharacteristicsHandle* characteristics = NULL;

    print_spaces(nested);
    print_text("Widget annotation begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(WidgetAnnotation_GetAppearanceCharacteristics(obj, &characteristics),
        process_appearance_characteristics(characteristics, nested + 1),
        AppearanceCharacteristics_Release(characteristics));

    print_spaces(nested);
    print_text("Widget annotation end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_link_annotation(LinkAnnotationHandle* obj, int nested) {
    DestinationHandle* destination = NULL;

    print_spaces(nested);
    print_text("Link annotation begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(LinkAnnotation_GetDestination(obj, &destination),
        process_destination(destination, nested + 1),
        Destination_Release(destination));

    print_spaces(nested);
    print_text("Link annotation end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_annotation_appearance(AnnotationHandle* obj, AppearanceType type, int nested) {
    FormXObjectHandle* appearance = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Annotation_GetAppearance(obj, type, &appearance),
        process_form_xobject(appearance, nested),
        FormXObject_Release(appearance));

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_annotation(AnnotationHandle* obj, int nested) {
    AnnotationType type;
    LinkAnnotationHandle* link_annotation = NULL;
    WidgetAnnotationHandle* widget_annotation = NULL;
    NameObjectHandle* appearance_state = NULL;

    print_spaces(nested);
    print_text("Annotation begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(Annotation_GetAnnotationType(obj, &type));

    /* The appearance dictionary is a common annotation entry (Table 164).
       A state-keyed slot resolves through /AS, so print it as well. */
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Annotation_GetAppearanceState(obj, &appearance_state),
        process_name(appearance_state, nested + 1),
        NameObject_Release(appearance_state));

    RETURN_ERROR_IF_NOT_SUCCESS(process_annotation_appearance(obj, AppearanceType_Normal, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(process_annotation_appearance(obj, AppearanceType_Rollover, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(process_annotation_appearance(obj, AppearanceType_Down, nested + 1));

    switch (type) {
        case AnnotationType_Link:
            RETURN_ERROR_IF_NOT_SUCCESS(LinkAnnotation_FromBaseAnnotation(obj, &link_annotation));
            RETURN_ERROR_IF_NOT_SUCCESS(process_link_annotation(link_annotation, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(LinkAnnotation_Release(link_annotation));
            break;

        case AnnotationType_Widget:
            RETURN_ERROR_IF_NOT_SUCCESS(WidgetAnnotation_FromBaseAnnotation(obj, &widget_annotation));
            RETURN_ERROR_IF_NOT_SUCCESS(process_widget_annotation(widget_annotation, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(WidgetAnnotation_Release(widget_annotation));
            break;

        case AnnotationType_Text:
        case AnnotationType_FreeText:
        case AnnotationType_Line:
        case AnnotationType_Square:
        case AnnotationType_Circle:
        case AnnotationType_Polygon:
        case AnnotationType_PolyLine:
        case AnnotationType_Highlight:
        case AnnotationType_Underline:
        case AnnotationType_Squiggly:
        case AnnotationType_StrikeOut:
        case AnnotationType_RubberStamp:
        case AnnotationType_Caret:
        case AnnotationType_Ink:
        case AnnotationType_Popup:
        case AnnotationType_FileAttachment:
        case AnnotationType_Sound:
        case AnnotationType_Movie:
        case AnnotationType_Screen:
        case AnnotationType_PrinterMark:
        case AnnotationType_TrapNetwork:
        case AnnotationType_Watermark:
        case AnnotationType_TripleD:
        case AnnotationType_Redaction:
            print_spaces(nested + 1);
            print_text("Type: %d\n", type);
            break;

        default:
            print_spaces(nested + 1);
            print_text("Unrecognized annotation type\n");
            return VANILLAPDF_TEST_ERROR_FAILURE;
    }

    print_spaces(nested);
    print_text("Annotation end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_annotations(PageAnnotationsHandle* obj, int nested) {
    size_type annotation_count = 0;
    size_type i = 0;

    print_spaces(nested);
    print_text("Page annotations begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(PageAnnotations_GetSize(obj, &annotation_count));

    for (i = 0; i < annotation_count; ++i) {
        AnnotationHandle* annotation = NULL;

        RETURN_ERROR_IF_NOT_SUCCESS(PageAnnotations_At(obj, i, &annotation));
        RETURN_ERROR_IF_NOT_SUCCESS(process_annotation(annotation, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(Annotation_Release(annotation));
    }

    print_spaces(nested);
    print_text("Page annotations end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_rotate(bigint_type rotate, int nested) {
    print_spaces(nested);
    print_text("Rotate: %lld\n", (long long) rotate);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_user_unit(real_type user_unit, int nested) {
    print_spaces(nested);
    print_text("User unit: %g\n", user_unit);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page(PageObjectHandle* obj, int nested) {
    PageContentsHandle* contents = NULL;
    RectangleHandle* media_box = NULL;
    RectangleHandle* crop_box = NULL;
    RectangleHandle* bleed_box = NULL;
    RectangleHandle* trim_box = NULL;
    RectangleHandle* art_box = NULL;
    bigint_type rotate = 0;
    real_type user_unit = 0;
    TransparencyGroupHandle* group = NULL;
    PageAnnotationsHandle* annotations = NULL;
    ResourceDictionaryHandle* page_resources = NULL;

    print_spaces(nested);
    print_text("Page begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetContents(obj, &contents),
        process_page_contents(contents, nested + 1),
        PageContents_Release(contents));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetMediaBox(obj, &media_box),
        process_rectangle(media_box, nested + 1),
        Rectangle_Release(media_box));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetCropBox(obj, &crop_box),
        process_rectangle(crop_box, nested + 1),
        Rectangle_Release(crop_box));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetBleedBox(obj, &bleed_box),
        process_rectangle(bleed_box, nested + 1),
        Rectangle_Release(bleed_box));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetTrimBox(obj, &trim_box),
        process_rectangle(trim_box, nested + 1),
        Rectangle_Release(trim_box));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetArtBox(obj, &art_box),
        process_rectangle(art_box, nested + 1),
        Rectangle_Release(art_box));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(PageObject_GetRotate(obj, &rotate),
        process_page_rotate(rotate, nested + 1));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(PageObject_GetUserUnit(obj, &user_unit),
        process_page_user_unit(user_unit, nested + 1));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetGroup(obj, &group),
        process_transparency_group(group, nested + 1),
        TransparencyGroup_Release(group));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetAnnotations(obj, &annotations),
        process_page_annotations(annotations, nested + 1),
        PageAnnotations_Release(annotations));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageObject_GetResources(obj, &page_resources),
        process_resource_dictionary(page_resources, nested + 1),
        ResourceDictionary_Release(page_resources));

    print_spaces(nested);
    print_text("Page end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_extensions(DeveloperExtensionsHandle* extensions, int nested) {
    boolean_type boolean = VANILLAPDF_RV_FALSE;
    DeveloperExtensionsIteratorHandle* iterator = NULL;

    print_spaces(nested);
    print_text("Developer extensions begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtensions_GetIterator(extensions, &iterator));
    while (VANILLAPDF_ERROR_SUCCESS == DeveloperExtensionsIterator_IsValid(iterator, &boolean)
        && VANILLAPDF_RV_TRUE == boolean) {
        NameObjectHandle* key = NULL;
        DeveloperExtensionHandle* value = NULL;

        print_spaces(nested);
        print_text("Pair:\n");

        RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtensionsIterator_GetKey(iterator, &key));
        RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtensionsIterator_GetValue(iterator, &value));

        RETURN_ERROR_IF_NOT_SUCCESS(process_name(key, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(process_extension(value, nested + 1));

        RETURN_ERROR_IF_NOT_SUCCESS(NameObject_Release(key));
        RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtension_Release(value));

        print_spaces(nested);
        print_text("EndPair\n");

        RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtensionsIterator_Next(iterator));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtensionsIterator_Release(iterator));

    print_spaces(nested);
    print_text("Developer extensions End\n");
    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_extension(DeveloperExtensionHandle* extension, int nested) {
    IntegerObjectHandle* level = NULL;
    PDFVersion base_version = PDFVersion_Undefined;

    print_spaces(nested);
    print_text("Developer extensions begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtension_GetBaseVersion(extension, &base_version));
    RETURN_ERROR_IF_NOT_SUCCESS(DeveloperExtension_GetExtensionLevel(extension, &level));

    RETURN_ERROR_IF_NOT_SUCCESS(process_version(base_version, nested + 1));

    print_spaces(nested + 1);
    print_text("Extensions level begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(process_integer(level, nested + 2));

    print_spaces(nested + 1);
    print_text("Extensions level end\n");

    RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_Release(level));

    print_spaces(nested);
    print_text("Developer extensions end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_named_destinations(NamedDestinationsHandle* obj, int nested) {
    print_spaces(nested);
    print_text("Named destinations begin\n");

    // TODO Name destinations needs iterator
    UNUSED(obj);

    print_spaces(nested);
    print_text("Named destinations end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_xyz_destination(XYZDestinationHandle* obj, int nested) {
    ObjectHandle* left = NULL;
    ObjectHandle* top = NULL;
    ObjectHandle* zoom = NULL;

    print_spaces(nested);
    print_text("XYZ destination begin\n");

    // Test XYZ-specific parameters (these may return VANILLAPDF_ERROR_OBJECT_MISSING if null)
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(XYZDestination_GetLeft(obj, &left),
        process_object(left, nested + 1),
        Object_Release(left));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(XYZDestination_GetTop(obj, &top),
        process_object(top, nested + 1),
        Object_Release(top));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(XYZDestination_GetZoom(obj, &zoom),
        process_object(zoom, nested + 1),
        Object_Release(zoom));

    print_spaces(nested);
    print_text("XYZ destination end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_fit_destination(FitDestinationHandle* obj, int nested) {
    print_spaces(nested);
    print_text("Fit destination processed\n");

    // This object has no more properties
    UNUSED(obj);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_fit_horizontal_destination(FitHorizontalDestinationHandle* obj, int nested) {
    ObjectHandle* top = NULL;

    print_spaces(nested);
    print_text("FitHorizontal destination begin\n");

    // Test FitH-specific parameters
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitHorizontalDestination_GetTop(obj, &top),
        process_object(top, nested + 1),
        Object_Release(top));

    print_spaces(nested);
    print_text("FitHorizontal destination end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_fit_vertical_destination(FitVerticalDestinationHandle* obj, int nested) {
    ObjectHandle* left = NULL;

    print_spaces(nested);
    print_text("FitVertical destination begin\n");

    // Test FitV-specific parameters
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitVerticalDestination_GetLeft(obj, &left),
        process_object(left, nested + 1),
        Object_Release(left));

    print_spaces(nested);
    print_text("FitVertical destination end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_fit_rectangle_destination(FitRectangleDestinationHandle* obj, int nested) {
    ObjectHandle* left = NULL;
    ObjectHandle* bottom = NULL;
    ObjectHandle* right = NULL;
    ObjectHandle* top = NULL;

    print_spaces(nested);
    print_text("FitRectangle destination begin\n");

    // Test FitR-specific parameters
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitRectangleDestination_GetLeft(obj, &left),
        process_object(left, nested + 1),
        Object_Release(left));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitRectangleDestination_GetBottom(obj, &bottom),
        process_object(bottom, nested + 1),
        Object_Release(bottom));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitRectangleDestination_GetRight(obj, &right),
        process_object(right, nested + 1),
        Object_Release(right));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitRectangleDestination_GetTop(obj, &top),
        process_object(top, nested + 1),
        Object_Release(top));

    print_spaces(nested);
    print_text("FitRectangle destination end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_fit_bounding_box_destination(FitBoundingBoxDestinationHandle* obj, int nested) {
    print_spaces(nested);
    print_text("FitBoundingBox destination processed\n");

    // This object has no more properties
    UNUSED(obj);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_fit_bounding_box_horizontal_destination(FitBoundingBoxHorizontalDestinationHandle* obj, int nested) {
    ObjectHandle* top = NULL;

    print_spaces(nested);
    print_text("FitBoundingBoxHorizontal destination begin\n");

    // Test FitBH-specific parameters
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitBoundingBoxHorizontalDestination_GetTop(obj, &top),
        process_object(top, nested + 1),
        Object_Release(top));

    print_spaces(nested);
    print_text("FitBoundingBoxHorizontal destination end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_fit_bounding_box_vertical_destination(FitBoundingBoxVerticalDestinationHandle* obj, int nested) {
    ObjectHandle* left = NULL;

    print_spaces(nested);
    print_text("FitBoundingBoxVertical destination begin\n");

    // Test FitBV-specific parameters
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(FitBoundingBoxVerticalDestination_GetLeft(obj, &left),
        process_object(left, nested + 1),
        Object_Release(left));

    print_spaces(nested);
    print_text("FitBoundingBoxVertical destination end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_destination(DestinationHandle* obj, int nested) {
    ObjectHandle* page = NULL;
    DestinationType type;
    XYZDestinationHandle* xyz_dest = NULL;
    FitDestinationHandle* fit_dest = NULL;
    FitHorizontalDestinationHandle* fit_h_dest = NULL;
    FitVerticalDestinationHandle* fit_v_dest = NULL;
    FitRectangleDestinationHandle* fit_r_dest = NULL;
    FitBoundingBoxDestinationHandle* fit_b_dest = NULL;
    FitBoundingBoxHorizontalDestinationHandle* fit_bh_dest = NULL;
    FitBoundingBoxVerticalDestinationHandle* fit_bv_dest = NULL;

    print_spaces(nested);
    print_text("Destination begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(Destination_GetDestinationType(obj, &type));

    print_spaces(nested + 1);
    print_text("Type: %d\n", (int)type);

    RETURN_ERROR_IF_NOT_SUCCESS(Destination_GetPageNumber(obj, &page));
    RETURN_ERROR_IF_NOT_SUCCESS(process_object(page, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(Object_Release(page));

    // Test type-specific conversions and functionality
    switch (type) {
        case DestinationType_XYZ:
            RETURN_ERROR_IF_NOT_SUCCESS(XYZDestination_FromDestination(obj, &xyz_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_xyz_destination(xyz_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(XYZDestination_Release(xyz_dest));
            break;

        case DestinationType_Fit:
            RETURN_ERROR_IF_NOT_SUCCESS(FitDestination_FromDestination(obj, &fit_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_fit_destination(fit_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(FitDestination_Release(fit_dest));
            break;

        case DestinationType_FitHorizontal:
            RETURN_ERROR_IF_NOT_SUCCESS(FitHorizontalDestination_FromDestination(obj, &fit_h_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_fit_horizontal_destination(fit_h_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(FitHorizontalDestination_Release(fit_h_dest));
            break;

        case DestinationType_FitVertical:
            RETURN_ERROR_IF_NOT_SUCCESS(FitVerticalDestination_FromDestination(obj, &fit_v_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_fit_vertical_destination(fit_v_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(FitVerticalDestination_Release(fit_v_dest));
            break;

        case DestinationType_FitRectangle:
            RETURN_ERROR_IF_NOT_SUCCESS(FitRectangleDestination_FromDestination(obj, &fit_r_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_fit_rectangle_destination(fit_r_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(FitRectangleDestination_Release(fit_r_dest));
            break;

        case DestinationType_FitBoundingBox:
            RETURN_ERROR_IF_NOT_SUCCESS(FitBoundingBoxDestination_FromDestination(obj, &fit_b_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_fit_bounding_box_destination(fit_b_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(FitBoundingBoxDestination_Release(fit_b_dest));
            break;

        case DestinationType_FitBoundingBoxHorizontal:
            RETURN_ERROR_IF_NOT_SUCCESS(FitBoundingBoxHorizontalDestination_FromDestination(obj, &fit_bh_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_fit_bounding_box_horizontal_destination(fit_bh_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(FitBoundingBoxHorizontalDestination_Release(fit_bh_dest));
            break;

        case DestinationType_FitBoundingBoxVertical:
            RETURN_ERROR_IF_NOT_SUCCESS(FitBoundingBoxVerticalDestination_FromDestination(obj, &fit_bv_dest));
            RETURN_ERROR_IF_NOT_SUCCESS(process_fit_bounding_box_vertical_destination(fit_bv_dest, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(FitBoundingBoxVerticalDestination_Release(fit_bv_dest));
            break;

        default:
            print_spaces(nested + 1);
            print_text("ERROR: Unknown destination type: %d\n", (int)type);
            return VANILLAPDF_TEST_ERROR_FAILURE;
    }

    print_spaces(nested);
    print_text("Destination end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_catalog(CatalogHandle* catalog, int nested) {
    size_type i = 0;
    size_type size = 0;
    PageTreeHandle* pages = NULL;
    DeveloperExtensionsHandle* extensions = NULL;
    PageLabelsHandle* page_labels = NULL;
    ViewerPreferencesHandle* viewer_preferences = NULL;
    OutlineHandle* outlines = NULL;
    PDFVersion version = PDFVersion_Undefined;
    PageLayout page_layout = PageLayout_Undefined;
    NamedDestinationsHandle* named_destinations = NULL;
    InteractiveFormHandle* interactive_form = NULL;

    print_spaces(nested);
    print_text("Document catalog begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(Catalog_GetPages(catalog, &pages));
    RETURN_ERROR_IF_NOT_SUCCESS(PageTree_GetPageCount(pages, &size));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(Catalog_GetVersion(catalog, &version), process_version(version, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(Catalog_GetPageLayout(catalog, &page_layout), process_page_layout(page_layout, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Catalog_GetExtensions(catalog, &extensions),
        process_extensions(extensions, nested + 1),
        DeveloperExtensions_Release(extensions));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Catalog_GetPageLabels(catalog, &page_labels),
        process_page_labels(page_labels, size, nested + 1),
        PageLabels_Release(page_labels));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Catalog_GetViewerPreferences(catalog, &viewer_preferences),
        process_viewer_preferences(viewer_preferences, nested + 1),
        ViewerPreferences_Release(viewer_preferences));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Catalog_GetOutlines(catalog, &outlines),
        process_outline(outlines, nested + 1),
        Outline_Release(outlines));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Catalog_GetDestinations(catalog, &named_destinations),
        process_named_destinations(named_destinations, nested + 1),
        NamedDestinations_Release(named_destinations));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Catalog_GetAcroForm(catalog, &interactive_form),
        process_interactive_form(interactive_form, nested + 1),
        InteractiveForm_Release(interactive_form));

    for (i = 1; i <= size; ++i) {
        PageObjectHandle* page = NULL;
        RETURN_ERROR_IF_NOT_SUCCESS(PageTree_GetPage(pages, i, &page));
        RETURN_ERROR_IF_NOT_SUCCESS(process_page(page, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(PageObject_Release(page));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(PageTree_Release(pages));

    print_spaces(nested);
    print_text("Document catalog end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_trapped(DocumentTrappedType trapped, int nested) {
    print_spaces(nested);
    print_text("Trapped: %d\n", trapped);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_document_info(DocumentInfoHandle* obj, int nested) {
    StringObjectHandle* title = NULL;
    StringObjectHandle* author = NULL;
    StringObjectHandle* subject = NULL;
    StringObjectHandle* keywords = NULL;
    StringObjectHandle* creator = NULL;
    StringObjectHandle* producer = NULL;
    DateHandle* creation_date = NULL;
    DateHandle* modification_date = NULL;
    DocumentTrappedType trapped;

    print_spaces(nested);
    print_text("Document info begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetTitle(obj, &title),
        process_string(title, nested + 1),
        StringObject_Release(title));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetAuthor(obj, &author),
        process_string(author, nested + 1),
        StringObject_Release(author));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetSubject(obj, &subject),
        process_string(subject, nested + 1),
        StringObject_Release(subject));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetKeywords(obj, &keywords),
        process_string(keywords, nested + 1),
        StringObject_Release(keywords));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetCreator(obj, &creator),
        process_string(creator, nested + 1),
        StringObject_Release(creator));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetProducer(obj, &producer),
        process_string(producer, nested + 1),
        StringObject_Release(producer));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetCreationDate(obj, &creation_date),
        process_date(creation_date, nested + 1),
        Date_Release(creation_date));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DocumentInfo_GetModificationDate(obj, &modification_date),
        process_date(modification_date, nested + 1),
        Date_Release(modification_date));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(DocumentInfo_GetTrapped(obj, &trapped),
        process_trapped(trapped, nested + 1));

    print_spaces(nested);
    print_text("Document info end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

//! [Print date]
error_type process_date(DateHandle* obj, int nested) {
    integer_type year = 0;
    integer_type month = 0;
    integer_type day = 0;
    integer_type hour = 0;
    integer_type minute = 0;
    integer_type second = 0;
    TimezoneType timezone;
    integer_type hour_offset = 0;
    integer_type minute_offset = 0;

    print_spaces(nested);
    print_text("Date begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetYear(obj, &year));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetMonth(obj, &month));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetDay(obj, &day));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetHour(obj, &hour));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetMinute(obj, &minute));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetSecond(obj, &second));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetTimezone(obj, &timezone));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetHourOffset(obj, &hour_offset));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_GetMinuteOffset(obj, &minute_offset));

    print_spaces(nested + 1);
    if (timezone == TimezoneType_UTC) {
        print_text("%04d-%02d-%02d %02d:%02d:%02dZ\n",
            year, month, day,
            hour, minute, second);
    } else {
        char timezone_character;
        if (timezone == TimezoneType_Later) {
            timezone_character = '+';
        } else if (timezone == TimezoneType_Earlier) {
            timezone_character = '-';
        } else {
            print_text("Timezone is neither UTC, Earlier nor later\n");
            return VANILLAPDF_TEST_ERROR_FAILURE;
        }

        print_text("%04d-%02d-%02d %02d:%02d:%02d %c%02d:%02d\n",
            year, month, day,
            hour, minute, second,
            timezone_character, hour_offset, minute_offset);
    }

    print_spaces(nested);
    print_text("Date end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}
//! [Print date]

error_type process_outline(OutlineHandle* outline, int nested) {
    OutlineItemHandle* first = NULL;
    OutlineItemHandle* last = NULL;
    IntegerObjectHandle* count = NULL;

    print_spaces(nested);
    print_text("Document outline begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Outline_GetFirst(outline, &first),
        process_outline_item(first, nested + 1),
        OutlineItem_Release(first));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Outline_GetLast(outline, &last),
        process_outline_item(last, nested + 1),
        OutlineItem_Release(last));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Outline_GetCount(outline, &count),
        process_integer(count, nested + 1),
        IntegerObject_Release(count));

    print_spaces(nested);
    print_text("Document outline end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_outline_item(OutlineItemHandle* outline, int nested) {
    OutlineBaseHandle* parent = NULL;
    OutlineItemHandle* first = NULL;
    OutlineItemHandle* last = NULL;
    OutlineItemHandle* next = NULL;
    OutlineItemHandle* prev = NULL;
    IntegerObjectHandle* count = NULL;
    StringObjectHandle* title = NULL;
    OutlineItemColorHandle* color = NULL;
    OutlineItemFlagsHandle* flags = NULL;
    DestinationHandle* destination = NULL;

    print_spaces(nested);
    print_text("Document outline begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(OutlineItem_GetTitle(outline, &title));
    RETURN_ERROR_IF_NOT_SUCCESS(process_string(title, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(StringObject_Release(title));

    RETURN_ERROR_IF_NOT_SUCCESS(OutlineItem_GetParent(outline, &parent));
    RETURN_ERROR_IF_NOT_SUCCESS(process_outline_base(parent, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(OutlineBase_Release(parent));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetFirst(outline, &first),
        process_outline_item(first, nested + 1),
        OutlineItem_Release(first));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetLast(outline, &last),
        process_outline_item(last, nested + 1),
        OutlineItem_Release(last));

    // Prevent endless cycles and test previous without more processing
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetPrev(outline, &prev),
        // This is a little trick, it just passes trough the macro
        // We intentionally do not want to process this item
        VANILLAPDF_ERROR_SUCCESS,
        OutlineItem_Release(prev));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetNext(outline, &next),
        process_outline_item(next, nested + 1),
        OutlineItem_Release(next));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetCount(outline, &count),
        process_integer(count, nested + 1),
        IntegerObject_Release(count));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetColor(outline, &color),
        process_outline_item_color(color, nested + 1),
        OutlineItemColor_Release(color));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetFlags(outline, &flags),
        process_outline_item_flags(flags, nested + 1),
        OutlineItemFlags_Release(flags));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(OutlineItem_GetDestination(outline, &destination),
        process_destination(destination, nested + 1),
        Destination_Release(destination));

    print_spaces(nested);
    print_text("Document outline end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_outline_base(OutlineBaseHandle* outline, int nested) {
    OutlineType type;

    print_spaces(nested);
    print_text("Outline base begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(OutlineBase_GetOutlineType(outline, &type));

    print_spaces(nested + 1);
    print_text("Type: %d\n", type);

    print_spaces(nested);
    print_text("Outline base end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_outline_item_color(OutlineItemColorHandle* obj, int nested) {
    real_type red = 0;
    real_type green = 0;
    real_type blue = 0;

    print_spaces(nested);
    print_text("Outline item color begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(OutlineItemColor_GetRedValue(obj, &red));
    RETURN_ERROR_IF_NOT_SUCCESS(OutlineItemColor_GetGreenValue(obj, &green));
    RETURN_ERROR_IF_NOT_SUCCESS(OutlineItemColor_GetBlueValue(obj, &blue));

    print_spaces(nested + 1);
    print_text("Red: %g\n", red);
    print_spaces(nested + 1);
    print_text("Green: %g\n", green);
    print_spaces(nested + 1);
    print_text("Blue: %g\n", blue);

    print_spaces(nested);
    print_text("Outline item color end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_outline_item_flags(OutlineItemFlagsHandle* obj, int nested) {
    boolean_type is_italic = VANILLAPDF_RV_FALSE;
    boolean_type is_bold = VANILLAPDF_RV_FALSE;

    print_spaces(nested);
    print_text("Outline item flags begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(OutlineItemFlags_IsItalic(obj, &is_italic));
    RETURN_ERROR_IF_NOT_SUCCESS(OutlineItemFlags_IsBold(obj, &is_bold));

    print_spaces(nested + 1);
    print_text("Italic: %d\n", is_italic);

    print_spaces(nested + 1);
    print_text("Bold: %d\n", is_bold);

    print_spaces(nested);
    print_text("Outline item flags end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_labels(PageLabelsHandle* labels, size_type size, int nested) {
    size_type i = 0;

    print_spaces(nested);
    print_text("Page labels begin\n");

    for (i = 1; i <= size; ++i) {
        boolean_type contains = VANILLAPDF_RV_FALSE;
        PageLabelHandle* label = NULL;
        RETURN_ERROR_IF_NOT_SUCCESS(PageLabels_Contains(labels, i, &contains));
        if (VANILLAPDF_RV_TRUE != contains) {
            continue;
        }

        RETURN_ERROR_IF_NOT_SUCCESS(PageLabels_At(labels, i, &label));
        RETURN_ERROR_IF_NOT_SUCCESS(process_page_label(label, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(PageLabel_Release(label));
    }

    print_spaces(nested);
    print_text("Page labels end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_label(PageLabelHandle* label, int nested) {
    StringObjectHandle* p = NULL;
    IntegerObjectHandle* st = NULL;
    NumberingStyle s;

    print_spaces(nested);
    print_text("Page label begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageLabel_Prefix(label, &p), process_string(p, nested + 1), StringObject_Release(p));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(PageLabel_Start(label, &st), process_integer(st, nested + 1), IntegerObject_Release(st));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(PageLabel_Style(label, &s), proces_numbering_style(s, nested + 1));

    print_spaces(nested);
    print_text("Page label end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type proces_numbering_style(NumberingStyle style, int nested) {
    print_spaces(nested + 1);
    print_text("Numbering Style: %d\n", style);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_layout(PageLayout page_layout, int nested) {
    print_spaces(nested);
    print_text("Page layout: %d\n", page_layout);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_viewer_preferences(ViewerPreferencesHandle* preferences, int nested) {
    Duplex duplex;
    PrintScaling print_scaling;
    NonFullScreenPageMode page_mode;
    ReadingOrder reading_order;
    BooleanObjectHandle* boolean = NULL;
    NameObjectHandle* name = NULL;
    IntegerObjectHandle* integer = NULL;
    PageRangeHandle* page_range = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetHideToolbar(preferences, &boolean), process_boolean(boolean, nested + 1), BooleanObject_Release(boolean));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetHideMenubar(preferences, &boolean), process_boolean(boolean, nested + 1), BooleanObject_Release(boolean));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetHideWindowUI(preferences, &boolean), process_boolean(boolean, nested + 1), BooleanObject_Release(boolean));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetFitWindow(preferences, &boolean), process_boolean(boolean, nested + 1), BooleanObject_Release(boolean));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetCenterWindow(preferences, &boolean), process_boolean(boolean, nested + 1), BooleanObject_Release(boolean));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetDisplayDocTitle(preferences, &boolean), process_boolean(boolean, nested + 1), BooleanObject_Release(boolean));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(ViewerPreferences_GetNonFullScreenPageMode(preferences, &page_mode), proces_nonfullscreen_page_mode(page_mode, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(ViewerPreferences_GetDirection(preferences, &reading_order), proces_reading_order(reading_order, nested + 1));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetViewArea(preferences, &name), process_name(name, nested + 1), NameObject_Release(name));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetViewClip(preferences, &name), process_name(name, nested + 1), NameObject_Release(name));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetPrintArea(preferences, &name), process_name(name, nested + 1), NameObject_Release(name));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetPrintClip(preferences, &name), process_name(name, nested + 1), NameObject_Release(name));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(ViewerPreferences_GetPrintScaling(preferences, &print_scaling), proces_print_scaling(print_scaling, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(ViewerPreferences_GetDuplex(preferences, &duplex), process_duplex(duplex, nested + 1));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetPickTrayByPDFSize(preferences, &boolean), process_boolean(boolean, nested + 1), BooleanObject_Release(boolean));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetPrintPageRange(preferences, &page_range), process_page_range(page_range, nested + 1), PageRange_Release(page_range));
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ViewerPreferences_GetNumCopies(preferences, &integer), process_integer(integer, nested + 1), IntegerObject_Release(integer));

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_page_range(PageRangeHandle* range, int nested) {
    size_type i = 0;
    size_type size = 0;

    RETURN_ERROR_IF_NOT_SUCCESS(PageRange_GetSize(range, &size));

    for (i = 1; i <= size; ++i) {
        PageSubRangeHandle* sub_range = NULL;
        IntegerObjectHandle* first_page = NULL;
        IntegerObjectHandle* last_page = NULL;
        RETURN_ERROR_IF_NOT_SUCCESS(PageRange_GetSubrange(range, i, &sub_range));
        RETURN_ERROR_IF_NOT_SUCCESS(PageSubRange_GetFirstPage(sub_range, &first_page));
        RETURN_ERROR_IF_NOT_SUCCESS(PageSubRange_GetLastPage(sub_range, &last_page));

        RETURN_ERROR_IF_NOT_SUCCESS(process_integer(first_page, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(process_integer(last_page, nested + 1));

        RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_Release(first_page));
        RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_Release(last_page));
        RETURN_ERROR_IF_NOT_SUCCESS(PageSubRange_Release(sub_range));
    }

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type proces_nonfullscreen_page_mode(NonFullScreenPageMode page_mode, int nested) {
    print_spaces(nested);
    print_text("Non-FullScreen page Mode: %d\n", page_mode);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type proces_reading_order(ReadingOrder order, int nested) {
    print_spaces(nested);
    print_text("Reading order: %d\n", order);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type proces_print_scaling(PrintScaling scaling, int nested) {
    print_spaces(nested);
    print_text("Print scaling: %d\n", scaling);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_duplex(Duplex duplex, int nested) {
    print_spaces(nested);
    print_text("Duplex: %d\n", duplex);

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_document_save(
    DocumentHandle* document,
    string_type password,
    string_type cert_path,
    string_type cert_password,
    int nested) {

    FileHandle* save_file = NULL;
    FileHandle* load_file = NULL;

    InputOutputStreamHandle* input_output_stream = NULL;
    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;

    print_spaces(nested);
    print_text("Process document save begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_CreateFromMemory(&input_output_stream));
    RETURN_ERROR_IF_NOT_SUCCESS(File_CreateStream(input_output_stream, "UNUSED", &save_file));

    //RETURN_ERROR_IF_NOT_SUCCESS(Document_Save(document, "C:\\temp\\output.pdf"));
    RETURN_ERROR_IF_NOT_SUCCESS(Document_SaveFile(document, save_file));

    // Check the file consistency
    RETURN_ERROR_IF_NOT_SUCCESS(File_OpenStream(input_output_stream, "UNUSED", &load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_IsEncrypted(load_file, &is_encrypted));

    if (is_encrypted == VANILLAPDF_RV_TRUE) {
        // No password entered
        if (password == NULL && cert_path == NULL) {
            // Opening the file with default password
        }

        if (password != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionPassword(load_file, password));
        }

        if (cert_path != NULL) {
            PKCS12KeyHandle* pkcs12_key = NULL;
            EncryptionKeyHandle* encryption_key = NULL;

            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(cert_path, cert_password, &pkcs12_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToEncryptionKey(pkcs12_key, &encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionKey(load_file, encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(EncryptionKey_Release(encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_Release(pkcs12_key));
        }
    }
    else {
        // Password for un-encrypted file
        if (password != NULL || cert_path != NULL) {
            return VANILLAPDF_TEST_ERROR_INVALID_PASSWORD;
        }
    }

    RETURN_ERROR_IF_NOT_SUCCESS(process_file(load_file, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(load_file));

    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(save_file));
    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_Release(input_output_stream));

    print_spaces(nested);
    print_text("Process document save end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_document_save_incremental(
    DocumentHandle* document,
    string_type password,
    string_type cert_path,
    string_type cert_password,
    int nested) {

    FileHandle* save_file = NULL;
    FileHandle* load_file = NULL;

    InputOutputStreamHandle* input_output_stream = NULL;
    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;

    print_spaces(nested);
    print_text("Process document save incremental begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_CreateFromMemory(&input_output_stream));
    RETURN_ERROR_IF_NOT_SUCCESS(File_CreateStream(input_output_stream, "UNUSED", &save_file));

    RETURN_ERROR_IF_NOT_SUCCESS(Document_SaveIncrementalFile(document, save_file));

    // Check the file consistency
    RETURN_ERROR_IF_NOT_SUCCESS(File_OpenStream(input_output_stream, "UNUSED", &load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_IsEncrypted(load_file, &is_encrypted));

    if (is_encrypted == VANILLAPDF_RV_TRUE) {
        // No password entered
        if (password == NULL && cert_path == NULL) {
            // Opening the file with default password
        }

        if (password != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionPassword(load_file, password));
        }

        if (cert_path != NULL) {
            PKCS12KeyHandle* pkcs12_key = NULL;
            EncryptionKeyHandle* encryption_key = NULL;

            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(cert_path, cert_password, &pkcs12_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToEncryptionKey(pkcs12_key, &encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionKey(load_file, encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(EncryptionKey_Release(encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_Release(pkcs12_key));
        }
    }
    else {
        // Password for un-encrypted file
        if (password != NULL || cert_path != NULL) {
            return VANILLAPDF_TEST_ERROR_INVALID_PASSWORD;
        }
    }

    RETURN_ERROR_IF_NOT_SUCCESS(process_file(load_file, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(load_file));

    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(save_file));
    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_Release(input_output_stream));

    print_spaces(nested);
    print_text("Process document save incremental end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_document_merge(
    DocumentHandle* document,
    string_type merge_file,
    string_type password,
    string_type cert_path,
    string_type cert_password,
    int nested) {

    FileHandle* save_file = NULL;
    FileHandle* load_file = NULL;
    DocumentHandle* other_document = NULL;
    InputOutputStreamHandle* input_output_stream = NULL;
    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;

    if (merge_file == NULL) {
        return VANILLAPDF_TEST_ERROR_SUCCESS;
    }

    print_spaces(nested);
    print_text("Process document merge begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_CreateFromMemory(&input_output_stream));
    RETURN_ERROR_IF_NOT_SUCCESS(File_CreateStream(input_output_stream, "UNUSED", &save_file));

    RETURN_ERROR_IF_NOT_SUCCESS(Document_Open(merge_file, &other_document));
    RETURN_ERROR_IF_NOT_SUCCESS(Document_AppendDocument(document, other_document));
    RETURN_ERROR_IF_NOT_SUCCESS(Document_Release(other_document));

    RETURN_ERROR_IF_NOT_SUCCESS(Document_SaveFile(document, save_file));

    // Check the file consistency
    RETURN_ERROR_IF_NOT_SUCCESS(File_OpenStream(input_output_stream, "UNUSED", &load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_IsEncrypted(load_file, &is_encrypted));

    if (is_encrypted == VANILLAPDF_RV_TRUE) {
        // No password entered
        if (password == NULL && cert_path == NULL) {
            // Opening the file with default password
        }

        if (password != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionPassword(load_file, password));
        }

        if (cert_path != NULL) {
            PKCS12KeyHandle* pkcs12_key = NULL;
            EncryptionKeyHandle* encryption_key = NULL;

            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(cert_path, cert_password, &pkcs12_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToEncryptionKey(pkcs12_key, &encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionKey(load_file, encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(EncryptionKey_Release(encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_Release(pkcs12_key));
        }
    }
    else {
        // Password for un-encrypted file
        if (password != NULL || cert_path != NULL) {
            return VANILLAPDF_TEST_ERROR_INVALID_PASSWORD;
        }
    }

    RETURN_ERROR_IF_NOT_SUCCESS(process_file(load_file, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(load_file));

    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(save_file));
    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_Release(input_output_stream));

    print_spaces(nested);
    print_text("Process document merge end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_document_sign(
    DocumentHandle* document,
    string_type key_file,
    string_type key_password,
    string_type password,
    string_type cert_path,
    string_type cert_password,
    int nested) {

    FileHandle* save_file = NULL;
    FileHandle* load_file = NULL;
    InputOutputStreamHandle* input_output_stream = NULL;

    PKCS12KeyHandle* signature_pkcs12_key = NULL;
    SigningKeyHandle* signing_key = NULL;
    DateHandle* signing_time = NULL;
    DocumentSignatureSettingsHandle* signature_settings = NULL;
    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;

    print_spaces(nested);
    print_text("Process document sign begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_CreateFromMemory(&input_output_stream));
    //RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_CreateFromFile("C:\\temp\\output.pdf", &input_output_stream));
    RETURN_ERROR_IF_NOT_SUCCESS(File_CreateStream(input_output_stream, "UNUSED", &save_file));

    RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(key_file, key_password, &signature_pkcs12_key));
    RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToSigningKey(signature_pkcs12_key, &signing_key));

    RETURN_ERROR_IF_NOT_SUCCESS(Date_CreateCurrent(&signing_time));

    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_Create(&signature_settings));
    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_SetSigningKey(signature_settings, signing_key));
    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_SetDigest(signature_settings, MessageDigestAlgorithmType_SHA256));
    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_SetSigningTime(signature_settings, signing_time));

    RETURN_ERROR_IF_NOT_SUCCESS(Document_Sign(document, save_file, signature_settings));

    // Check the file consistency
    RETURN_ERROR_IF_NOT_SUCCESS(File_OpenStream(input_output_stream, "UNUSED", &load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_IsEncrypted(load_file, &is_encrypted));

    if (is_encrypted == VANILLAPDF_RV_TRUE) {
        // No password entered
        if (password == NULL && cert_path == NULL) {
            // Opening the file with default password
        }

        if (password != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionPassword(load_file, password));
        }

        if (cert_path != NULL) {
            PKCS12KeyHandle* encryption_pkcs12_key = NULL;
            EncryptionKeyHandle* encryption_key = NULL;

            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(cert_path, cert_password, &encryption_pkcs12_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToEncryptionKey(encryption_pkcs12_key, &encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionKey(load_file, encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(EncryptionKey_Release(encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_Release(encryption_pkcs12_key));
        }
    }
    else {
        // Password for un-encrypted file
        if (password != NULL || cert_path != NULL) {
            return VANILLAPDF_TEST_ERROR_INVALID_PASSWORD;
        }
    }

    RETURN_ERROR_IF_NOT_SUCCESS(process_file(load_file, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(load_file));

    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_Release(signature_settings));
    RETURN_ERROR_IF_NOT_SUCCESS(Date_Release(signing_time));

    RETURN_ERROR_IF_NOT_SUCCESS(SigningKey_Release(signing_key));
    RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_Release(signature_pkcs12_key));

    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(save_file));
    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_Release(input_output_stream));

    print_spaces(nested);
    print_text("Process document sign end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_document_edit(
    DocumentHandle* document,
    string_type password,
    string_type cert_path,
    string_type cert_password,
    int nested) {

    FileHandle* save_file = NULL;
    FileHandle* load_file = NULL;
    InputOutputStreamHandle* input_output_stream = NULL;
    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;

    CatalogHandle* source_catalog = NULL;
    PageTreeHandle* source_pages = NULL;
    size_type source_page_count = 0;

    boolean_type page_modified = VANILLAPDF_RV_FALSE;

    print_spaces(nested);
    print_text("Process document edit begin\n");

    // There was an issues for files that contained XRefStm, where the stream object contents
    // were not persisted after the save. This was due to duplicit entry in the XrefTable
    // with hybrid stream.

    // Edit first page contents
    const char NEW_PAGE_DATA[] = "Q q Q q Q q Q q";

    // Get Catalog
    RETURN_ERROR_IF_NOT_SUCCESS(Document_GetCatalog(document, &source_catalog));
    RETURN_ERROR_IF_NOT_SUCCESS(Catalog_GetPages(source_catalog, &source_pages));
    RETURN_ERROR_IF_NOT_SUCCESS(PageTree_GetPageCount(source_pages, &source_page_count));

    if (source_page_count > 0) {
        PageObjectHandle* source_first_page = NULL;
        PageContentsHandle* source_first_page_contents = NULL;

        error_type source_contents_result = VANILLAPDF_ERROR_GENERAL;

        RETURN_ERROR_IF_NOT_SUCCESS(PageTree_GetPage(source_pages, 1, &source_first_page));

        // (Optional)
        // A content stream (see 7.8.2, "Content Streams") that shall describe the contents of this page.
        // If this entry is absent, the page shall be empty.

        source_contents_result = PageObject_GetContents(source_first_page, &source_first_page_contents);

        if (source_contents_result == VANILLAPDF_ERROR_SUCCESS) {
            ObjectHandle* source_first_page_contents_object = NULL;
            ObjectType source_first_page_contents_object_type = ObjectType_Undefined;

            RETURN_ERROR_IF_NOT_SUCCESS(PageContents_GetBaseObject(source_first_page_contents, &source_first_page_contents_object));
            RETURN_ERROR_IF_NOT_SUCCESS(Object_GetObjectType(source_first_page_contents_object, &source_first_page_contents_object_type));

            if (source_first_page_contents_object_type == ObjectType_Stream) {
                StreamObjectHandle* source_first_page_contents_stream = NULL;
                BufferHandle* page_data_buffer = NULL;

                RETURN_ERROR_IF_NOT_SUCCESS(Buffer_CreateFromData(NEW_PAGE_DATA, sizeof(NEW_PAGE_DATA), &page_data_buffer));

                RETURN_ERROR_IF_NOT_SUCCESS(StreamObject_FromObject(source_first_page_contents_object, &source_first_page_contents_stream));
                RETURN_ERROR_IF_NOT_SUCCESS(StreamObject_SetBody(source_first_page_contents_stream, page_data_buffer));

                RETURN_ERROR_IF_NOT_SUCCESS(StreamObject_Release(source_first_page_contents_stream));
                RETURN_ERROR_IF_NOT_SUCCESS(Buffer_Release(page_data_buffer));

                page_modified = VANILLAPDF_RV_TRUE;
            }

            RETURN_ERROR_IF_NOT_SUCCESS(Object_Release(source_first_page_contents_object));
        }

        if (source_first_page_contents != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(PageContents_Release(source_first_page_contents));
        }

        RETURN_ERROR_IF_NOT_SUCCESS(PageObject_Release(source_first_page));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_CreateFromMemory(&input_output_stream));
    RETURN_ERROR_IF_NOT_SUCCESS(File_CreateStream(input_output_stream, "UNUSED", &save_file));
    RETURN_ERROR_IF_NOT_SUCCESS(Document_SaveFile(document, save_file));

    // Check the file consistency
    RETURN_ERROR_IF_NOT_SUCCESS(File_OpenStream(input_output_stream, "UNUSED", &load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_Initialize(load_file));
    RETURN_ERROR_IF_NOT_SUCCESS(File_IsEncrypted(load_file, &is_encrypted));

    if (is_encrypted == VANILLAPDF_RV_TRUE) {
        // No password entered
        if (password == NULL && cert_path == NULL) {
            // Opening the file with default password
        }

        if (password != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionPassword(load_file, password));
        }

        if (cert_path != NULL) {
            PKCS12KeyHandle* encryption_pkcs12_key = NULL;
            EncryptionKeyHandle* encryption_key = NULL;

            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(cert_path, cert_password, &encryption_pkcs12_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToEncryptionKey(encryption_pkcs12_key, &encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(File_SetEncryptionKey(load_file, encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(EncryptionKey_Release(encryption_key));
            RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_Release(encryption_pkcs12_key));
        }
    }
    else {
        // Password for un-encrypted file
        if (password != NULL || cert_path != NULL) {
            return VANILLAPDF_TEST_ERROR_INVALID_PASSWORD;
        }
    }

    // Check the first page contents
    if (page_modified) {
        DocumentHandle* destination_document = NULL;
        CatalogHandle* destination_catalog = NULL;
        PageTreeHandle* destination_pages = NULL;
        size_type destination_page_count = 0;

        PageObjectHandle* destination_first_page = NULL;
        PageContentsHandle* destination_first_page_contents = NULL;

        error_type destination_contents_result = VANILLAPDF_ERROR_GENERAL;

        RETURN_ERROR_IF_NOT_SUCCESS(Document_OpenFile(load_file, &destination_document));
        RETURN_ERROR_IF_NOT_SUCCESS(Document_GetCatalog(destination_document, &destination_catalog));
        RETURN_ERROR_IF_NOT_SUCCESS(Catalog_GetPages(destination_catalog, &destination_pages));
        RETURN_ERROR_IF_NOT_SUCCESS(PageTree_GetPageCount(destination_pages, &destination_page_count));

        // The page count has changed in between saves
        if (source_page_count != destination_page_count) {
            return VANILLAPDF_TEST_ERROR_FAILURE;
        }

        RETURN_ERROR_IF_NOT_SUCCESS(PageTree_GetPage(destination_pages, 1, &destination_first_page));

        // (Optional)
        // A content stream (see 7.8.2, "Content Streams") that shall describe the contents of this page.
        // If this entry is absent, the page shall be empty.
        destination_contents_result = PageObject_GetContents(destination_first_page, &destination_first_page_contents);

        if (destination_contents_result == VANILLAPDF_ERROR_SUCCESS) {
            ObjectHandle* destination_first_page_contents_object = NULL;
            ObjectType destination_first_page_contents_object_type = ObjectType_Undefined;

            RETURN_ERROR_IF_NOT_SUCCESS(PageContents_GetBaseObject(destination_first_page_contents, &destination_first_page_contents_object));
            RETURN_ERROR_IF_NOT_SUCCESS(Object_GetObjectType(destination_first_page_contents_object, &destination_first_page_contents_object_type));

            if (destination_first_page_contents_object_type == ObjectType_Stream) {
                StreamObjectHandle* destination_first_page_contents_stream = NULL;
                BufferHandle* destination_page_stream_buffer = NULL;

                string_type destination_page_stream_buffer_data = NULL;
                size_type destination_page_stream_buffer_size = 0;

                RETURN_ERROR_IF_NOT_SUCCESS(StreamObject_FromObject(destination_first_page_contents_object, &destination_first_page_contents_stream));
                RETURN_ERROR_IF_NOT_SUCCESS(StreamObject_GetBody(destination_first_page_contents_stream, &destination_page_stream_buffer));
                RETURN_ERROR_IF_NOT_SUCCESS(Buffer_GetData(destination_page_stream_buffer, &destination_page_stream_buffer_data, &destination_page_stream_buffer_size));

                // Check if the page data were persisted
                if (memcmp(destination_page_stream_buffer_data, NEW_PAGE_DATA, destination_page_stream_buffer_size) != 0) {
                    return VANILLAPDF_TEST_ERROR_FAILURE;
                }

                RETURN_ERROR_IF_NOT_SUCCESS(Buffer_Release(destination_page_stream_buffer));
                RETURN_ERROR_IF_NOT_SUCCESS(StreamObject_Release(destination_first_page_contents_stream));
            }

            RETURN_ERROR_IF_NOT_SUCCESS(Object_Release(destination_first_page_contents_object));
        }

        if (destination_first_page_contents != NULL) {
            RETURN_ERROR_IF_NOT_SUCCESS(PageContents_Release(destination_first_page_contents));
        }

        RETURN_ERROR_IF_NOT_SUCCESS(PageObject_Release(destination_first_page));

        RETURN_ERROR_IF_NOT_SUCCESS(PageTree_Release(destination_pages));
        RETURN_ERROR_IF_NOT_SUCCESS(Catalog_Release(destination_catalog));
        RETURN_ERROR_IF_NOT_SUCCESS(Document_Release(destination_document));
    }

    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(load_file));

    RETURN_ERROR_IF_NOT_SUCCESS(File_Release(save_file));
    RETURN_ERROR_IF_NOT_SUCCESS(InputOutputStream_Release(input_output_stream));

    RETURN_ERROR_IF_NOT_SUCCESS(PageTree_Release(source_pages));
    RETURN_ERROR_IF_NOT_SUCCESS(Catalog_Release(source_catalog));

    print_spaces(nested);
    print_text("Process document edit end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_interactive_form(InteractiveFormHandle* obj, int nested) {
    SignatureFlagsHandle* signature_flags = NULL;
    boolean_type need_appearances = VANILLAPDF_RV_FALSE;
    StringObjectHandle* default_appearance = NULL;
    QuaddingType quadding = QuaddingType_LeftJustified;
    FieldTreeHandle* field_tree = NULL;

    print_spaces(nested);
    print_text("Interactive form begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(InteractiveForm_GetNeedAppearances(obj, &need_appearances),
        VANILLAPDF_TEST_ERROR_SUCCESS);

    print_spaces(nested + 1);
    print_text("Need appearances: %d\n", need_appearances);

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(InteractiveForm_GetDefaultAppearance(obj, &default_appearance),
        process_string(default_appearance, nested + 1),
        StringObject_Release(default_appearance));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(InteractiveForm_GetQuadding(obj, &quadding),
        VANILLAPDF_TEST_ERROR_SUCCESS);

    print_spaces(nested + 1);
    print_text("Document default quadding: %d\n", quadding);

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(InteractiveForm_GetSignatureFlags(obj, &signature_flags),
        process_signature_flags(signature_flags, nested + 1),
        SignatureFlags_Release(signature_flags));

    // The field hierarchy - a form without a /Fields entry has none
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(InteractiveForm_GetFieldTree(obj, &field_tree),
        process_field_tree(field_tree, nested + 1),
        FieldTree_Release(field_tree));

    print_spaces(nested);
    print_text("Interactive form end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_field_tree(FieldTreeHandle* obj, int nested) {
    size_type field_count = 0;
    size_type root_child_count = 0;
    size_type i = 0;

    print_spaces(nested);
    print_text("Field tree begin\n");

    // Flat enumeration of resolved terminal fields
    RETURN_ERROR_IF_NOT_SUCCESS(FieldTree_GetFieldCount(obj, &field_count));

    print_spaces(nested + 1);

    unsigned long long converted_field_count = field_count;
    print_text("Terminal field count: %llu\n", converted_field_count);

    for (i = 0; i < field_count; ++i) {
        FieldHandle* terminal_field = NULL;

        RETURN_ERROR_IF_NOT_SUCCESS(FieldTree_GetField(obj, i, &terminal_field));
        RETURN_ERROR_IF_NOT_SUCCESS(process_field(terminal_field, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(Field_Release(terminal_field));
    }

    // Structural walk from the top level down, exercising the same code
    // path over every node of the hierarchy - groups included
    RETURN_ERROR_IF_NOT_SUCCESS(FieldTree_GetRootChildCount(obj, &root_child_count));

    print_spaces(nested + 1);

    unsigned long long converted_root_child_count = root_child_count;
    print_text("Root child count: %llu\n", converted_root_child_count);

    for (i = 0; i < root_child_count; ++i) {
        FieldHandle* root_child = NULL;
        FieldHandle* parent = NULL;

        RETURN_ERROR_IF_NOT_SUCCESS(FieldTree_GetRootChild(obj, i, &root_child));

        // A top-level field has no /Parent - one that carries a stale entry
        // anyway is a dirty file the tree tolerates, so it is only released
        RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Field_GetParent(root_child, &parent),
            VANILLAPDF_TEST_ERROR_SUCCESS,
            Field_Release(parent));

        RETURN_ERROR_IF_NOT_SUCCESS(process_field(root_child, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(process_field_subtree(root_child, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(Field_Release(root_child));
    }

    print_spaces(nested);
    print_text("Field tree end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_field_subtree(FieldHandle* obj, int nested) {
    size_type child_count = 0;
    size_type i = 0;

    RETURN_ERROR_IF_NOT_SUCCESS(Field_GetChildCount(obj, &child_count));

    print_spaces(nested);

    unsigned long long converted_child_count = child_count;
    print_text("Child field count: %llu\n", converted_child_count);

    for (i = 0; i < child_count; ++i) {
        FieldHandle* child = NULL;
        FieldHandle* parent = NULL;

        RETURN_ERROR_IF_NOT_SUCCESS(Field_GetChild(obj, i, &child));

        // Every child reached from a node should report that node as its parent.
        // The file "request_for_taxpayer.pdf" is broken: macOS Quartz wrote the filled widgets
        // again without /Parent, but left them in /Kids of their parent field.
        //
        // See also: https://github.com/vanillapdf/vanillapdf/issues/780
        RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(Field_GetParent(child, &parent),
            Field_Release(parent));

        RETURN_ERROR_IF_NOT_SUCCESS(process_field(child, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(process_field_subtree(child, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(Field_Release(child));
    }

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_signature_flags(SignatureFlagsHandle* obj, int nested) {
    boolean_type signatures_exist = VANILLAPDF_RV_FALSE;
    boolean_type append_only = VANILLAPDF_RV_FALSE;

    print_spaces(nested);
    print_text("Signature flags begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(SignatureFlags_GetSignaturesExist(obj, &signatures_exist));
    RETURN_ERROR_IF_NOT_SUCCESS(SignatureFlags_GetAppendOnly(obj, &append_only));

    print_spaces(nested + 1);
    print_text("Signatures exist: %d\n", signatures_exist);

    print_spaces(nested + 1);
    print_text("Append only: %d\n", append_only);

    print_spaces(nested);
    print_text("Signature flags end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_field(FieldHandle* obj, int nested) {
    FieldType type;
    SignatureFieldHandle* signature_field = NULL;
    ButtonFieldHandle* button_field = NULL;
    TextFieldHandle* text_field = NULL;
    ChoiceFieldHandle* choice_field = NULL;
    StringObjectHandle* field_name = NULL;
    StringObjectHandle* alt_name = NULL;
    FieldFlags flags = FieldFlags_None;
    BufferHandle* qualified_name = NULL;
    boolean_type is_terminal = VANILLAPDF_RV_FALSE;
    StringObjectHandle* default_appearance = NULL;
    QuaddingType quadding = QuaddingType_LeftJustified;

    print_spaces(nested);
    print_text("Field begin\n");

    // Common field properties
    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Field_GetName(obj, &field_name),
        process_string(field_name, nested + 1),
        StringObject_Release(field_name));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Field_GetAlternateName(obj, &alt_name),
        process_string(alt_name, nested + 1),
        StringObject_Release(alt_name));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(Field_GetFieldFlags(obj, &flags),
        VANILLAPDF_TEST_ERROR_SUCCESS);

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Field_GetQualifiedName(obj, &qualified_name),
        process_buffer(qualified_name, nested + 1),
        Buffer_Release(qualified_name));

    RETURN_ERROR_IF_NOT_SUCCESS(Field_IsTerminal(obj, &is_terminal));

    print_spaces(nested + 1);
    print_text("Terminal: %d\n", is_terminal);

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(Field_GetDefaultAppearance(obj, &default_appearance),
        process_string(default_appearance, nested + 1),
        StringObject_Release(default_appearance));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(Field_GetQuadding(obj, &quadding),
        VANILLAPDF_TEST_ERROR_SUCCESS);

    print_spaces(nested + 1);
    print_text("Quadding: %d\n", quadding);

    RETURN_ERROR_IF_NOT_SUCCESS(Field_GetType(obj, &type));

    switch (type) {
        case FieldType_Signature:
            RETURN_ERROR_IF_NOT_SUCCESS(SignatureField_FromField(obj, &signature_field));
            RETURN_ERROR_IF_NOT_SUCCESS(process_signature_field(signature_field, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(SignatureField_Release(signature_field));
            break;

        case FieldType_Button:
            print_spaces(nested + 1);
            print_text("Type: Button\n");
            RETURN_ERROR_IF_NOT_SUCCESS(ButtonField_FromField(obj, &button_field));
            RETURN_ERROR_IF_NOT_SUCCESS(process_button_field(button_field, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ButtonField_Release(button_field));
            break;

        case FieldType_Text:
            print_spaces(nested + 1);
            print_text("Type: Text\n");
            RETURN_ERROR_IF_NOT_SUCCESS(TextField_FromField(obj, &text_field));
            RETURN_ERROR_IF_NOT_SUCCESS(process_text_field(text_field, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(TextField_Release(text_field));
            break;

        case FieldType_Choice:
            print_spaces(nested + 1);
            print_text("Type: Choice\n");
            RETURN_ERROR_IF_NOT_SUCCESS(ChoiceField_FromField(obj, &choice_field));
            RETURN_ERROR_IF_NOT_SUCCESS(process_choice_field(choice_field, nested + 1));
            RETURN_ERROR_IF_NOT_SUCCESS(ChoiceField_Release(choice_field));
            break;

        case FieldType_NonTerminal:
            print_spaces(nested + 1);
            print_text("Type: NonTerminal\n");
            break;

        default:
            print_spaces(nested + 1);
            print_text("Unrecognized field type\n");
            return VANILLAPDF_TEST_ERROR_FAILURE;
    }

    print_spaces(nested);
    print_text("Field end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_button_field(ButtonFieldHandle* obj, int nested) {
    NameObjectHandle* value = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ButtonField_GetValue(obj, &value),
        process_name(value, nested + 1),
        NameObject_Release(value));

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_text_field(TextFieldHandle* obj, int nested) {
    StringObjectHandle* value = NULL;
    StringObjectHandle* default_value = NULL;
    IntegerObjectHandle* max_length = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(TextField_GetValue(obj, &value),
        process_string(value, nested + 1),
        StringObject_Release(value));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(TextField_GetDefaultValue(obj, &default_value),
        process_string(default_value, nested + 1),
        StringObject_Release(default_value));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(TextField_GetMaxLength(obj, &max_length),
        VANILLAPDF_TEST_ERROR_SUCCESS,
        IntegerObject_Release(max_length));

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_choice_field(ChoiceFieldHandle* obj, int nested) {
    StringObjectHandle* value = NULL;
    size_type option_count = 0;
    size_type i = 0;

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(ChoiceField_GetValue(obj, &value),
        process_string(value, nested + 1),
        StringObject_Release(value));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL(ChoiceField_GetOptionCount(obj, &option_count),
        VANILLAPDF_TEST_ERROR_SUCCESS);

    for (i = 0; i < option_count; ++i) {
        ObjectHandle* option = NULL;

        RETURN_ERROR_IF_NOT_SUCCESS(ChoiceField_GetOptionAt(obj, i, &option));
        RETURN_ERROR_IF_NOT_SUCCESS(process_object(option, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(Object_Release(option));
    }

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_signature_field(SignatureFieldHandle* obj, int nested) {
    DigitalSignatureHandle* digital_signature = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS(SignatureField_GetValue(obj, &digital_signature));
    RETURN_ERROR_IF_NOT_SUCCESS(process_digital_signature(digital_signature, nested));
    RETURN_ERROR_IF_NOT_SUCCESS(DigitalSignature_Release(digital_signature));

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_digital_signature(DigitalSignatureHandle* obj, int nested) {
    StringObjectHandle* contact_info = NULL;
    StringObjectHandle* name = NULL;
    StringObjectHandle* reason = NULL;
    StringObjectHandle* location = NULL;
    IntegerObjectHandle* revision = NULL;
    StringObjectHandle* certificate = NULL;
    ByteRangeCollectionHandle* byte_range = NULL;
    HexadecimalStringObjectHandle* contents = NULL;
    DateHandle* signing_time = NULL;
    NameObjectHandle* sub_filter = NULL;

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetContactInfo(obj, &contact_info),
    process_string(contact_info, nested + 1),
    StringObject_Release(contact_info));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetName(obj, &name),
    process_string(name, nested + 1),
    StringObject_Release(name));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetLocation(obj, &location),
    process_string(location, nested + 1),
    StringObject_Release(location));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetReason(obj, &reason),
    process_string(reason, nested + 1),
    StringObject_Release(reason));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetRevision(obj, &revision),
    process_integer(revision, nested + 1),
    IntegerObject_Release(revision));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetCertificate(obj, &certificate),
    process_string(certificate, nested + 1),
    StringObject_Release(certificate));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetContents(obj, &contents),
    process_hex_string(contents, nested + 1),
    HexadecimalStringObject_Release(contents));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetSigningTime(obj, &signing_time),
    process_date(signing_time, nested + 1),
    Date_Release(signing_time));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetByteRange(obj, &byte_range),
    process_byte_range_collection(byte_range, nested + 1),
    ByteRangeCollection_Release(byte_range));

    RETURN_ERROR_IF_NOT_SUCCESS_OPTIONAL_RELEASE(DigitalSignature_GetSubFilter(obj, &sub_filter),
    process_name(sub_filter, nested + 1),
    NameObject_Release(sub_filter));

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_byte_range_collection(ByteRangeCollectionHandle* obj, int nested) {
    size_type i = 0;
    size_type size = 0;

    print_spaces(nested);
    print_text("Byte range collection begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ByteRangeCollection_GetSize(obj, &size));

    print_spaces(nested);

    unsigned long long converted_size = size;
    print_text("Size: %llu\n", converted_size);

    for (i = 0; i < size; ++i) {
        ByteRangeHandle* range = NULL;

        RETURN_ERROR_IF_NOT_SUCCESS(ByteRangeCollection_GetValue(obj, i, &range));
        RETURN_ERROR_IF_NOT_SUCCESS(process_byte_range(range, nested + 1));
        RETURN_ERROR_IF_NOT_SUCCESS(ByteRange_Release(range));
    }

    print_spaces(nested);
    print_text("Byte range collection end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}

error_type process_byte_range(ByteRangeHandle* obj, int nested) {
    IntegerObjectHandle* offset = NULL;
    IntegerObjectHandle* length = NULL;

    print_spaces(nested);
    print_text("Byte range begin\n");

    RETURN_ERROR_IF_NOT_SUCCESS(ByteRange_GetOffset(obj, &offset));
    RETURN_ERROR_IF_NOT_SUCCESS(process_integer(offset, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_Release(offset));

    RETURN_ERROR_IF_NOT_SUCCESS(ByteRange_GetLength(obj, &length));
    RETURN_ERROR_IF_NOT_SUCCESS(process_integer(length, nested + 1));
    RETURN_ERROR_IF_NOT_SUCCESS(IntegerObject_Release(length));

    print_spaces(nested);
    print_text("Byte range end\n");

    return VANILLAPDF_TEST_ERROR_SUCCESS;
}
