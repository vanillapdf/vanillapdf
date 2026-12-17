#!/usr/bin/python

# Signs a PDF with pyHanko through its API.
#
# The pyHanko command line chooses the digest itself (SHA-512 for the test
# keys) and cannot certify a document with a chosen DocMDP level, so the
# signature interoperability workflow uses this script to sign with the SHA-3
# digests of ISO/TS 32001 and to make certified documents. vanillapdf.tools
# then verifies the signed file.

import argparse
import sys

from pyhanko.pdf_utils.incremental_writer import IncrementalPdfFileWriter
from pyhanko.sign import signers
from pyhanko.sign.fields import MDPPerm


def main():
    parser = argparse.ArgumentParser(description="Sign a PDF with pyHanko through its API")
    parser.add_argument("--key", required=True, help="PKCS#12 file with the certificate and the private key")
    parser.add_argument("--password", required=True, help="Password of the PKCS#12 file")
    parser.add_argument("--digest", help="pyHanko digest algorithm name, for example sha3_256")
    parser.add_argument("--certify", type=int, choices=[1, 2, 3], help="Certify the document with this DocMDP access permission (P entry)")
    parser.add_argument("source", help="PDF file to sign")
    parser.add_argument("destination", help="Signed PDF file")
    arguments = parser.parse_args()

    signer = signers.SimpleSigner.load_pkcs12(
        pfx_file=arguments.key,
        passphrase=arguments.password.encode("utf-8"),
    )

    if signer is None:
        print(f"Could not load the key {arguments.key}", file=sys.stderr)
        return 1

    certify = arguments.certify is not None
    docmdp_permissions = MDPPerm(arguments.certify) if certify else MDPPerm.FILL_FORMS

    metadata = signers.PdfSignatureMetadata(
        field_name="Signature1",
        md_algorithm=arguments.digest,
        certify=certify,
        docmdp_permissions=docmdp_permissions,
    )

    with open(arguments.source, "rb") as source_file:
        writer = IncrementalPdfFileWriter(source_file)
        with open(arguments.destination, "wb") as destination_file:
            signers.sign_pdf(writer, metadata, signer=signer, output=destination_file)

    return 0


if __name__ == "__main__":
    sys.exit(main())
