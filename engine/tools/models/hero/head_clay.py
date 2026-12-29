"""A head with its hair for clay.py: python head_clay.py OUT.npz taper"""
import sys


import head
import looks
from faces import FACES
from sculpt import worked

out, who = sys.argv[1:3]
face = head.Head(**FACES[who])
pieces = face.pieces(0.010) + ([] if 'bald' in sys.argv else [piece for some in worked(looks.HAIR[who]()) for piece in some])
head.kept(pieces, out)
print(sum(len(p[1]) for p in pieces), 'triangles')
