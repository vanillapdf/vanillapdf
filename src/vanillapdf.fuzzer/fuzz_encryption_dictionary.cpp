#include "fuzzer.h"
#include "handle_guard.h"

#include <fuzzer/FuzzedDataProvider.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

// Opens a document whose encryption dictionary holds values from the input, and tries a password
// from the input. The target looks for memory errors in the password validation, when the validation data
// in the encryption dictionary is garbage.
//
// The document is an empty document that Vanilla.PDF wrote without encryption, followed by a trailer
// with an encryption dictionary, one per revision of the standard security handler. The password
// validation reads only the encryption dictionary and the document ID, so the body does not have to be
// encrypted. The dictionary values and the document ID come from documents that Vanilla.PDF encrypted
// with the owner password "owner" and the user password "user", so these passwords are accepted.
//
// Each value of the encryption dictionary is a placeholder "{original value}". Nothing after the trailer
// is addressed by an offset, so a value of any length keeps the file structure valid.
//
// FuzzedDataProvider takes the trailer and, for each placeholder, whether to replace it, from the end
// of the input. A placeholder that is not replaced gets its original value. A replacement comes
// from the front of the input, and the rest of the input is the password.

// Empty document written by Vanilla.PDF without encryption, up to the trailer
static const char DOCUMENT_BODY[] =
    "%PDF-1.7\n"
    "%\xde\xad\xc0\xde\n"
    "1 0 obj\n"
    "<</Pages 2 0 R /Type /Catalog>>\n"
    "endobj\n"
    "2 0 obj\n"
    "<</Count 1 /Kids [3 0 R] /Type /Pages>>\n"
    "endobj\n"
    "3 0 obj\n"
    "<</Parent 2 0 R /Type /Page>>\n"
    "endobj\n"
    "4 0 obj\n"
    "<</CreationDate (D:20261209193339Z) /Producer (Vanilla.PDF 2.4.0)>>\n"
    "endobj\n"
    "\n"
    "xref\n"
    "0 5\n"
    "0000000000 65535 f \n"
    "0000000015 00000 n \n"
    "0000000062 00000 n \n"
    "0000000117 00000 n \n"
    "0000000162 00000 n \n";

// Trailers with the encryption dictionary, one per revision of the standard security handler.
// startxref is the offset of the cross-reference table in DOCUMENT_BODY.
static const char* const TRAILER_TEMPLATES[] = {

    // Revision 2, RC4 40-bit
    "trailer\n"
    "<</Encrypt <<\n"
    "  /Filter {/Standard}\n"
    "  /Length {40}\n"
    "  /O {<94E8094419662A774442FB072E3D9F19E9D130EC09A4D0061E78FE920F7AB62F>}\n"
    "  /P {-3904}\n"
    "  /R {2}\n"
    "  /U {<5DB6318AEAE3B08E05B4B5EAF13FD3533384D91F6B48D20175058F719A5742CE>}\n"
    "  /V {1}\n"
    ">>\n"
    "/ID [<1A5B9DCE77C3080DABDDF30A341988CF> <1A5B9DCE77C3080DABDDF30A341988CF>]\n"
    "/Info 4 0 R /Root 1 0 R /Size 5>>\n"
    "startxref\n"
    "246\n"
    "%%EOF\n",

    // Revision 3, RC4 128-bit
    "trailer\n"
    "<</Encrypt <<\n"
    "  /Filter {/Standard}\n"
    "  /Length {128}\n"
    "  /O {<0BA3835F88F90388E74E54584125CE142BE0DE24C6B0D37746E075B891756671>}\n"
    "  /P {-3904}\n"
    "  /R {3}\n"
    "  /U {<7A6CD6E8CF9428E0352910AF9DB205649E740C3D8007B5A87E6224B6BEFFE815>}\n"
    "  /V {2}\n"
    ">>\n"
    "/ID [<1EFEC5A6736DC27F1FCE2FD22DA54F13> <1EFEC5A6736DC27F1FCE2FD22DA54F13>]\n"
    "/Info 4 0 R /Root 1 0 R /Size 5>>\n"
    "startxref\n"
    "246\n"
    "%%EOF\n",

    // Revision 4, AES 128-bit
    "trailer\n"
    "<</Encrypt <<\n"
    "  /CF <</StdCF <</AuthEvent {/DocOpen} /CFM {/AESV2} /Length {16}>>>>\n"
    "  /Filter {/Standard}\n"
    "  /Length {128}\n"
    "  /O {<0BA3835F88F90388E74E54584125CE142BE0DE24C6B0D37746E075B891756671>}\n"
    "  /P {-3904}\n"
    "  /R {4}\n"
    "  /StmF {/StdCF}\n"
    "  /StrF {/StdCF}\n"
    "  /U {<036029F4B3A28D04C37529F57D87176C467161C295D18DB8949F17B1E4E771AD>}\n"
    "  /V {4}\n"
    ">>\n"
    "/ID [<E2164E8927A21F452F38C630E9184759> <E2164E8927A21F452F38C630E9184759>]\n"
    "/Info 4 0 R /Root 1 0 R /Size 5>>\n"
    "startxref\n"
    "246\n"
    "%%EOF\n",

    // Revision 6, AES 256-bit
    "trailer\n"
    "<</Encrypt <<\n"
    "  /CF <</StdCF <</AuthEvent {/DocOpen} /CFM {/AESV3} /Length {32}>>>>\n"
    "  /EncryptMetadata {true}\n"
    "  /Filter {/Standard}\n"
    "  /Length {256}\n"
    "  /O {<4C95B5A3F21CD76B791B8B3E9292578352E1841B954D8101E069745526D1DA207FB226724EAFA14E7600D885E2FB0A68>}\n"
    "  /OE {<27619E2EEEE1E30820DA4BB78C49DE2C067BB348304722FD794E04AE2A5FE745>}\n"
    "  /P {-3904}\n"
    "  /Perms {<FC3644C2A3CA8171425658E3CA42BF59>}\n"
    "  /R {6}\n"
    "  /StmF {/StdCF}\n"
    "  /StrF {/StdCF}\n"
    "  /U {<2D322E8DDC51974E17B2AB566CC2AC95699F820D92A28345837531E5A90FE6354EC327B9C55F47ED22F24B127CCAF77E>}\n"
    "  /UE {<7FD9145DC846BC9847B178424E8A40E34FF8220DE7EC48E5A782B059C7C84743>}\n"
    "  /V {5}\n"
    ">>\n"
    "/ID [<457C815887C9C33A599160B3A9575CE5> <457C815887C9C33A599160B3A9575CE5>]\n"
    "/Info 4 0 R /Root 1 0 R /Size 5>>\n"
    "startxref\n"
    "246\n"
    "%%EOF\n",
};

static const char PLACEHOLDER_START = '{';
static const char PLACEHOLDER_END = '}';

// Replaces each placeholder with its original value or with a value from the input.
// The search continues after the inserted value, so a value from the input that contains
// the placeholder characters is never taken for a placeholder.
static std::string FillPlaceholders(const std::string& trailer_template, FuzzedDataProvider& provider) {
    std::string result = trailer_template;
    size_t position = 0;

    for (;;) {
        size_t placeholder_start = result.find(PLACEHOLDER_START, position);
        if (placeholder_start == std::string::npos) {
            break;
        }

        size_t placeholder_end = result.find(PLACEHOLDER_END, placeholder_start);
        if (placeholder_end == std::string::npos) {
            std::abort();
        }

        size_t placeholder_length = placeholder_end - placeholder_start + 1;

        // An exhausted input keeps the original values
        std::string value;
        if (provider.ConsumeBool()) {
            value = provider.ConsumeRandomLengthString();
        } else {
            value = result.substr(placeholder_start + 1, placeholder_length - 2);
        }

        result.replace(placeholder_start, placeholder_length, value);
        position = placeholder_start + value.size();
    }

    return result;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    FuzzedDataProvider provider(data, size);

    const char* trailer_template = provider.PickValueInArray(TRAILER_TEMPLATES);
    std::string trailer = FillPlaceholders(trailer_template, provider);
    std::string password = provider.ConsumeRemainingBytesAsString();

    std::string document = DOCUMENT_BODY + trailer;
    auto document_size = static_cast<size_type>(document.size());

    HandleGuard<BufferHandle, Buffer_Release> buffer;
    if (Buffer_CreateFromData(document.data(), document_size, buffer.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    if (InputOutputStream_CreateFromMemory(stream.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (InputOutputStream_WriteBuffer(stream, buffer) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (InputOutputStream_SetInputPosition(stream, 0) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    HandleGuard<FileHandle, File_Release> file;
    if (File_OpenStream(stream, "fuzz_encryption_dictionary.pdf", file.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (File_Initialize(file) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    // File_SetEncryptionPassword takes a C string, so the password ends at its first null byte
    File_SetEncryptionPassword(file, password.c_str());

    return 0;
}
