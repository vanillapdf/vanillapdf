#!/usr/bin/env python3
"""Generate the small PDF fixtures of the incremental update tests.

The library writes a cross-reference table, so it cannot produce these files:

- xref-stream-objstm.pdf: a cross-reference stream, the page tree and the page
  in an object stream
- hybrid-xref.pdf: a hybrid file (7.5.8.4), a cross-reference table whose
  trailer points with /XRefStm to a cross-reference stream, which places the
  page in an object stream

The streams are not compressed, and the cross-reference streams are
ASCIIHex encoded, so the files stay readable.

Usage:
    python scripts/generate_incremental_save_fixtures.py [output directory]

The output directory defaults to fixtures/.
"""

import os
import sys


def build(parts):
    """Join *parts* into a file and return it with the offset of every part.

    A part is bytes, or a callable that gets the offsets of the parts before it
    and returns bytes: the trailing structures need the offsets of the objects.
    """
    data = b""
    offsets = []
    for part in parts:
        offsets.append(len(data))
        if callable(part):
            part = part(offsets)
        data += part
    return data


def indirect_object(number, body):
    return b"%d 0 obj\n" % number + body + b"\nendobj\n"


def stream_object(number, header, body):
    header_with_length = header + b"/Length %d" % len(body)
    return indirect_object(number, b"<<" + header_with_length + b">>\nstream\n" + body + b"\nendstream")


def object_stream(number, objects):
    """An object stream holding *objects*, a list of (object number, body)."""
    index = b""
    content = b""
    for object_number, body in objects:
        index += b"%d %d " % (object_number, len(content))
        content += body + b" "
    first = len(index)
    header = b"/Type/ObjStm/N %d/First %d" % (len(objects), first)
    return stream_object(number, header, index + content)


def xref_stream_rows(rows):
    """ASCIIHex body of a cross-reference stream with /W [1 4 2]."""
    lines = [b"%02X%08X%04X" % row for row in rows]
    return b"\n".join(lines) + b">"


def xref_table(offsets_by_number):
    """A cross-reference table of the objects in *offsets_by_number*.

    An object that is not listed is left out of the table, the free entry of
    object 0 starts the table.
    """
    numbers = sorted(offsets_by_number)
    lines = [b"xref"]

    # One subsection for each run of consecutive object numbers
    runs = [[0]]
    for number in numbers:
        if number == runs[-1][-1] + 1:
            runs[-1].append(number)
        else:
            runs.append([number])

    for run in runs:
        lines.append(b"%d %d" % (run[0], len(run)))
        for number in run:
            if number == 0:
                lines.append(b"0000000000 65535 f ")
            else:
                lines.append(b"%010d 00000 n " % offsets_by_number[number])
    return b"\n".join(lines) + b"\n"


def generate_xref_stream_objstm():
    # Objects: 1 catalog, 2 page tree and 3 page in object stream 4, 5 cross-reference stream
    catalog = indirect_object(1, b"<</Type/Catalog/Pages 2 0 R>>")
    stream = object_stream(4, [
        (2, b"<</Type/Pages/Kids[3 0 R]/Count 1>>"),
        (3, b"<</Type/Page/Parent 2 0 R/MediaBox[0 0 612 792]/Resources<<>>>>"),
    ])

    def xref(offsets):
        rows = [
            (0, 0, 0xFFFF),
            (1, offsets[1], 0),
            (2, 4, 0),
            (2, 4, 1),
            (1, offsets[2], 0),
            (1, offsets[3], 0),
        ]
        header = b"/Type/XRef/Size 6/W[1 4 2]/Root 1 0 R/Filter/ASCIIHexDecode"
        return stream_object(5, header, xref_stream_rows(rows))

    def trailer(offsets):
        return b"startxref\n%d\n%%%%EOF\n" % offsets[3]

    return build([b"%PDF-1.7\n", catalog, stream, xref, trailer])


def generate_hybrid_xref():
    # Objects: 1 catalog, 2 page tree, 3 page in object stream 4, 5 cross-reference stream.
    # The table leaves object 3 out, only the cross-reference stream places it.
    catalog = indirect_object(1, b"<</Type/Catalog/Pages 2 0 R>>")
    pages = indirect_object(2, b"<</Type/Pages/Kids[3 0 R]/Count 1>>")
    stream = object_stream(4, [
        (3, b"<</Type/Page/Parent 2 0 R/MediaBox[0 0 612 792]/Resources<<>>>>"),
    ])

    def xref_stream(offsets):
        rows = [(2, 4, 0)]
        header = b"/Type/XRef/Size 6/Index[3 1]/W[1 4 2]/Filter/ASCIIHexDecode"
        return stream_object(5, header, xref_stream_rows(rows))

    def table(offsets):
        entries = {1: offsets[1], 2: offsets[2], 4: offsets[3], 5: offsets[4]}
        trailer = b"trailer\n<</Size 6/Root 1 0 R/XRefStm %d>>\n" % offsets[4]
        return xref_table(entries) + trailer

    def startxref(offsets):
        return b"startxref\n%d\n%%%%EOF\n" % offsets[5]

    return build([b"%PDF-1.7\n", catalog, pages, stream, xref_stream, table, startxref])


def main():
    script_directory = os.path.dirname(os.path.abspath(__file__))
    default_directory = os.path.join(script_directory, "..", "fixtures")
    output_directory = sys.argv[1] if len(sys.argv) > 1 else default_directory

    fixtures = {
        "xref-stream-objstm.pdf": generate_xref_stream_objstm(),
        "hybrid-xref.pdf": generate_hybrid_xref(),
    }

    for name, data in fixtures.items():
        path = os.path.join(output_directory, name)
        with open(path, "wb") as output:
            output.write(data)
        print(f"{path}: {len(data)} bytes")


if __name__ == "__main__":
    main()
