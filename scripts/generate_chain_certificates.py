#!/usr/bin/env python3
"""Generate the three-level test certificate chain in fixtures/certificates.

The chain is root -> intermediate -> leaf, all ECDSA P-256 with SHA-256 and
valid for 100 years. The unit tests use it to check that a trusted
intermediate CA ends the chain only with AllowPartialChainFlag.

    python3 scripts/generate_chain_certificates.py

Writes:

- Test_Chain_Root.der          self-signed root CA certificate
- Test_Chain_Intermediate.der  intermediate CA certificate, issued by the root
- Test_Chain_Leaf.pfx          leaf key and certificate, issued by the
                               intermediate; the PKCS#12 bag also holds the
                               intermediate, so a signature embeds it. Password "test"

The private keys of the root and the intermediate are discarded. Requires the
OpenSSL 3 command line. Python standard library only.
"""

import argparse
import subprocess
import tempfile
from pathlib import Path

VALIDITY_DAYS = "36500"
PASSWORD = "test"

ROOT_EXTENSIONS = """\
basicConstraints = critical, CA:TRUE
keyUsage = critical, keyCertSign, cRLSign
subjectKeyIdentifier = hash
"""

INTERMEDIATE_EXTENSIONS = """\
basicConstraints = critical, CA:TRUE, pathlen:0
keyUsage = critical, keyCertSign, cRLSign
subjectKeyIdentifier = hash
authorityKeyIdentifier = keyid
"""

LEAF_EXTENSIONS = """\
basicConstraints = critical, CA:FALSE
keyUsage = critical, digitalSignature, nonRepudiation
subjectKeyIdentifier = hash
authorityKeyIdentifier = keyid
"""


def openssl(*arguments):
    subprocess.run(["openssl", *arguments], check=True)


def generate_key(path):
    openssl("genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256", "-out", str(path))


def issue_certificate(work, name, subject, extensions, issuer_name):
    key = work / f"{name}.key"
    request = work / f"{name}.csr"
    certificate = work / f"{name}.pem"
    extensions_file = work / f"{name}.ext"

    generate_key(key)
    extensions_file.write_text(extensions)
    openssl("req", "-new", "-key", str(key), "-subj", subject, "-out", str(request))

    if issuer_name is None:
        issuer_arguments = ["-signkey", str(key)]
    else:
        issuer_arguments = [
            "-CA", str(work / f"{issuer_name}.pem"),
            "-CAkey", str(work / f"{issuer_name}.key"),
            "-CAcreateserial",
        ]

    openssl(
        "x509", "-req", "-in", str(request), *issuer_arguments,
        "-days", VALIDITY_DAYS, "-sha256",
        "-extfile", str(extensions_file),
        "-out", str(certificate),
    )

    return certificate


def to_der(pem, der):
    openssl("x509", "-in", str(pem), "-outform", "DER", "-out", str(der))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", default=Path(__file__).resolve().parent.parent / "fixtures" / "certificates", type=Path)
    arguments = parser.parse_args()

    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)

        root = issue_certificate(work, "root", "/C=SK/O=vanillapdf test/CN=Test Chain Root CA", ROOT_EXTENSIONS, None)
        intermediate = issue_certificate(work, "intermediate", "/C=SK/O=vanillapdf test/CN=Test Chain Intermediate CA", INTERMEDIATE_EXTENSIONS, "root")
        leaf = issue_certificate(work, "leaf", "/C=SK/O=vanillapdf test/CN=Test Chain Leaf", LEAF_EXTENSIONS, "intermediate")

        to_der(root, arguments.output / "Test_Chain_Root.der")
        to_der(intermediate, arguments.output / "Test_Chain_Intermediate.der")

        openssl(
            "pkcs12", "-export",
            "-inkey", str(work / "leaf.key"),
            "-in", str(leaf),
            "-certfile", str(intermediate),
            "-name", "Test Chain Leaf",
            "-passout", f"pass:{PASSWORD}",
            "-out", str(arguments.output / "Test_Chain_Leaf.pfx"),
        )


if __name__ == "__main__":
    main()
