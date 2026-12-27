#!/usr/bin/env python3
"""Generate the CMS test signatures in fixtures/signatures.

Each file is a DER encoded CMS ContentInfo that the verifier must reject with
a specific status. The unit tests embed them, so the tests do not depend on how
the OpenSSL of the build writes a CMS.

    python3 scripts/generate_signature_fixtures.py

Writes:

- signed-data-without-certificates.der  a SHA-256 signature of the bytes
                                        "Hello, World!" by
                                        certificates/Test_Chain_Leaf.pfx, without
                                        any certificate, so the signer
                                        certificate is missing
- signed-data-without-signers.der       a SignedData without a SignerInfo, so
                                        there is no signature value to check
- data-content-info.der                 a ContentInfo of the type Data, which
                                        carries no signature

The signature holds a signing time, so each run writes different bytes for
signed-data-without-certificates.der. Requires the OpenSSL 3 command line.
Python standard library only.
"""

import argparse
import subprocess
import tempfile
from pathlib import Path

MESSAGE = b"Hello, World!"
PASSWORD = "test"


def openssl(*arguments):
    subprocess.run(["openssl", *arguments], check=True)


def main():
    repository = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", default=repository / "fixtures" / "signatures", type=Path)
    parser.add_argument("--signer", default=repository / "fixtures" / "certificates" / "Test_Chain_Leaf.pfx", type=Path)
    arguments = parser.parse_args()

    arguments.output.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)

        message = work / "message.txt"
        message.write_bytes(MESSAGE)

        signer = work / "signer.pem"
        openssl("pkcs12", "-in", str(arguments.signer), "-passin", f"pass:{PASSWORD}", "-nodes", "-out", str(signer))

        # -nocerts leaves out the signer certificate and the rest of the chain
        openssl("cms", "-sign", "-binary", "-nocerts", "-md", "sha256",
                "-in", str(message), "-signer", str(signer), "-inkey", str(signer),
                "-outform", "DER", "-out", str(arguments.output / "signed-data-without-certificates.der"))

        # A PKCS#7 SignedData without certificates or CRLs has no SignerInfo
        openssl("crl2pkcs7", "-nocrl", "-outform", "DER",
                "-out", str(arguments.output / "signed-data-without-signers.der"))

        # A ContentInfo of the type Data with empty content
        empty = work / "empty.txt"
        empty.write_bytes(b"")
        openssl("cms", "-data_create", "-binary", "-in", str(empty),
                "-outform", "DER", "-out", str(arguments.output / "data-content-info.der"))


if __name__ == "__main__":
    main()
