# Reads the manifest.json of the vanillapdf-testdata corpus.
#
# The manifest is keyed by the repo-relative path of each fixture, and every
# path in it resolves against the extracted testdata root. This module is the
# only place that knows the names of the manifest keys. The runner scripts
# turn a Fixture into the command line options of their own test program.

import io
import json
import posixpath

USER_PASSWORD_KEY = "user_password"
OWNER_PASSWORD_KEY = "owner_password"
CERTIFICATE_KEY = "certificate"
SKIP_KEY = "skip"
MERGE_KEY = "merge_file"
SIGNING_KEY = "signing_certificate"


def load(manifest_path):
    with io.open(manifest_path, encoding='utf8') as manifest_file:
        return json.load(manifest_file)


def resolve(testdata_root, path):
    # posixpath keeps the joined separators forward slashes on every host:
    # the paths are consumed by the test binary, which may run on a remote
    # device (Android via the adb launcher) where only POSIX paths are valid.
    return posixpath.join(testdata_root, path)


class Fixture:
    """One fixture of the manifest, with every path resolved against the testdata root.

    Optional values are None when the manifest does not have them. The passwords
    may be empty strings, which is a valid password.
    """

    def __init__(self, manifest, testdata_root, key):
        config = manifest.get("config", {})
        entry = manifest["files"][key]

        self.key = key
        self.path = resolve(testdata_root, key)

        self.user_password = entry.get(USER_PASSWORD_KEY)
        self.owner_password = entry.get(OWNER_PASSWORD_KEY)

        self.certificate = None
        if (CERTIFICATE_KEY in entry):
            self.certificate = resolve(testdata_root, entry[CERTIFICATE_KEY])

        # The steps the fixture does not support: process, save, edit, incremental_save
        self.skip = list(entry.get(SKIP_KEY, []))

        # The same merge file and signing certificate serve every fixture
        self.merge_file = None
        if (MERGE_KEY in config):
            self.merge_file = resolve(testdata_root, config[MERGE_KEY])

        self.signing_certificate = None
        if (SIGNING_KEY in config):
            self.signing_certificate = resolve(testdata_root, config[SIGNING_KEY])


def load_fixture(manifest_path, testdata_root, key):
    manifest = load(manifest_path)
    return Fixture(manifest, testdata_root, key)
