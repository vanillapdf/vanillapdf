#!/usr/bin/env python3
"""Generate the PDF fixtures of the page tree cycle tests.

A page tree shall be a tree (ISO 32000-1, 7.7.3.2). Both fixtures break that
rule in a Pages node, which a walk of the tree reaches more than once. The
library refuses both, so they are expected failures and live in fixtures/
rather than in the testdata corpus, whose run reads every page.

- page-tree-cycle.pdf: two pages. The second page is in the Pages node 4,
  whose /Kids also lists node 4 itself. A walk without a cycle check never
  ends, or exhausts the stack.
- page-tree-shared-node.pdf: the root lists the Pages node 3 twice, so node 3
  has two parents. A walk reaches its page two times.

See also: https://github.com/vanillapdf/vanillapdf/issues/802

Usage:
    python scripts/generate_page_tree_fixtures.py [output directory]

The output directory defaults to fixtures/.
"""

import os
import sys

FIXTURES = {
    "page-tree-cycle.pdf": [
        b"<< /Type /Catalog /Pages 2 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
        b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] >>",
        b"<< /Type /Pages /Parent 2 0 R /Kids [4 0 R 5 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 4 0 R /MediaBox [0 0 200 200] >>",
    ],
    "page-tree-shared-node.pdf": [
        b"<< /Type /Catalog /Pages 2 0 R >>",
        b"<< /Type /Pages /Kids [3 0 R 3 0 R] /Count 2 >>",
        b"<< /Type /Pages /Parent 2 0 R /Kids [4 0 R] /Count 1 >>",
        b"<< /Type /Page /Parent 3 0 R /MediaBox [0 0 200 200] >>",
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
