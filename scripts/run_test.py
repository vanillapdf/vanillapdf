#!/usr/bin/python

# Runs a single test fixture through vanillapdf.test.
#
# Expectations (passwords, skip flags, merge/signing fixtures) come from the
# vanillapdf-testdata manifest.json, keyed by the fixture's repo-relative path,
# see testdata_manifest.py. Every path in the manifest resolves against the
# extracted testdata root, so the fixture, the merge file, the signing
# certificate and any decryption certificate all live inside the fetched corpus.

import argparse
import subprocess
import sys

import testdata_manifest

LICENSE_OPTION = "-l"
PASSWORD_OPTION = "-p"
CERTIFICATE_OPTION = "-k"
MERGE_OPTION = "-m"
QUIET_OPTION = "-q"
SIGNING_CERTIFICATE_OPTION = "-sc"

# Maps a manifest "skip" value to the vanillapdf.test command line option
SKIP_OPTIONS = {
    "process": "-sp",
    "save": "-ss",
    "edit": "-se",
    "incremental_save": "-si",
}


def parse_arguments():
    parser = argparse.ArgumentParser(description="Run a single fixture through vanillapdf.test")
    parser.add_argument("--exe", required=True, help="path to the vanillapdf.test executable")
    parser.add_argument("--testdata-root", required=True, help="root the manifest paths resolve against")
    parser.add_argument("--key", required=True, help="manifest key (repo-relative path) of this fixture")
    parser.add_argument("--manifest", required=True, help="path to manifest.json")
    parser.add_argument("--license", required=True, help="path to the license file")
    parser.add_argument("--launcher", nargs="+", help="optional launcher command that executes the test binary (e.g. the adb wrapper when cross-compiling for Android); may span multiple words")
    return parser.parse_args()


def build_base_parameters(args, fixture):
    # Common parameters for every invocation of this fixture
    parameters = [args.exe, fixture.path, LICENSE_OPTION, args.license, QUIET_OPTION]

    if (args.launcher):
        parameters = args.launcher + parameters

    if (fixture.merge_file is not None):
        parameters.append(MERGE_OPTION)
        parameters.append(fixture.merge_file)

    for skip in fixture.skip:
        parameters.append(SKIP_OPTIONS[skip])

    if (fixture.signing_certificate is not None):
        parameters.append(SIGNING_CERTIFICATE_OPTION)
        parameters.append(fixture.signing_certificate)

    return parameters


def run(parameters):
    # Route stdout to devnull: successful runs can emit large volumes of output
    # and dominate the runtime. stderr is left intact so failures stay visible.
    return subprocess.call(parameters, stdout=subprocess.DEVNULL)


def main():
    args = parse_arguments()

    fixture = testdata_manifest.load_fixture(args.manifest, args.testdata_root, args.key)
    base_parameters = build_base_parameters(args, fixture)

    # Encrypted fixtures carry their credentials in the manifest entry
    if (fixture.user_password is not None or fixture.owner_password is not None):
        rv = -1

        if (fixture.user_password is not None):
            rv = run(base_parameters + [PASSWORD_OPTION, fixture.user_password])
            if (rv != 0):
                return rv

        if (fixture.owner_password is not None):
            rv = run(base_parameters + [PASSWORD_OPTION, fixture.owner_password])
            if (rv != 0):
                return rv

        return rv

    # Authentication using a certificate (path resolves inside the testdata root)
    if (fixture.certificate is not None):
        return run(base_parameters + [CERTIFICATE_OPTION, fixture.certificate])

    # Unencrypted fixture: default behavior
    return run(base_parameters)


if __name__ == "__main__":
    sys.exit(main())
