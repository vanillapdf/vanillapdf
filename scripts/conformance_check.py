#!/usr/bin/env python3
"""
External PDF conformance validation using qpdf.

Saves each test PDF through vanillapdf.tools and validates the output with
``qpdf --check``. ``--mode`` selects how the file is saved - re-saved as a
whole (``resave``) or as an incremental update (``incremental``). Each run
covers one mode, so a failure points at a single scenario.
An incremental update must also keep the original bytes and append to them,
and qpdf has to read the modification date it sets and a new second element
of the document ID.

Which files to test is an opt-in allowlist (conformance_check.cfg), keyed by
corpus-relative path. Passwords for encrypted files come from the corpus
manifest.json (single source of truth), not the allowlist.

Any qpdf warning fails the check. A warning about a defect the original
document already carries, which vanillapdf keeps as it is, can be tolerated:
the ToleratedWarnings section of the config maps such a file to the reason.
All qpdf warnings are then accepted for that file, errors still fail.

Usage:
    python scripts/conformance_check.py \
        --tools-binary build/.../vanillapdf.tools[.exe] \
        --source-dir <extracted corpus dir> \
        --config scripts/conformance_check.cfg \
        --mode incremental
        # --manifest defaults to <source-dir>/../manifest.json
        # --mode defaults to resave
"""

import argparse
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

import testdata_manifest


def load_config(config_path):
    with io.open(config_path, encoding="utf8") as fh:
        return json.load(fh)


def password_for(rel_path, manifest, testdata_root):
    """Return a password for corpus file *rel_path* from the manifest, or None.

    The owner password when the file has one, otherwise the user password.
    """
    key = "corpus/" + rel_path
    if key not in manifest.get("files", {}):
        return None

    fixture = testdata_manifest.Fixture(manifest, testdata_root, key)
    if fixture.owner_password is not None:
        return fixture.owner_password

    return fixture.user_password


def _collect_output(result):
    """Safely concatenate stdout and stderr, handling None."""
    parts = []
    if result.stdout:
        parts.append(result.stdout)
    if result.stderr:
        parts.append(result.stderr)
    return "\n".join(parts)


def run_resave(tools_binary, src, dst, password=None, timeout=120):
    """Run ``vanillapdf.tools resave`` and return (returncode, output)."""
    cmd = [tools_binary, "resave", "-s", src, "-d", dst]
    if password is not None:
        cmd += ["-p", password]
    result = subprocess.run(
        cmd, capture_output=True, encoding="utf-8", errors="replace",
        timeout=timeout,
    )
    return result.returncode, _collect_output(result)


def run_incremental(tools_binary, src, dst, password=None, timeout=120):
    """Run ``vanillapdf.tools incremental`` and return (returncode, output)."""
    cmd = [tools_binary, "incremental", "-s", src, "-d", dst]
    if password is not None:
        cmd += ["-p", password]
    result = subprocess.run(
        cmd, capture_output=True, encoding="utf-8", errors="replace",
        timeout=timeout,
    )
    return result.returncode, _collect_output(result)


SAVE_MODES = {
    "resave": run_resave,
    "incremental": run_incremental,
}


def check_incremental_update(src, dst):
    """Return why *dst* is not an incremental update of *src*, or None.

    An update appends to the original bytes, which stay untouched (7.5.6).
    ``vanillapdf.tools incremental`` always changes the document, so an
    output without appended bytes lost the change.
    """
    with open(src, "rb") as fh:
        original = fh.read()
    with open(dst, "rb") as fh:
        updated = fh.read()

    if not updated.startswith(original):
        return "the original bytes were changed"
    if len(updated) == len(original):
        return "nothing was appended, the change was lost"
    return None


def run_qpdf_json(qpdf_binary, pdf_path, password=None, allow_warnings=False, timeout=60):
    """Run ``qpdf --json`` and return (returncode, objects or error output).

    The objects map the keys ``trailer`` and ``obj:<num> <gen> R`` to their
    values. qpdf decrypts the strings, and writes text as ``u:<text>`` and
    other strings as ``b:<hex>``. With *allow_warnings*, warnings only (exit
    code 3) count as success, the objects are complete then as well.
    """
    cmd = [qpdf_binary, "--json=2", "--json-key=qpdf", pdf_path]
    if password is not None:
        cmd += ["--password=" + password]
    result = subprocess.run(
        cmd, capture_output=True, encoding="utf-8", errors="replace",
        timeout=timeout,
    )
    returncode = result.returncode
    if allow_warnings and returncode == 3:
        returncode = 0
    if returncode != 0:
        return returncode, _collect_output(result)
    document = json.loads(result.stdout)
    return returncode, document["qpdf"][1]


def check_modification_date(objects):
    """Return why qpdf does not read the updated /ModDate, or None.

    *objects* are the objects of the update from ``run_qpdf_json``.
    ``vanillapdf.tools incremental`` sets /ModDate in the document information.
    qpdf has to read it back as a date string (7.9.4). An object written
    without the encryption of the document decrypts to arbitrary bytes, which
    ``qpdf --check`` does not notice.
    """
    trailer = objects["trailer"]["value"]
    info_reference = trailer.get("/Info")
    if info_reference is None:
        return "qpdf does not find /Info in the trailer"

    info = objects["obj:" + info_reference]["value"]
    modification_date = info.get("/ModDate")
    if modification_date is None:
        return "qpdf does not find /ModDate in /Info"

    if not re.match(r"u:D:\d{4}", modification_date):
        return f"qpdf reads /ModDate as {modification_date}"
    return None


def check_document_id(source_objects, objects):
    """Return why the /ID of the update does not follow the original, or None.

    *source_objects* and *objects* are the objects of the original and of the
    update from ``run_qpdf_json``. The first element of /ID identifies the
    document and stays, the second one changes with every update (14.4).
    An original without /ID gets one, unless it is encrypted: its keys are
    computed without the first element.
    """
    source_trailer = source_objects["trailer"]["value"]
    source_id = source_trailer.get("/ID")
    trailer = objects["trailer"]["value"]
    document_id = trailer.get("/ID")

    if source_id is None:
        if "/Encrypt" in source_trailer:
            return None
        if document_id is None:
            return "the update does not add /ID"
        return None

    if document_id is None:
        return "the update has no /ID"

    if document_id[0] != source_id[0]:
        return "the update changes the first element of /ID"
    if document_id[1] == source_id[1]:
        return "the update keeps the second element of /ID"
    return None


def check_update_with_qpdf(qpdf_binary, src, dst, password=None, allow_warnings=False):
    """Return why qpdf does not read the update *dst* of *src* as expected, or None.

    *allow_warnings* is for a file whose warnings qpdf --check found tolerated.
    """
    # The original is only read, not validated: its warnings do not matter
    rc, source_objects = run_qpdf_json(qpdf_binary, src, password, allow_warnings=True)
    if rc != 0:
        return f"qpdf --json returned {rc} for the original"

    rc, objects = run_qpdf_json(qpdf_binary, dst, password, allow_warnings=allow_warnings)
    if rc != 0:
        return f"qpdf --json returned {rc}"

    reason = check_modification_date(objects)
    if reason is not None:
        return reason
    return check_document_id(source_objects, objects)


def run_qpdf_check(qpdf_binary, pdf_path, password=None, timeout=60):
    """Run ``qpdf --check`` and return (returncode, combined output)."""
    cmd = [qpdf_binary, "--check", pdf_path]
    if password is not None:
        cmd += ["--password=" + password]
    result = subprocess.run(
        cmd, capture_output=True, encoding="utf-8", errors="replace",
        timeout=timeout,
    )
    return result.returncode, _collect_output(result)


def run_qpdf_decrypt(qpdf_binary, src, dst, password, timeout=60):
    """Run ``qpdf --decrypt`` and return (returncode, combined output)."""
    cmd = [qpdf_binary, "--decrypt", "--password=" + password, src, dst]
    result = subprocess.run(
        cmd, capture_output=True, encoding="utf-8", errors="replace",
        timeout=timeout,
    )
    return result.returncode, _collect_output(result)


def main():
    parser = argparse.ArgumentParser(
        description="Validate vanillapdf round-trip output with qpdf"
    )
    parser.add_argument(
        "--tools-binary",
        required=True,
        help="Path to the vanillapdf.tools executable",
    )
    parser.add_argument(
        "--source-dir",
        required=True,
        help="Repository root (file paths in config are relative to this)",
    )
    parser.add_argument(
        "--config",
        required=True,
        help="Path to the conformance opt-in list (conformance_check.cfg)",
    )
    parser.add_argument(
        "--manifest",
        default=None,
        help="Path to the corpus manifest.json (default: alongside the corpus)",
    )
    parser.add_argument(
        "--mode",
        choices=sorted(SAVE_MODES),
        default="resave",
        help="How vanillapdf.tools saves each file (default: resave)",
    )
    parser.add_argument(
        "--qpdf",
        default="qpdf",
        help="Path to the qpdf binary (default: qpdf)",
    )
    parser.add_argument(
        "--output-dir",
        default=None,
        help="Directory for resaved PDFs (default: auto-created temp dir)",
    )
    parser.add_argument(
        "--keep-output",
        action="store_true",
        help="Do not delete the output directory on exit",
    )
    parser.add_argument(
        "--verbose",
        action="store_true",
        help="Print details for every file, not just failures",
    )
    args = parser.parse_args()

    # Verify prerequisites
    if not os.path.isfile(args.tools_binary):
        print(f"ERROR: tools binary not found: {args.tools_binary}")
        return 1
    if not os.path.isdir(args.source_dir):
        print(f"ERROR: source directory not found: {args.source_dir}")
        return 1
    if not os.path.isfile(args.config):
        print(f"ERROR: config file not found: {args.config}")
        return 1

    # Verify qpdf is available
    try:
        subprocess.run(
            [args.qpdf, "--version"],
            capture_output=True,
            text=True,
            timeout=10,
        )
    except FileNotFoundError:
        print(f"ERROR: qpdf not found at: {args.qpdf}")
        return 1

    run_save = SAVE_MODES[args.mode]

    config = load_config(args.config)
    file_list = config.get("Files", [])
    tolerated_warnings = config.get("ToleratedWarnings", {})

    if not file_list:
        print("No files listed in config")
        return 1

    # Passwords come from the corpus manifest (single source of truth), not the
    # opt-in list. Default to the manifest co-located with the corpus.
    manifest_path = args.manifest
    if manifest_path is None:
        manifest_path = os.path.join(
            os.path.dirname(os.path.normpath(args.source_dir)), "manifest.json")
    if not os.path.isfile(manifest_path):
        print(f"ERROR: manifest not found: {manifest_path}")
        return 1
    manifest = testdata_manifest.load(manifest_path)

    # The manifest keys are relative to the testdata root, the parent of the corpus
    testdata_root = os.path.dirname(os.path.normpath(args.source_dir))

    # Prepare output directory
    tmp_created = False
    output_dir = args.output_dir
    if output_dir is None:
        output_dir = tempfile.mkdtemp(prefix="vanillapdf_conformance_")
        tmp_created = True
    else:
        os.makedirs(output_dir, exist_ok=True)

    total = 0
    passed = 0
    failed = 0
    missing = 0
    save_failures = []
    update_failures = []
    qpdf_failures = []

    for rel_path in file_list:
        pdf_path = os.path.join(args.source_dir, rel_path)
        filename = os.path.basename(pdf_path)
        total += 1

        if not os.path.isfile(pdf_path):
            missing += 1
            print(f"  MISS  {rel_path} (file not found)")
            continue

        password = password_for(rel_path, manifest, testdata_root)

        # Build output path preserving relative structure
        out_path = os.path.join(output_dir, rel_path)
        os.makedirs(os.path.dirname(out_path), exist_ok=True)

        # Step 1: save
        rc, output = run_save(
            args.tools_binary, pdf_path, out_path, password=password
        )
        if rc != 0:
            failed += 1
            save_failures.append((rel_path, output.strip()))
            print(f"  FAIL  {rel_path} ({args.mode} returned {rc})")
            if args.verbose and output.strip():
                for line in output.strip().splitlines():
                    print(f"        {line}")
            continue

        # Step 2: the incremental update has to carry the change
        if args.mode == "incremental":
            reason = check_incremental_update(pdf_path, out_path)
            if reason is not None:
                failed += 1
                update_failures.append((rel_path, reason))
                print(f"  FAIL  {rel_path} ({reason})")
                continue

        # Step 3: qpdf --check
        # Any warning fails as well (qpdf exit code 3), unless the config tolerates it for this file
        rc, output = run_qpdf_check(args.qpdf, out_path, password=password)
        has_tolerated_warnings = (rc == 3) and (rel_path in tolerated_warnings)
        if has_tolerated_warnings:
            rc = 0
            if args.verbose:
                print(f"  WARN  {rel_path} (tolerated qpdf warnings)")
        if rc != 0:
            failed += 1
            qpdf_failures.append((rel_path, output.strip()))
            print(f"  FAIL  {rel_path} (qpdf --check returned {rc})")
            if args.verbose and output.strip():
                for line in output.strip().splitlines():
                    print(f"        {line}")
            continue

        # Step 4: qpdf reads the change the incremental update carries
        if args.mode == "incremental":
            reason = check_update_with_qpdf(
                args.qpdf, pdf_path, out_path, password=password,
                allow_warnings=has_tolerated_warnings,
            )
            if reason is not None:
                failed += 1
                update_failures.append((rel_path, reason))
                print(f"  FAIL  {rel_path} ({reason})")
                continue

        passed += 1

        # Step 5: for encrypted files, verify qpdf can decrypt them
        if password is not None:
            decrypted_path = out_path + ".decrypted.pdf"
            rc, output = run_qpdf_decrypt(
                args.qpdf, out_path, decrypted_path, password=password
            )
            # qpdf exit code 3 = warnings only (not errors)
            # Known: stream /Length mismatch in encrypted files
            # https://github.com/vanillapdf/vanillapdf/issues/364
            if rc not in (0, 3):
                # Undo the pass from step 4
                passed -= 1
                failed += 1
                qpdf_failures.append((rel_path + " (decrypt)", output.strip()))
                print(f"  FAIL  {rel_path} (qpdf --decrypt returned {rc})")
                if args.verbose and output.strip():
                    for line in output.strip().splitlines():
                        print(f"        {line}")
                continue

        if args.verbose:
            print(f"  PASS  {rel_path}")

    # Summary
    print()
    print("=" * 60)
    print(f"Conformance check summary ({args.mode})")
    print(f"  Total:   {total}")
    print(f"  Passed:  {passed}")
    print(f"  Failed:  {failed}")
    if missing > 0:
        print(f"  Missing: {missing}")
    print("=" * 60)

    if save_failures:
        print()
        print(f"Save failures ({len(save_failures)}):")
        for name, msg in save_failures:
            print(f"  - {name}")
            if msg:
                for line in msg.splitlines()[:3]:
                    print(f"    {line}")

    if update_failures:
        print()
        print(f"Update failures ({len(update_failures)}):")
        for name, msg in update_failures:
            print(f"  - {name}")
            print(f"    {msg}")

    if qpdf_failures:
        print()
        print(f"qpdf failures ({len(qpdf_failures)}):")
        for name, msg in qpdf_failures:
            print(f"  - {name}")
            if msg:
                for line in msg.splitlines()[:3]:
                    print(f"    {line}")

    # Cleanup
    if tmp_created and not args.keep_output:
        shutil.rmtree(output_dir, ignore_errors=True)

    return 1 if (failed > 0 or missing > 0) else 0


if __name__ == "__main__":
    sys.exit(main())
