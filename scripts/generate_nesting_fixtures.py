#!/usr/bin/env python3
"""Generate the expected failure fixture of the parser nesting depth tests.

Object 4 holds arrays and dictionaries nested in turn,
[ << /K [ << /K ... 0 ... >> ] >> ], and the catalog refers to it as /Deep.
The object is separate from the catalog, so the file opens and the nesting is
read only when the object is.

- fixtures/nesting-too-deep.pdf: 10,000 levels. A parser without a limit
  exhausts the stack on it; vanillapdf stops with a parse error when it reads
  object 4. The limit is specific to vanillapdf, so the file stays here and not
  in the testdata corpus. The file at the limit (256 levels, read and saved) is
  corpus/custom/nesting_at_limit.pdf in vanillapdf-testdata.

See also: https://github.com/vanillapdf/vanillapdf/issues/801

Usage:
    python scripts/generate_nesting_fixtures.py [output directory]

The output directory defaults to fixtures/.
"""

import os
import sys

FIXTURES = [
    ("nesting-too-deep.pdf", 10000),
]


def nested_value(depth):
    """Arrays and dictionaries nested *depth* levels deep, the outermost an array."""
    opening = b""
    closing = b""
    for level in range(depth):
        if level % 2 == 0:
            opening += b"["
            closing = b"]" + closing
        else:
            opening += b"<< /K "
            closing = b" >>" + closing

    # The innermost level holds a value, so its dictionary has no key without a value
    return opening + b"0" + closing


def document(depth):
    objects = [
        b"<< /Type /Catalog /Pages 2 0 R /Deep 4 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] >>",
        nested_value(depth),
    ]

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

    for name, depth in FIXTURES:
        path = os.path.join(output_directory, name)
        with open(path, "wb") as output:
            output.write(document(depth))
        print("Wrote {} ({} levels)".format(path, depth))


if __name__ == "__main__":
    main()
