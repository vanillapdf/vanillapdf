#!/usr/bin/env python3
"""Generate a test signing certificate whose common name is a BMPString.

A BMPString holds UCS-2 (big endian, two bytes per character), so the raw
bytes of a common name such as "Jane" are 00 4A 00 61 00 6E 00 65. The unit
tests use it to check that the verifier reports the signer's name as UTF-8
text, whatever string type the certificate uses.

    python3 scripts/generate_bmpstring_certificate.py

Writes:

- Test_BMPString.pfx  self-signed ECDSA P-256 key and certificate, valid for
                      100 years, password "test"

OpenSSL picks the narrowest string type that holds the name. With the string
mask "default" a name with a character beyond Latin-1 ("Ž", U+017D) becomes a
BMPString, not a UTF8String. The subject is read from the configuration file,
so the non-ASCII name never passes through the command line. Requires the
OpenSSL 3 command line. Python standard library only.
"""

import argparse
import subprocess
import tempfile
from pathlib import Path

VALIDITY_DAYS = "36500"
PASSWORD = "test"

# The tests compare the reported name with this text, keep them in step
COMMON_NAME = "Test_BMPString Žluťoučký kůň"

REQUEST_CONFIGURATION = f"""\
[req]
prompt = no
utf8 = yes
string_mask = default
distinguished_name = subject
x509_extensions = extensions

[subject]
O = vanillapdf test
CN = {COMMON_NAME}

[extensions]
basicConstraints = critical, CA:FALSE
keyUsage = critical, digitalSignature, nonRepudiation
subjectKeyIdentifier = hash
"""


def openssl(*arguments):
    subprocess.run(["openssl", *arguments], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", default=Path(__file__).resolve().parent.parent / "fixtures" / "certificates", type=Path)
    arguments = parser.parse_args()

    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)

        key = work / "key.pem"
        certificate = work / "certificate.pem"
        configuration = work / "request.cnf"

        configuration.write_text(REQUEST_CONFIGURATION, encoding="utf-8")

        openssl("genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256", "-out", str(key))
        openssl(
            "req", "-new", "-x509",
            "-config", str(configuration),
            "-key", str(key),
            "-days", VALIDITY_DAYS, "-sha256",
            "-out", str(certificate),
        )

        openssl(
            "pkcs12", "-export",
            "-inkey", str(key),
            "-in", str(certificate),
            "-name", "Test BMPString",
            "-passout", f"pass:{PASSWORD}",
            "-out", str(arguments.output / "Test_BMPString.pfx"),
        )


if __name__ == "__main__":
    main()
