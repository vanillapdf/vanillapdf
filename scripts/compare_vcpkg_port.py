#!/usr/bin/env python3
"""
Compare the vcpkg port in microsoft/vcpkg with the port we last submitted.

The release workflow replaces the port in microsoft/vcpkg with our copy in
ports/vanillapdf/. vcpkg maintainers can change the port during the review of
a port update. Such a change is in microsoft/vcpkg, but not in our copy, and
the next replace would undo it.

This script compares the upstream port with our port at the release that
upstream has. The version, the port version and the SHA512 of the source
archive are expected to differ and are ignored. Any other difference is a
change that was made upstream after our submission: the script prints it and
fails, so that a person can sync our copy or accept the difference.

Usage:
    python scripts/compare_vcpkg_port.py <our-port-dir> <upstream-port-dir>
"""

import argparse
import difflib
import json
import re
import sys
from pathlib import Path

SHA512_PATTERN = re.compile(r'SHA512 [0-9a-fA-F]{128}')
VERSION_KEYS = ('version', 'version-semver', 'version-date', 'version-string', 'port-version')


def dependency_name(dependency) -> str:
    """Get the name of a vcpkg.json dependency, which is a string or an object."""
    if isinstance(dependency, dict):
        return dependency.get('name', '')

    return dependency


def normalize_manifest(text: str) -> str:
    """Normalize vcpkg.json: no version fields, sorted dependencies, fixed format."""
    data = json.loads(text)
    for key in VERSION_KEYS:
        data.pop(key, None)

    # vcpkg format-manifest sorts the dependencies, our copy may not
    if 'dependencies' in data:
        data['dependencies'] = sorted(data['dependencies'], key=dependency_name)

    return json.dumps(data, indent=2, sort_keys=True) + '\n'


def normalize_file(name: str, text: str) -> str:
    """Normalize a port file, so that only unexpected differences remain."""
    text = text.replace('\r\n', '\n')
    if name == 'vcpkg.json':
        return normalize_manifest(text)

    return SHA512_PATTERN.sub('SHA512 <sha512>', text)


def read_port(port_dir: Path) -> dict:
    """Read all files of a port directory, normalized, keyed by the file name."""
    files = {}
    for path in sorted(port_dir.iterdir()):
        if path.is_file():
            files[path.name] = normalize_file(path.name, path.read_text(encoding='utf-8'))

    return files


def compare_ports(ours: dict, upstream: dict) -> list:
    """Get the unified diff lines between our port and the upstream port."""
    diff = []
    for name in sorted(set(ours) | set(upstream)):
        our_lines = ours.get(name, '').splitlines(keepends=True)
        upstream_lines = upstream.get(name, '').splitlines(keepends=True)
        our_label = f'ours/{name}' if name in ours else '/dev/null'
        upstream_label = f'upstream/{name}' if name in upstream else '/dev/null'
        diff.extend(difflib.unified_diff(our_lines, upstream_lines, our_label, upstream_label))

    # A file without a final newline would join its last line with the next one
    return [line if line.endswith('\n') else line + '\n' for line in diff]


def main():
    parser = argparse.ArgumentParser(
        description="Compare the upstream vcpkg port with the port we last submitted"
    )
    parser.add_argument('ours', type=Path,
                        help='Our ports/vanillapdf at the release that upstream has')
    parser.add_argument('upstream', type=Path,
                        help='ports/vanillapdf in microsoft/vcpkg')
    args = parser.parse_args()

    for port_dir in (args.ours, args.upstream):
        if not port_dir.is_dir():
            print(f"Error: {port_dir} is not a directory")
            sys.exit(2)

    diff = compare_ports(read_port(args.ours), read_port(args.upstream))
    if not diff:
        print("The upstream port matches our port, apart from the version and the SHA512")
        return

    print("The upstream port differs from our port in more than the version and the SHA512.")
    print("vcpkg maintainers probably changed it after our last submission.")
    print("Sync ports/vanillapdf/ with these changes, or accept the difference explicitly.\n")
    sys.stdout.writelines(diff)
    sys.exit(1)


if __name__ == '__main__':
    main()
