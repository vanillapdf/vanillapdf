#!/usr/bin/env python3
"""Generate the expected failure fixtures of the nesting depth tests.

Parser: object 4 holds arrays and dictionaries nested in turn,
[ << /K [ << /K ... 0 ... >> ] >> ], and the catalog refers to it as /Deep.
The object is separate from the catalog, so the file opens and the nesting is
read only when the object is.

- fixtures/nesting-too-deep.pdf: 10,000 levels. A parser without a limit
  exhausts the stack on it; vanillapdf stops with a parse error when it reads
  object 4. The limit is specific to vanillapdf, so the file stays here and not
  in the testdata corpus. The file at the limit (256 levels, read and saved) is
  corpus/custom/nesting_at_limit.pdf in vanillapdf-testdata.

See also: https://github.com/vanillapdf/vanillapdf/issues/801

Field tree: the form has a single chain of fields, each an indirect object and
the only /Kids entry of the one above it, with the /Parent entry back. The
deepest field is a text field.

- fixtures/field-tree-too-deep.pdf: 2,500 levels. Every object is shallow, so
  the parser limit does not apply; a field tree walk without a limit exhausts
  the 1 MB stack of a Windows thread on it. vanillapdf stops with a parse error
  when the fields are read.

See also: https://github.com/vanillapdf/vanillapdf/issues/812

Usage:
    python scripts/generate_nesting_fixtures.py [output directory]

The output directory defaults to fixtures/.
"""

import os
import sys

NESTING_FIXTURES = [
    ("nesting-too-deep.pdf", 10000),
]

FIELD_TREE_FIXTURES = [
    ("field-tree-too-deep.pdf", 2500),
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


def nesting_document(depth):
    objects = [
        b"<< /Type /Catalog /Pages 2 0 R /Deep 4 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] >>",
        nested_value(depth),
    ]

    return serialize(objects)


def field_tree_document(depth):
    """A form whose fields are objects 5 to 4 + *depth*, each the kid of the one before."""
    objects = [
        b"<< /Type /Catalog /Pages 2 0 R /AcroForm 4 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] >>",
        b"<< /Fields [5 0 R] >>",
    ]

    first = len(objects) + 1
    last = first + depth - 1
    for number in range(first, last + 1):
        entries = b"/T (f)"
        if number != first:
            entries += b" /Parent %d 0 R" % (number - 1)
        if number != last:
            entries += b" /Kids [%d 0 R]" % (number + 1)
        else:
            entries += b" /FT /Tx"
        objects.append(b"<< " + entries + b" >>")

    return serialize(objects)


def serialize(objects):
    """A PDF file of *objects*, numbered from 1, with a cross-reference table."""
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

    fixtures = [(name, depth, nesting_document) for name, depth in NESTING_FIXTURES]
    fixtures += [(name, depth, field_tree_document) for name, depth in FIELD_TREE_FIXTURES]

    for name, depth, generate in fixtures:
        path = os.path.join(output_directory, name)
        with open(path, "wb") as output:
            output.write(generate(depth))
        print("Wrote {} ({} levels)".format(path, depth))


if __name__ == "__main__":
    main()
