#!/usr/bin/env python3
"""Write the clust test inputs for 12 points in three groups on a plane:
<matrix>: the binary packed similarity matrix clust reads (int size, then the
  upper triangle without the diagonal, row by row: for i, for j > i, d(i,j));
<scores>: the score file, columns <index> <score> <unused> <rmsd>."""
import math, struct, sys

pts = [(0, 0), (0.2, 0.1), (0.1, 0.3), (0.3, 0.2),
       (5, 5), (5.2, 4.9), (4.8, 5.1), (5.1, 5.3),
       (10, 0), (10.3, 0.2), (9.9, -0.2), (10.1, 0.1)]
n = len(pts)
with open(sys.argv[1], "wb") as f:
    f.write(struct.pack("i", n))
    for i in range(n):
        for j in range(i + 1, n):
            f.write(struct.pack("f", math.dist(pts[i], pts[j])))
with open(sys.argv[2], "w") as f:
    for i, p in enumerate(pts):
        f.write(f"{i} {-(i % 5) - 0.5 * i:.3f} 0 {math.dist(pts[0], p):.3f}\n")
