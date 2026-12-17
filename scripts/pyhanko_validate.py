#!/usr/bin/env python3
"""Validates the signature of a PDF with pyHanko and checks its certification level.

The pyhanko command line does not report the DocMDP level of a certification signature,
so the signature interoperability check calls this script for the certified files.

The check fails unless the signature is intact, valid, trusted through the given trust
anchor and covers the whole file, and its certification level is the expected one.
"""

import argparse
import sys

from asn1crypto import pem, x509
from pyhanko.pdf_utils.reader import PdfFileReader
from pyhanko.sign.validation import validate_pdf_signature
from pyhanko.sign.validation.status import ModificationLevel, SignatureCoverageLevel
from pyhanko_certvalidator import ValidationContext


def load_certificate(path):
    with open(path, "rb") as handle:
        data = handle.read()

    if pem.detect(data):
        _, _, data = pem.unarmor(data)

    return x509.Certificate.load(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--trust", required=True, help="trust anchor certificate (PEM or DER)")
    parser.add_argument("--expect-certification", required=True, choices=["none", "1", "2", "3"],
                        help="the DocMDP access permissions of the signature, or none for an approval signature")
    parser.add_argument("pdf", help="the signed file")
    arguments = parser.parse_args()

    trust_anchor = load_certificate(arguments.trust)
    validation_context = ValidationContext(trust_roots=[trust_anchor], allow_fetching=False)

    with open(arguments.pdf, "rb") as handle:
        reader = PdfFileReader(handle)
        signatures = reader.embedded_signatures
        if len(signatures) != 1:
            print(f"Expected one signature, found {len(signatures)}")
            return 1

        signature = signatures[0]
        status = validate_pdf_signature(signature, validation_context)
        print(status.pretty_print_details())

        # docmdp_level is the DocMDP level of a certification signature, None otherwise
        docmdp_level = signature.docmdp_level
        certification = "none" if docmdp_level is None else str(docmdp_level.value)
        print(f"Certification: {certification}")

        failures = []
        if not status.intact:
            failures.append("the signature is not intact")
        if not status.valid:
            failures.append("the signature is not valid")
        if not status.trusted:
            failures.append("the signer is not trusted")
        if status.coverage != SignatureCoverageLevel.ENTIRE_FILE:
            failures.append(f"the signature covers {status.coverage}, not the entire file")
        if status.modification_level != ModificationLevel.NONE:
            failures.append(f"the file was modified after signing: {status.modification_level}")
        if certification != arguments.expect_certification:
            failures.append(f"the certification is {certification}, expected {arguments.expect_certification}")

    for failure in failures:
        print(f"FAILED: {failure}")

    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
