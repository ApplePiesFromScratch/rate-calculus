# expected.py  the determinants of the five knots, from their Gauss codes alone (no polygon), in the order the chip loads them
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gauss_embed as G
print(" ".join(f"{name}:{G.knot_det(*G.parse(code))}" for name, code in G.KNOTS.items()))
