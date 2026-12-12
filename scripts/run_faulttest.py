#!/usr/bin/python

# Runs the fault injection sweeps CorpusSweep.<point> of vanillapdf.faulttest
# for a single fixture of the test corpus.
#
# The password, the certificate and the skip flags come from the
# vanillapdf-testdata manifest.json, see testdata_manifest.py. The sweep
# offset comes from the environment variable VANILLAPDF_FAULTTEST_OFFSET,
# which the program reads itself.

import argparse
import subprocess
import sys

import testdata_manifest

# Maps a manifest "skip" value to the vanillapdf.faulttest command line option.
# The sweep does not edit the document, so "edit" has no option
SKIP_OPTIONS = {
    "process": "--skip-process",
    "save": "--skip-save",
    "incremental_save": "--skip-incremental-save",
}


def parse_arguments():
    parser = argparse.ArgumentParser(description="Run the fault injection sweeps of a single fixture through vanillapdf.faulttest")
    parser.add_argument("--exe", required=True, help="path to the vanillapdf.faulttest executable")
    parser.add_argument("--testdata-root", required=True, help="root the manifest paths resolve against")
    parser.add_argument("--key", required=True, help="manifest key (repo-relative path) of this fixture")
    parser.add_argument("--manifest", required=True, help="path to manifest.json")
    return parser.parse_args()


def build_parameters(args, fixture):
    parameters = [args.exe, "--gtest_filter=CorpusSweep.*", "--document=" + fixture.path]

    # One sweep is enough, so one password: the user password opens every
    # fixture that has one, the owner password the others
    password = fixture.user_password
    if (password is None):
        password = fixture.owner_password

    if (password is not None):
        parameters.append("--password=" + password)

    if (fixture.certificate is not None):
        parameters.append("--certificate=" + fixture.certificate)

    skip_options = [SKIP_OPTIONS[skip] for skip in fixture.skip if skip in SKIP_OPTIONS]

    # The incremental save is not finished yet, so the sweep skips it for every
    # document: a document saved incrementally without changes cannot be opened again
    if (SKIP_OPTIONS["incremental_save"] not in skip_options):
        skip_options.append(SKIP_OPTIONS["incremental_save"])

    return parameters + skip_options


def main():
    args = parse_arguments()

    fixture = testdata_manifest.load_fixture(args.manifest, args.testdata_root, args.key)
    parameters = build_parameters(args, fixture)

    # The output stays: each sweep prints its summary, and each failing hit
    # the call stack of the injected fault
    return subprocess.call(parameters)


if __name__ == "__main__":
    sys.exit(main())
