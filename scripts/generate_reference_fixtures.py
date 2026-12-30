#!/usr/bin/env python3
"""Generate the PDF fixture of the indirect reference loop test.

An indirect object can hold a reference to another object, for example
"4 0 obj 5 0 R endobj". The fixture closes such references into a loop, so
following them never reaches a value. The library refuses it, so it is an
expected failure and lives in fixtures/ rather than in the testdata corpus,
whose run reads every page.

- reference-loop.pdf: the catalog's /Pages is 4 0 R. Object 4 holds 5 0 R,
  and object 5 holds 4 0 R. Once the references were cached, the check of a
  cached reference followed the loop again on every step, and exhausted the
  stack. A save caches them before it walks the objects.

See also: https://github.com/vanillapdf/vanillapdf/issues/830

Usage:
    python scripts/generate_reference_fixtures.py [output directory]

The output directory defaults to fixtures/.
"""

import os
import sys

FIXTURES = {
    "reference-loop.pdf": [
        b"<< /Type /Catalog /Pages 4 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] >>",
        b"5 0 R",
        b"4 0 R",
    ],
}


def document(objects):
    data = b"%PDF-1.4\n"
    offsets = []
    for index, body in enumerate(objects):
        offsets.append(len(data))
        data += b"%d 0 obj\n" % (index + 1) + body + b"\nendobj\n"

    xref_offset = len(data)
    size = len(objects) + 1
    data += b"xref\n0 %d\n" % size
    data += b"0000000000 65535 f \n"
    for offset in offsets:
        data += b"%010d 00000 n \n" % offset

    data += b"trailer\n<< /Size %d /Root 1 0 R >>\n" % size
    data += b"startxref\n%d\n%%%%EOF\n" % xref_offset
    return data


def main():
    default_directory = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fixtures")
    output_directory = sys.argv[1] if len(sys.argv) > 1 else default_directory

    for name, objects in FIXTURES.items():
        path = os.path.join(output_directory, name)
        with open(path, "wb") as output:
            output.write(document(objects))
        print("Wrote {}".format(path))


if __name__ == "__main__":
    main()
