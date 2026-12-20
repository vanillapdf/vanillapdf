#!/usr/bin/env python3
"""Generate the certified PDF fixtures of the incremental signing tests.

A certification signature (ISO 32000-2, 12.8.2.2) limits the changes that a
later revision may make. Its /DocMDP transform parameters hold the access
permissions /P. pyHanko writes the certification signature as an incremental
update of fixtures/nested-pages.pdf, with the test key
fixtures/certificates/Test_EC384_SHA512.pfx (password "test"):

- certified-no-changes.pdf: /P 1, no changes are permitted
- certified-form-filling.pdf: /P 2, filling in forms and signing are permitted

The signing time is part of the signature, so every run gives different bytes.

Requires pyHanko (pip install pyhanko).

Usage:
    python scripts/generate_certified_fixtures.py [output directory]

The output directory defaults to fixtures/.
"""

import os
import sys

from pyhanko.pdf_utils.incremental_writer import IncrementalPdfFileWriter
from pyhanko.sign import fields, signers


def certify(source_path, key_path, permissions, output_path):
    signer = signers.SimpleSigner.load_pkcs12(pfx_file=key_path, passphrase=b"test")
    signature_metadata = signers.PdfSignatureMetadata(
        field_name="Certification",
        certify=True,
        docmdp_permissions=permissions,
    )
    field_specification = fields.SigFieldSpec(sig_field_name="Certification")

    with open(source_path, "rb") as source:
        writer = IncrementalPdfFileWriter(source)
        with open(output_path, "wb") as output:
            signers.sign_pdf(
                writer,
                signature_metadata,
                signer=signer,
                new_field_spec=field_specification,
                output=output,
            )


def main():
    script_directory = os.path.dirname(os.path.abspath(__file__))
    fixtures_directory = os.path.join(script_directory, "..", "fixtures")
    output_directory = sys.argv[1] if len(sys.argv) > 1 else fixtures_directory

    source_path = os.path.join(fixtures_directory, "nested-pages.pdf")
    key_path = os.path.join(fixtures_directory, "certificates", "Test_EC384_SHA512.pfx")

    fixtures = {
        "certified-no-changes.pdf": fields.MDPPerm.NO_CHANGES,
        "certified-form-filling.pdf": fields.MDPPerm.FILL_FORMS,
    }

    for name, permissions in fixtures.items():
        output_path = os.path.join(output_directory, name)
        certify(source_path, key_path, permissions, output_path)
        print(f"{output_path}: {os.path.getsize(output_path)} bytes")


if __name__ == "__main__":
    main()
