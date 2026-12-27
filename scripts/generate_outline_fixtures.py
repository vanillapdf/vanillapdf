#!/usr/bin/env python3
"""Generate the PDF fixture of the outline benchmark.

- outline-named-destinations.pdf: 500 empty pages in a nested page tree (50
  intermediate nodes of 10 pages), and an outline of 500 bookmarks. Bookmark
  n goes to the named destination "section-nnnn", and the /Dests name tree of
  the name dictionary (10 leaves of 50 names, with /Limits) sends that name to
  page n. This is the structure of a large document such as a specification,
  where each bookmark refers to its target by name.

Usage:
    python scripts/generate_outline_fixtures.py [output directory]

The output directory defaults to fixtures/.
"""

import os
import sys

PAGE_COUNT = 500
PAGES_PER_NODE = 10
NAMES_PER_LEAF = 50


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


def destination_name(page_index):
    return b"section-%04d" % (page_index + 1)


def outline_named_destinations():
    node_count = PAGE_COUNT // PAGES_PER_NODE
    leaf_count = PAGE_COUNT // NAMES_PER_LEAF

    # Object numbers, in the order the objects are written
    catalog = 1
    page_root = 2
    first_node = page_root + 1
    first_page = first_node + node_count
    outline_root = first_page + PAGE_COUNT
    first_item = outline_root + 1
    dests_root = first_item + PAGE_COUNT
    first_leaf = dests_root + 1
    object_count = first_leaf + leaf_count

    objects = []

    objects.append(indirect_object(catalog, (
        b"<< /Type /Catalog /Pages %d 0 R /Outlines %d 0 R"
        b" /Names << /Dests %d 0 R >> >>") % (page_root, outline_root, dests_root)))

    node_references = b" ".join(b"%d 0 R" % (first_node + i) for i in range(node_count))
    objects.append(indirect_object(page_root,
        b"<< /Type /Pages /Kids [%s] /Count %d >>" % (node_references, PAGE_COUNT)))

    for node in range(node_count):
        page_references = b" ".join(
            b"%d 0 R" % (first_page + node * PAGES_PER_NODE + i) for i in range(PAGES_PER_NODE))
        objects.append(indirect_object(first_node + node,
            b"<< /Type /Pages /Parent %d 0 R /Kids [%s] /Count %d >>"
            % (page_root, page_references, PAGES_PER_NODE)))

    for page in range(PAGE_COUNT):
        parent = first_node + page // PAGES_PER_NODE
        objects.append(indirect_object(first_page + page,
            b"<< /Type /Page /Parent %d 0 R /MediaBox [0 0 612 792] >>" % parent))

    objects.append(indirect_object(outline_root,
        b"<< /Type /Outlines /First %d 0 R /Last %d 0 R /Count %d >>"
        % (first_item, first_item + PAGE_COUNT - 1, PAGE_COUNT)))

    for item in range(PAGE_COUNT):
        links = b""
        if item > 0:
            links += b" /Prev %d 0 R" % (first_item + item - 1)
        if item + 1 < PAGE_COUNT:
            links += b" /Next %d 0 R" % (first_item + item + 1)
        objects.append(indirect_object(first_item + item,
            b"<< /Title (Section %d) /Parent %d 0 R%s /Dest (%s) >>"
            % (item + 1, outline_root, links, destination_name(item))))

    leaf_references = b" ".join(b"%d 0 R" % (first_leaf + i) for i in range(leaf_count))
    objects.append(indirect_object(dests_root, b"<< /Kids [%s] >>" % leaf_references))

    for leaf in range(leaf_count):
        first_name = leaf * NAMES_PER_LEAF
        last_name = first_name + NAMES_PER_LEAF - 1
        values = b" ".join(
            b"(%s) [%d 0 R /Fit]" % (destination_name(i), first_page + i)
            for i in range(first_name, last_name + 1))
        objects.append(indirect_object(first_leaf + leaf,
            b"<< /Limits [(%s) (%s)] /Names [%s] >>"
            % (destination_name(first_name), destination_name(last_name), values)))

    def xref(offsets):
        # offsets[0] is the header, offsets[1:-1] the objects in number order
        # and offsets[-1] the cross-reference table itself
        table = b"xref\n0 %d\n0000000000 65535 f \n" % object_count
        for offset in offsets[1:-1]:
            table += b"%010d 00000 n \n" % offset
        return table + (b"trailer\n<< /Size %d /Root %d 0 R >>\nstartxref\n%d\n%%%%EOF\n"
                        % (object_count, catalog, offsets[-1]))

    parts = [b"%PDF-1.7\n%\xe2\xe3\xcf\xd3\n"] + objects + [xref]
    return build(parts)


def main():
    output_directory = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), os.pardir, "fixtures")

    path = os.path.join(output_directory, "outline-named-destinations.pdf")
    with open(path, "wb") as output:
        output.write(outline_named_destinations())
    print(path)


if __name__ == "__main__":
    main()
