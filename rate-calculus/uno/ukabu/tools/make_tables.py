# make_tables.py  UKABU's tables, made once on the desk. The chip never takes an angle: every dot of the globe knows which
# place on Earth it shows (at spin 0), and the spin is a whole-number count added to that place's longitude.
#   texture: 256 x 128 texels, 2 bits each: 0 ocean, 1 land, 2 land with lights (cities), 3 ice   (NOAA GLOBE land mask),
#            kept as two bit planes (TEXA: bit 0, TEXB: bit 1) so the chip reads a texel with two lookups and a mask, no shifts
#   clouds:  256 x 128 bits (smoothed noise, fixed seed), the same row layout as the texture
#   disc:    every dot inside the globe (radius R), row by row: longitude, latitude, sunlight 0..15, ocean-glint and rim flags
#   ring:    the dots just outside the globe that glow on the day side (the air)
#   moon:    a small lit ball, sunlight per dot
# Floats are used here, on the desk, to make the tables; the chip uses whole numbers only.
import math, random, sys, zlib
from global_land_mask import globe
R = 27; MR = 5
TW, TH = 256, 128
# --- the Earth's texels
tex = [[0] * TW for _ in range(TH)]
for v in range(TH):
    lat = 90 - (v + 0.5) * 180 / TH
    for u in range(TW):
        lon = -180 + (u + 0.5) * 360 / TW
        n = 0
        for a in (-0.3, 0.3):
            for b in (-0.3, 0.3):
                la = max(-89.9, min(89.9, lat + a * 180 / TH)); lo = lon + b * 360 / TW
                lo = (lo + 180) % 360 - 180
                n += 1 if globe.is_land(la, lo) else 0
        land = n >= 2
        if land and (abs(lat) > 62 or (lat > 59 and -75 < lon < -10)): tex[v][u] = 3      # ice: the poles and Greenland
        elif land: tex[v][u] = 1
# cities (approximate places, a few hundred km is a texel): their lights show on the night side
CITIES = [(35.7,139.7),(34.7,135.5),(37.6,127.0),(39.9,116.4),(31.2,121.5),(23.1,113.3),(22.3,114.2),(30.6,114.3),(29.6,106.5),(34.3,108.9),
 (25.0,121.5),(14.6,121.0),(13.8,100.5),(10.8,106.7),(21.0,105.8),(1.35,103.8),(3.1,101.7),(-6.2,106.8),(-7.3,112.7),(28.6,77.2),(19.1,72.9),
 (13.1,80.3),(12.97,77.6),(22.6,88.4),(17.4,78.5),(23.0,72.6),(24.9,67.0),(31.5,74.3),(23.8,90.4),(27.7,85.3),(35.7,51.4),(33.3,44.4),(24.7,46.7),
 (25.2,55.3),(41.0,29.0),(39.9,32.9),(30.0,31.2),(31.2,29.9),(33.9,35.5),(32.1,34.8),(36.8,10.2),(33.6,-7.6),(34.0,-6.8),(36.8,3.1),(6.5,3.4),
 (9.1,7.5),(5.6,-0.2),(14.7,-17.4),(-4.3,15.3),(-1.3,36.8),(9.0,38.7),(15.6,32.5),(-26.2,28.0),(-33.9,18.4),(-29.9,31.0),(-8.8,13.2),(-18.9,47.5),
 (51.5,-0.1),(53.5,-2.2),(55.9,-4.3),(53.3,-6.3),(48.9,2.4),(45.8,4.8),(43.3,5.4),(50.8,4.4),(52.4,4.9),(51.2,6.8),(52.5,13.4),(53.6,10.0),(48.1,11.6),
 (50.1,8.7),(47.4,8.5),(45.5,9.2),(41.9,12.5),(40.9,14.3),(40.4,-3.7),(41.4,2.2),(38.7,-9.1),(37.4,-6.0),(48.2,16.4),(50.1,14.4),(52.2,21.0),(47.5,19.0),
 (44.4,26.1),(42.7,23.3),(37.98,23.7),(59.3,18.1),(59.9,10.8),(55.7,12.6),(60.2,24.9),(59.4,24.7),(56.9,24.1),(54.7,25.3),(53.9,27.6),(50.5,30.5),
 (55.8,37.6),(59.9,30.3),(56.3,44.0),(55.0,82.9),(56.8,60.6),(43.2,76.9),(41.3,69.2),(40.4,49.9),(41.7,44.8),(43.1,131.9),(52.3,104.3),
 (40.7,-74.0),(42.4,-71.1),(39.95,-75.2),(38.9,-77.0),(41.9,-87.6),(42.3,-83.0),(43.7,-79.4),(45.5,-73.6),(39.1,-84.5),(39.7,-105.0),(29.8,-95.4),
 (32.8,-96.8),(29.4,-98.5),(30.3,-97.7),(33.7,-84.4),(25.8,-80.2),(28.5,-81.4),(36.2,-86.8),(35.2,-80.8),(38.6,-90.2),(44.98,-93.3),(33.4,-112.1),
 (36.2,-115.2),(34.05,-118.2),(32.7,-117.2),(37.8,-122.4),(47.6,-122.3),(45.5,-122.7),(49.3,-123.1),(51.0,-114.1),(53.5,-113.5),(19.4,-99.1),
 (20.7,-103.3),(25.7,-100.3),(21.2,-86.8),(14.6,-90.5),(9.0,-79.5),(23.1,-82.4),(18.5,-69.9),(4.7,-74.1),(6.2,-75.6),(10.5,-66.9),(-0.2,-78.5),
 (-12.0,-77.0),(-16.5,-68.1),(-33.4,-70.6),(-34.6,-58.4),(-31.4,-64.2),(-34.9,-56.2),(-25.3,-57.6),(-23.5,-46.6),(-22.9,-43.2),(-19.9,-43.9),(-15.8,-47.9),
 (-12.97,-38.5),(-8.05,-34.9),(-3.7,-38.5),(-1.5,-48.5),(-3.1,-60.0),(-30.0,-51.2),(-25.4,-49.3),(-33.9,151.2),(-37.8,145.0),(-27.5,153.0),(-31.95,115.9),
 (-34.9,138.6),(-35.3,149.1),(-36.85,174.8),(-41.3,174.8),(-43.5,172.6),(-45.9,170.5),(-37.7,176.2),(-40.4,175.6),(-39.5,176.9),(21.3,-157.9),(64.1,-21.9)]
for la, lo in CITIES:
    v = int((90 - la) * TH / 180); u = int((lo + 180) * TW / 360) % TW
    for dv, du in ((0, 0),):
        vv, uu = v + dv, (u + du) % TW
        if 0 <= vv < TH: tex[vv][uu] = 2
# --- clouds: smoothed noise, fixed seed
random.seed(20261130)
CW, CH = 128, 64
g = [[random.random() for _ in range(CW)] for _ in range(CH)]
for _ in range(3):
    h = [[0.0] * CW for _ in range(CH)]
    for y in range(CH):
        for x in range(CW):
            s = 0; n = 0
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    yy = y + dy
                    if 0 <= yy < CH: s += g[yy][(x + dx) % CW]; n += 1
            h[y][x] = s / n
    g = h
vals = sorted(v for row in g for v in row); cut = vals[int(len(vals) * 0.86)]
cloud = [[1 if g[y][x] > cut else 0 for x in range(CW)] for y in range(CH)]
# --- the view: x right, y up, z to the eye. The Earth's axis tipped 23 deg sideways and 20 deg toward the eye.
def rot(v, ax, ang):
    c, s = math.cos(ang), math.sin(ang); x, y, z = v
    if ax == 'x': return (x, y * c - z * s, y * s + z * c)
    if ax == 'z': return (x * c - y * s, x * s + y * c, z)
    if ax == 'y': return (x * c + z * s, y, -x * s + z * c)
def to_earth(p):   # view -> Earth frame (undo: tip toward eye, then sideways)
    p = rot(p, 'x', -math.radians(20)); p = rot(p, 'z', math.radians(23)); return p
sun = (-0.62, 0.36, 0.70); n_ = math.sqrt(sum(c * c for c in sun)); sun = tuple(c / n_ for c in sun)
hv = (sun[0], sun[1], sun[2] + 1); n_ = math.sqrt(sum(c * c for c in hv)); hv = tuple(c / n_ for c in hv)
rows = []; disc = []
for dy in range(-R, R + 1):
    w = int(math.floor(math.sqrt(max(0, R * R + R - dy * dy))))
    rows.append(w)
    for dx in range(-w, w + 1):
        X, Y = dx / R, -dy / R; z2 = 1 - X * X - Y * Y; Z = math.sqrt(max(0.0, z2))
        n = (X, Y, Z); e = to_earth(n)
        lat = math.degrees(math.asin(max(-1, min(1, e[1])))); lon = math.degrees(math.atan2(e[0], e[2]))
        u = int((lon + 180) * TW / 360) % TW; v = min(TH - 1, max(0, int((90 - lat) * TH / 180)))
        d = n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]
        light = 0 if d <= 0 else min(15, 1 + int(d * 15.0))
        glint = 1 if (n[0] * hv[0] + n[1] * hv[1] + n[2] * hv[2]) > 0.9965 else 0
        rim = 1 if (dx * dx + dy * dy) > (R - 2) * (R - 2) else 0
        disc.append((u, v, light | (glint << 4) | (rim << 5)))
ring = []
for dy in range(-R - 3, R + 4):
    for dx in range(-R - 3, R + 4):
        r2 = dx * dx + dy * dy
        if R * R + R < r2 <= (R + 2) * (R + 2) + R + 2:
            X, Y = dx / math.sqrt(r2), -dy / math.sqrt(r2); d = X * sun[0] + Y * sun[1]
            if d > -0.15: ring.append((dx + 64, dy, min(15, max(1, int((d + 0.15) * 12)))))
moon = []
for dy in range(-MR, MR + 1):
    for dx in range(-MR, MR + 1):
        if dx * dx + dy * dy <= MR * MR + MR:
            X, Y = dx / MR, -dy / MR; Z = math.sqrt(max(0, 1 - X * X - Y * Y)); d = X * sun[0] + Y * sun[1] + Z * sun[2]
            moon.append((dx, dy, 0 if d <= 0 else min(15, 1 + int(d * 15))))
# --- write tables.h
def arr(name, typ, data, per=24):
    s = "static const %s %s[%d] PROGMEM = {\n" % (typ, name, len(data))
    for i in range(0, len(data), per): s += "  " + ", ".join(str(x) for x in data[i:i + per]) + ",\n"
    return s + "};\n"
texa = []; texb2 = []
for v in range(TH):
    for u in range(0, TW, 8): texa.append(sum((tex[v][u + k] & 1) << k for k in range(8))); texb2.append(sum(((tex[v][u + k] >> 1) & 1) << k for k in range(8)))
cloudb = []
for v in range(TH):
    for u in range(0, TW, 8): cloudb.append(sum(cloud[v >> 1][(u + k) >> 1] << k for k in range(8)))
discb = []
for u, v, f in disc: discb += [u, v, f]
ringb = []
for x, y, l in ring: ringb += [x, y & 255, l]
moonb = []
for x, y, l in moon: moonb += [x & 255, y & 255, l]
allb = bytes(texa + texb2 + cloudb + discb + ringb + moonb + rows)
crc = zlib.crc32(allb) & 0xFFFFFFFF
out = sys.argv[1]
if len(sys.argv) > 2 and sys.argv[2] == 'plant': texa[1000] ^= 1   # planted fault (bench only): one bit of the land flipped, the CRC left as it was
with open(out, "w") as f:
    f.write("// tables.h  made by tools/make_tables.py (do not edit by hand). R = %d; %d globe dots, %d air dots, %d moon dots.\n" % (R, len(disc), len(ring), len(moon)))
    f.write("#define UR %d\n#define UMR %d\n#define NDISC %d\n#define NRING %d\n#define NMOON %d\n#define TABLES_CRC 0x%08lXUL\n" % (R, MR, len(disc), len(ring), len(moon), crc))
    f.write(arr("TEXA", "uint8_t", texa)); f.write(arr("TEXB", "uint8_t", texb2)); f.write(arr("CLOUD", "uint8_t", cloudb)); f.write(arr("DISC", "uint8_t", discb))
    f.write(arr("RING", "uint8_t", ringb)); f.write(arr("MOON", "uint8_t", moonb)); f.write(arr("ROWW", "uint8_t", rows))
print("disc %d dots, ring %d, moon %d; flash for tables %d bytes; crc %08x" % (len(disc), len(ring), len(moon), len(allb), crc))
land = sum(1 for row in tex for t in row if t); print("land texels %d of %d (%.0f%%)" % (land, TW * TH, 100 * land / (TW * TH)))
