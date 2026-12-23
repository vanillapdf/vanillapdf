#!/usr/bin/env python3
"""Generate the test certificates and CRLs for revocation checking in fixtures/certificates.

The chain is root -> intermediate -> two leaves, all ECDSA P-256 with SHA-256
and valid for 100 years. The intermediate revokes one of the leaves. The unit
tests use it to check CRL based revocation checking.

    python3 scripts/generate_revocation_certificates.py

Writes:

- Test_Revocation_Root.der              self-signed root CA certificate
- Test_Revocation_Intermediate.der      intermediate CA certificate, issued by the root
- Test_Revocation_Good.pfx              leaf key and certificate, issued by the intermediate, not revoked
- Test_Revocation_Revoked.pfx           leaf key and certificate, issued by the intermediate, revoked
- Test_Revocation_Root.crl              CRL of the root, DER, no entries, valid for 100 years
- Test_Revocation_Intermediate.crl      CRL of the intermediate, DER, revokes Test_Revocation_Revoked,
                                        valid for 100 years
- Test_Revocation_Intermediate_PEM.crl  the same CRL of the intermediate, PEM
- Test_Revocation_Bundle_PEM.crl        the CRLs of the root and of the intermediate in one PEM file
- Test_Revocation_Expired.crl          CRL of the intermediate, DER, no entries, valid only in 2000

The PKCS#12 bags of the leaves also hold the intermediate, so a signature
embeds it. Their password is "test". The private keys of the root and the
intermediate are discarded. Requires the OpenSSL 3 command line. Python
standard library only.
"""

import argparse
import tempfile
from pathlib import Path

from generate_chain_certificates import (
    INTERMEDIATE_EXTENSIONS,
    LEAF_EXTENSIONS,
    PASSWORD,
    ROOT_EXTENSIONS,
    issue_certificate,
    openssl,
    to_der,
)

CRL_DAYS = "36500"

# A minimal "openssl ca" setup: the CRL needs the database of issued and
# revoked certificates, the certificates themselves are issued by
# issue_certificate.
CA_CONFIGURATION = """\
[ ca ]
default_ca = test_ca

[ test_ca ]
database = {database}
certificate = {certificate}
private_key = {private_key}
default_md = sha256
crl_extensions = crl_extensions

[ crl_extensions ]
authorityKeyIdentifier = keyid
"""


def write_ca_configuration(work, name):
    database = work / f"{name}.index"
    database.write_text("")

    configuration = work / f"{name}.cnf"
    configuration.write_text(CA_CONFIGURATION.format(
        database=database.as_posix(),
        certificate=(work / f"{name}.pem").as_posix(),
        private_key=(work / f"{name}.key").as_posix(),
    ))

    return configuration


def revoke(configuration, certificate):
    openssl("ca", "-config", str(configuration), "-revoke", str(certificate), "-crl_reason", "keyCompromise")


def generate_crl(configuration, output, *validity):
    pem = output.with_suffix(".pem")
    openssl("ca", "-config", str(configuration), "-gencrl", *validity, "-out", str(pem))
    openssl("crl", "-in", str(pem), "-outform", "DER", "-out", str(output))
    pem.unlink()


def export_leaf(work, name, intermediate, output):
    openssl(
        "pkcs12", "-export",
        "-inkey", str(work / f"{name}.key"),
        "-in", str(work / f"{name}.pem"),
        "-certfile", str(intermediate),
        "-name", name,
        "-passout", f"pass:{PASSWORD}",
        "-out", str(output),
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", default=Path(__file__).resolve().parent.parent / "fixtures" / "certificates", type=Path)
    arguments = parser.parse_args()

    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)

        root = issue_certificate(work, "root", "/C=SK/O=vanillapdf test/CN=Test Revocation Root CA", ROOT_EXTENSIONS, None)
        intermediate = issue_certificate(work, "intermediate", "/C=SK/O=vanillapdf test/CN=Test Revocation Intermediate CA", INTERMEDIATE_EXTENSIONS, "root")
        issue_certificate(work, "Test_Revocation_Good", "/C=SK/O=vanillapdf test/CN=Test Revocation Good", LEAF_EXTENSIONS, "intermediate")
        revoked = issue_certificate(work, "Test_Revocation_Revoked", "/C=SK/O=vanillapdf test/CN=Test Revocation Revoked", LEAF_EXTENSIONS, "intermediate")

        to_der(root, arguments.output / "Test_Revocation_Root.der")
        to_der(intermediate, arguments.output / "Test_Revocation_Intermediate.der")

        export_leaf(work, "Test_Revocation_Good", intermediate, arguments.output / "Test_Revocation_Good.pfx")
        export_leaf(work, "Test_Revocation_Revoked", intermediate, arguments.output / "Test_Revocation_Revoked.pfx")

        root_configuration = write_ca_configuration(work, "root")
        generate_crl(root_configuration, arguments.output / "Test_Revocation_Root.crl", "-crldays", CRL_DAYS)

        # The expired CRL is made before the revocation, so it has no entries
        intermediate_configuration = write_ca_configuration(work, "intermediate")
        generate_crl(
            intermediate_configuration, arguments.output / "Test_Revocation_Expired.crl",
            "-crl_lastupdate", "20000101000000Z", "-crl_nextupdate", "20000201000000Z",
        )

        revoke(intermediate_configuration, revoked)
        intermediate_crl = arguments.output / "Test_Revocation_Intermediate.crl"
        generate_crl(intermediate_configuration, intermediate_crl, "-crldays", CRL_DAYS)

        # The same CRL in PEM, for the tests of the PEM input
        intermediate_pem_crl = arguments.output / "Test_Revocation_Intermediate_PEM.crl"
        openssl("crl", "-inform", "DER", "-in", str(intermediate_crl), "-outform", "PEM",
                "-out", str(intermediate_pem_crl))

        # The CRLs of the root and of the intermediate in one PEM file, for the tests of a PEM bundle
        root_pem_crl = work / "root_crl.pem"
        openssl("crl", "-inform", "DER", "-in", str(arguments.output / "Test_Revocation_Root.crl"), "-outform", "PEM",
                "-out", str(root_pem_crl))
        bundle = root_pem_crl.read_bytes() + intermediate_pem_crl.read_bytes()
        (arguments.output / "Test_Revocation_Bundle_PEM.crl").write_bytes(bundle)


if __name__ == "__main__":
    main()
