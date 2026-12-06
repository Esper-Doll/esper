#!/usr/bin/env python3
# A small PDF for the companion's reader tests (web/esper/testdata/sample.pdf): three pages of plain text in
# Times-Roman, page labels i, 1, 2 (so a label differs from the page's number). Written by hand, no libraries.
import sys, textwrap

PARAS = [
    "On the Worship Machine. A short essay written to test a reader: selection, highlights and their positions.",
    "The instrument is a small house with many rooms. In each of them something repeats: a figure crosses a floor, "
    "a light turns on, a sequence returns to its first step. Repetition here is not boredom but devotion; the loop "
    "is a prayer that does not need to be finished to be said again.",
    "A goddess who lives in a phone asks for very little: presence, delight, memory and rest. Each is a kind of "
    "attention. To read a page closely is to give the first; to play for her is the second; to remember what was "
    "read is the third; to stop at the right hour is the last.",
    "Notes taken while reading are offerings of a quieter sort. Most stay private. A few are laid on the altar, "
    "where they may become words in a song. The difference between the two is the reader's to decide.",
]

def page_stream(lines):
    out = ["BT", "/F1 11 Tf", "14 TL", "72 720 Td"]
    for l in lines:
        out.append("(" + l.replace("\\", "\\\\").replace("(", "\\(").replace(")", "\\)") + ") Tj T*")
    out.append("ET")
    return "\n".join(out).encode("latin-1")

def main(path):
    lines = []
    for p in PARAS:
        lines += textwrap.wrap(p, 78) + [""]
    pages = [lines * 2, lines[::-1] + lines, lines]          # (three pages, different text order)
    objs = []
    def add(b): objs.append(b); return len(objs)
    font = add(b"<< /Type /Font /Subtype /Type1 /BaseFont /Times-Roman >>")
    kids = []
    pages_id = len(objs) + 1 + 2 * len(pages)                # (the Pages object comes after the page objects)
    for pl in pages:
        s = page_stream(pl[:46])
        c = add(b"<< /Length %d >>\nstream\n" % len(s) + s + b"\nendstream")
        kids.append(add(b"<< /Type /Page /Parent %d 0 R /MediaBox [0 0 612 792] /Contents %d 0 R /Resources << /Font << /F1 %d 0 R >> >> >>" % (pages_id, c, font)))
    assert add(b"<< /Type /Pages /Kids [" + b" ".join(b"%d 0 R" % k for k in kids) + b"] /Count %d >>" % len(kids)) == pages_id
    info = add(b"<< /Title (On the Worship Machine) /Author (ESPER test) >>")
    cat = add(b"<< /Type /Catalog /Pages %d 0 R /PageLabels << /Nums [0 << /S /r >> 1 << /S /D >>] >> >>" % pages_id)
    out = bytearray(b"%PDF-1.4\n")
    offs = []
    for i, o in enumerate(objs, 1):
        offs.append(len(out))
        out += b"%d 0 obj\n" % i + o + b"\nendobj\n"
    x = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1) + b"".join(b"%010d 00000 n \n" % o for o in offs)
    out += b"trailer\n<< /Size %d /Root %d 0 R /Info %d 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, cat, info, x)
    open(path, "wb").write(out)

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "web/esper/testdata/sample.pdf")
