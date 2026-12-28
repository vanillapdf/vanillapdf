#!/usr/bin/env python3
"""Generate the CMS test signatures in fixtures/signatures.

Each file is a DER encoded CMS ContentInfo that the verifier must reject with
a specific status. They sign the bytes "Hello, World!", detached unless noted. The unit tests embed them, so the tests do not depend on how
the OpenSSL of the build writes a CMS.

    python3 scripts/generate_signature_fixtures.py

Writes:

- signed-data-without-certificates.der  a SHA-256 signature by
                                        certificates/Test_Chain_Leaf.pfx, without
                                        any certificate, so the signer
                                        certificate is missing
- signed-data-encapsulated.der          a SHA-256 signature by
                                        certificates/Test_Chain_Leaf.pfx, with
                                        its certificate, that carries the signed
                                        bytes inside of the CMS instead of
                                        signing them detached
- signed-data-md4.der                   an MD4 signature by
                                        certificates/Test_4kRSA_SHA3_512.pfx, with
                                        its certificate. MD4 comes only from the
                                        OpenSSL legacy provider, so without it
                                        the signature cannot be checked
- signed-data-without-signers.der       a SignedData without a SignerInfo, so
                                        there is no signature value to check
- data-content-info.der                 a ContentInfo of the type Data, which
                                        carries no signature

The signatures hold a signing time, so each run writes different bytes for
them. Requires the OpenSSL 3 command line with its legacy provider. Python
standard library only.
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
    arguments = parser.parse_args()

    certificates = repository / "fixtures" / "certificates"

    arguments.output.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)

        message = work / "message.txt"
        message.write_bytes(MESSAGE)

        ecdsa_signer = work / "ecdsa_signer.pem"
        openssl("pkcs12", "-in", str(certificates / "Test_Chain_Leaf.pfx"), "-passin", f"pass:{PASSWORD}",
                "-nodes", "-out", str(ecdsa_signer))

        # -nocerts leaves out the signer certificate and the rest of the chain
        openssl("cms", "-sign", "-binary", "-nocerts", "-md", "sha256",
                "-in", str(message), "-signer", str(ecdsa_signer), "-inkey", str(ecdsa_signer),
                "-outform", "DER", "-out", str(arguments.output / "signed-data-without-certificates.der"))

        # -nodetach puts the signed bytes into the CMS, which a PDF signature never does
        openssl("cms", "-sign", "-binary", "-nodetach", "-md", "sha256",
                "-in", str(message), "-signer", str(ecdsa_signer), "-inkey", str(ecdsa_signer),
                "-outform", "DER", "-out", str(arguments.output / "signed-data-encapsulated.der"))

        # ECDSA has no signature algorithm with MD4, RSA has
        rsa_signer = work / "rsa_signer.pem"
        openssl("pkcs12", "-in", str(certificates / "Test_4kRSA_SHA3_512.pfx"), "-passin", f"pass:{PASSWORD}",
                "-nodes", "-out", str(rsa_signer))

        openssl("cms", "-sign", "-binary", "-md", "md4", "-provider", "legacy", "-provider", "default",
                "-in", str(message), "-signer", str(rsa_signer), "-inkey", str(rsa_signer),
                "-outform", "DER", "-out", str(arguments.output / "signed-data-md4.der"))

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
