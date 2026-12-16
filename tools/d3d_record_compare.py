#!/usr/bin/env python3
"""Compare a --d3d-record with d3d_draw's drawing of it (item 8c).

    python3 tools/d3d_record_compare.py frame1706.d3dframes draw1706/

For each batch, the picture d3d_draw wrote (batch-N.raw, the target's
format, tightly packed) is set against the runtime's own picture just
after that batch ran, which the record carries. Pixels a batch did not
draw that the reference changed since the last batch are the CPU's 2D
(cockpit, text: docs/direct3d.md), counted and set aside; a batch is
judged on the pixels it drew. The bar (chosen with
Andrei, 16 December 2026): at least 99.9% of pixels bit-exact in the
target format; every other pixel within one least-significant step a
channel, and on a triangle edge (within a pixel) or in textured area
(done by hand, bilinear admits a step); nothing beyond that. A batch
that draws no textured triangle must add no differing pixel at all.

Triangle edges and textured area are found by replaying the execute
buffers here (copies, states, the runtime's culling), so a difference
is judged by where it falls, not only by how big it is. Exit status 0
when every batch passes. Records hold the game's own pictures and
textures: keep them out of the repository (AGENTS.md).
"""
import argparse
import os
import struct
import sys

TLV_MAX = 65536


class Record:
    def __init__(self, path):
        self.blob = open(blob_path(path), 'rb').read()
        self.batches = []        # per batch: masks and counts, by replay below
        self.rs = [0] * 256
        self.bound = -1          # stage 0's texture ordinal
        self.hmap = {}
        self.tlv = bytearray(TLV_MAX * 32)
        self.ntlv = 0
        self.target = None       # (w, h, bpp, pitch, masks)
        self.viewport = None     # (x, y, w, h)
        self.frame = None
        self._read(path)

    def blob_bytes(self, off, len_):
        if off + len_ > len(self.blob):
            sys.exit('a blob offset runs past the blob (truncated record?)')
        return self.blob[off:off + len_]

    def _read(self, path):
        with open(path) as f:
            lines = f.readlines()
        for line in lines:
            line = line.strip()
            if not line:
                continue
            if line.startswith('# target '):
                p = line.split()
                self.target = (int(p[2]), int(p[3]), int(p[4]), int(p[5]),
                               tuple(int(x, 0) for x in p[6:10]))
            elif line.startswith('# viewport '):
                p = line.split()
                self.viewport = tuple(int(x) for x in p[2:6])
            elif line.startswith('V '):
                p = line.split()
                self.ntlv = int(p[1])
                data = self.blob_bytes(int(p[2]), int(p[3]))
                self.tlv[:len(data)] = data
            elif line.startswith('H '):
                p = line.split()
                self.hmap[int(p[1], 0)] = int(p[2])
            elif line.startswith('R '):
                p = line.split()
                s, v = int(p[1]), int(p[2], 0)
                if s == 1:
                    self.bound = v
                else:
                    self.rs[s] = v
            elif line.startswith('X '):
                p = line.split()
                if int(p[1]) == 0:
                    self.bound = int(p[2])
            elif line.startswith('B '):
                self.batches.append(self._replay(line))

    def _replay(self, line):
        """One execute buffer: its triangles' area, and what they were drawn with."""
        p = line.split()
        (frame, batch, size, voff, vcount, ioff, ilen) = (int(x) for x in p[1:8])
        off, length = int(p[10]), int(p[11])
        buf = self.blob_bytes(off, length)
        self.frame = frame
        if voff > size or voff + vcount * 32 > size:
            vcount = 0
        if ioff > size or ioff + ilen > size:
            ilen = 0
        ins = memoryview(buf)[ioff:ioff + ilen]
        covered = bytearray(self.target[0] * self.target[1])
        textured = bytearray(len(covered))
        edges = bytearray(len(covered))
        drew_textured = [False]
        i = 0
        while i + 4 <= len(ins):
            op, sz = ins[i], ins[i + 1]
            cnt = ins[i + 2] | ins[i + 3] << 8
            q = i + 4
            i = q + sz * cnt
            if i > len(ins) or op == 11:
                break
            if op == 9:                                    # PROCESSVERTICES
                for k in range(cnt):
                    e = q + k * sz
                    start, dest = struct.unpack_from('<HH', ins, e + 4)
                    n = struct.unpack_from('<I', ins, e + 8)[0]
                    if start + n > vcount or dest + n > TLV_MAX:
                        continue
                    self.tlv[dest * 32:(dest + n) * 32] = \
                        buf[voff + start * 32:voff + (start + n) * 32]
                    self.ntlv = max(self.ntlv, dest + n)
            elif op == 8:                                  # STATERENDER
                for k in range(cnt):
                    s, v = struct.unpack_from('<II', ins, q + k * sz)
                    if s == 1:
                        self.bound = self.hmap.get(v, -1)
                    elif s < 256:
                        self.rs[s] = v
            elif op == 3:                                  # TRIANGLE
                for k in range(cnt):
                    ia, ib, ic = struct.unpack_from('<HHH', ins, q + k * sz)
                    if ia >= self.ntlv or ib >= self.ntlv or ic >= self.ntlv:
                        continue
                    self._triangle(ia, ib, ic, covered, textured, edges, drew_textured)
        return {
            'batch': batch, 'refoff': int(p[14]), 'reflen': int(p[15]),
            'baseoff': int(p[16]) if len(p) > 18 else None,
            'baselen': int(p[17]) if len(p) > 18 else 0,
            'covered': covered, 'textured': textured, 'edges': edges,
            'drew_textured': drew_textured[0],
        }

    def _vert_xy(self, idx):
        return struct.unpack_from('<ff', self.tlv, idx * 32)

    def _triangle(self, ia, ib, ic, covered, textured, edges, drew_textured):
        w, h = self.target[0], self.target[1]
        ax, ay = self._vert_xy(ia)
        bx, by = self._vert_xy(ib)
        cx, cy = self._vert_xy(ic)
        area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
        if area == 0 or area != area or area in (float('inf'), float('-inf')):
            return
        if self.rs[22] == 2 and area > 0:
            return
        if self.rs[22] == 3 and area < 0:
            return
        if area < 0:
            bx, by, cx, cy = cx, cy, bx, by
            area = -area
        vx, vy, vw, vh = self.viewport or (0, 0, w, h)
        x0 = max(vx, 0, int(min(ax, bx, cx)))
        x1 = min(vx + vw, w, int(max(ax, bx, cx)) + 1)
        y0 = max(vy, 0, int(min(ay, by, cy)))
        y1 = min(vy + vh, h, int(max(ay, by, cy)) + 1)
        if self.bound >= 0:
            drew_textured[0] = True
        # edge lengths, for a distance of about a pixel from an edge
        import math
        elen = [math.hypot(cx - bx, cy - by), math.hypot(ax - cx, ay - cy),
                math.hypot(bx - ax, by - ay)]
        for y in range(y0, y1):
            py = y + 0.5
            row = y * w
            for x in range(x0, x1):
                px = x + 0.5
                w0 = (cx - bx) * (py - by) - (cy - by) * (px - bx)
                w1 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx)
                w2 = (bx - ax) * (py - ay) - (by - ay) * (px - ax)
                if w0 < 0 or w1 < 0 or w2 < 0:
                    continue
                j = row + x
                covered[j] = 1
                if self.bound >= 0:
                    textured[j] = 1
                dist = min(w0 / elen[0] if elen[0] else 9e9,
                           w1 / elen[1] if elen[1] else 9e9,
                           w2 / elen[2] if elen[2] else 9e9)
                if dist <= 1.5:
                    edges[j] = 1


def blob_path(manifest):
    if manifest.endswith('.d3dframes'):
        return manifest[:-len('.d3dframes')] + '.d3dblob'
    return manifest + '.d3dblob'


def channels(v, masks):
    out = []
    for m in masks:
        if not m:
            out.append(0)
            continue
        shift = (m & -m).bit_length() - 1
        out.append((v & m) >> shift)
    return out


def near_edges(edges, j, w, h):
    """A pixel on an edge, or within a pixel of one."""
    if edges[j]:
        return True
    x, y = j % w, j // w
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            xx, yy = x + dx, y + dy
            if 0 <= xx < w and 0 <= yy < h and edges[yy * w + xx]:
                return True
    return False


def de_pitch(rec, off, length, w, h, pitch):
    rows = rec.blob_bytes(off, length)
    ref = bytearray()
    for y in range(h):
        ref += rows[y * pitch:y * pitch + w * 2]
    return struct.unpack('<%dH' % (w * h), bytes(ref))


def compare(record_path, drawdir, out):
    rec = Record(record_path)
    w, h, bpp, pitch, masks = rec.target
    if bpp != 16:
        sys.exit('only 16-bit targets are compared (this record is %d bpp)' % bpp)
    n = w * h
    # Between batches the CPU draws its 2D (cockpit, text) into the same
    # buffer (docs/direct3d.md): a pixel the reference changed where this
    # batch drew nothing is that 2D, not the drawer's to answer for, and
    # it is counted and set aside. What is judged is what the batch drew:
    # its own pixels, and that nothing outside them moved in the drawing.
    prev_ref = None
    verdict = 0
    for b in rec.batches:
        a = de_pitch(rec, b['refoff'], b['reflen'], w, h, pitch)
        if prev_ref is None:
            # the picture before the first batch is the record's initial
            init = [ln for ln in open(record_path) if ln.startswith('# initial ')][0].split()
            prev_ref = de_pitch(rec, int(init[2]), int(init[3]), w, h, pitch)
        # the picture as this batch found it (older records: the last ref)
        base = de_pitch(rec, b['baseoff'], b['baselen'], w, h, pitch) \
            if b['baselen'] else prev_ref
        drawn_path = os.path.join(drawdir, 'batch-%d.raw' % b['batch'])
        try:
            got_bytes = open(drawn_path, 'rb').read()
        except OSError:
            sys.exit('no drawn batch at %s (d3d_draw first?)' % drawn_path)
        if len(got_bytes) != w * h * 2:
            sys.exit('%s: %d bytes, the target tight is %d' % (drawn_path, len(got_bytes), w * h * 2))
        c = struct.unpack('<%dH' % n, got_bytes)
        exact = near = edge_far = worse = stray = 0
        covered_n = cpu = 0
        first = None
        for j in range(n):
            if not b['covered'][j]:
                if base[j] != prev_ref[j]:
                    cpu += 1                     # the CPU's 2D since the last batch, set aside
                if c[j] != base[j]:
                    stray += 1                   # changed outside the batch's own triangles
                continue
            covered_n += 1
            if a[j] == c[j]:
                exact += 1
                continue
            ca, cc = channels(a[j], masks), channels(c[j], masks)
            step = max(abs(x - y) for x, y in zip(ca, cc))
            if step <= 1 and (near_edges(b['edges'], j, w, h) or b['textured'][j]):
                near += 1
            elif near_edges(b['edges'], j, w, h):
                edge_far += 1                    # on an edge, but more than a step
                if first is None:
                    first = (j, a[j], c[j], 'edge')
            else:
                worse += 1
                if first is None or first[3] == 'edge':
                    first = (j, a[j], c[j], 'plain')
        passed = covered_n and exact * 1000 >= covered_n * 999 and not worse \
            and not edge_far and not stray
        if not b['drew_textured'] and covered_n and exact != covered_n:
            passed = False
        if not passed:
            verdict = 1
        out.write('batch %d: %s, %.4f%% of %d drawn pixels exact, %d within a step on edges/textures, '
                  '%d further on edges, %d worse, %d stray, %d of the CPU\'s set aside\n'
                  % (b['batch'], 'passes' if passed else 'FAILS',
                     exact * 100.0 / covered_n if covered_n else 100.0, covered_n,
                     near, edge_far, worse, stray, cpu))
        if not b['drew_textured'] and covered_n and exact != covered_n:
            out.write('  an untextured batch must match exactly; %d of its pixels differ\n'
                      % (covered_n - exact))
        if first is not None:
            j, va, vc, where = first
            out.write('  first (%s) at (%d, %d): the runtime %#06x, drawn %#06x\n'
                      % (where, j % w, j // w, va, vc))
        prev_ref = a
    out.write('frame %s: %s (%d batches)\n'
              % (rec.frame, 'the drawing matches' if not verdict else 'the drawing differs',
                 len(rec.batches)))
    return verdict


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('record', help='a .d3dframes from --d3d-record')
    ap.add_argument('drawdir', help="d3d_draw's output folder for the record")
    args = ap.parse_args()
    sys.exit(compare(args.record, args.drawdir, sys.stdout))


if __name__ == '__main__':
    try:
        main()
    except BrokenPipeError:
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        sys.exit(1)

