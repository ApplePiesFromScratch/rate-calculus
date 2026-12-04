# make_wiring.py  docs/wiring.svg: the shield's header on the left, the S3 board's left header on the right, one line per wire.
# Drawn from the same table the sketch uses (PIN_* in y_screen.h), so the picture and the code cannot drift apart.
import re
src = open("../yado/y_screen.h").read()
pin = {k: int(v) for k, v in re.findall(r"#define PIN_(\w+)\s+(\d+)", src)}
d0 = pin["D0"]
wires = [("LCD_D%d" % i, str(d0 + i), "data bit %d" % i) for i in range(8)] + [
    ("LCD_RD", str(pin["RD"]), "read strobe (screen ID)"), ("LCD_WR", str(pin["WR"]), "write strobe · touch"),
    ("LCD_RS", str(pin["RS"]), "command / data · touch"), ("LCD_CS", str(pin["CS"]), "chip select · touch?"),
    ("LCD_RST", str(pin["RST"]), "reset"), ("5V", "5Vin", "power"), ("GND", "GND", "return")]
s3 = ["3V3", "3V3", "RST", "4", "5", "6", "7", "15", "16", "17", "18", "8", "3", "46", "9", "10", "11", "12", "13", "14", "5Vin", "GND"]
s3r = ["GND", "43 TX", "44 RX", "1", "2", "42", "41", "40", "39", "38", "37 PSRAM", "36 PSRAM", "35 PSRAM", "0 BOOT", "45", "48 LED", "47", "21", "20 USB", "19 USB", "GND", "GND"]
shield = ["LCD_RST", "LCD_CS", "LCD_RS", "LCD_WR", "LCD_RD", None, "LCD_D0", "LCD_D1", "LCD_D2", "LCD_D3", "LCD_D4", "LCD_D5", "LCD_D6", "LCD_D7", None, "5V", "GND", "3V3", None, "SD_SS", "SD_DI", "SD_DO", "SD_SCK"]
later = {"SD_SS": "1", "SD_DI": "2", "SD_DO": "42", "SD_SCK": "41"}
colour = {"LCD_D": "#3b82c4", "LCD_RD": "#8a5cc2", "LCD_WR": "#c25c8a", "LCD_RS": "#c27a2c", "LCD_CS": "#2c9c7a", "LCD_RST": "#6b7280", "5V": "#d13b3b", "GND": "#1f2328"}
def col(n): return next(colour[k] for k in sorted(colour, key=len, reverse=True) if n.startswith(k))   # longest label first: LCD_RST is not LCD_RS
W, H, ROW = 980, 820, 26
L0, R0, TOP = 70, 640, 120
out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" font-family="ui-monospace, Menlo, Consolas, monospace" font-size="13">' % (W, H),
       '<rect width="100%" height="100%" fill="#fbfaf7"/>',
       '<text x="30" y="40" font-size="20" font-weight="700" fill="#1f2328">YADO wiring: 2.8" 8-bit shield (XC4630 type) to ESP32-S3 N16R8</text>',
       '<text x="30" y="64" fill="#57606a">USB unplugged while wiring. 15 wires. Touch shares four of them: no extra wires. 3V3 and the SD pins stay unconnected for now.</text>']
# shield
sy = {}; out.append('<rect x="%d" y="%d" width="230" height="%d" rx="10" fill="#e8eef6" stroke="#9aa7b8"/>' % (L0 - 40, TOP - 40, len(shield) * ROW + 60))
out.append('<text x="%d" y="%d" font-weight="700" fill="#1f2328">screen shield (its labels)</text>' % (L0 - 30, TOP - 16))
for i, n in enumerate(shield):
    y = TOP + i * ROW + 10
    if n is None: continue
    sy[n] = y; used = any(w[0] == n for w in wires)
    out.append('<circle cx="%d" cy="%d" r="6" fill="%s" stroke="#1f2328"/>' % (L0 + 170, y, "#ffffff" if not used else col(n)))
    out.append('<text x="%d" y="%d" fill="%s">%s</text>' % (L0, y + 4, "#1f2328" if used else "#9aa1aa", n + ("  (later)" if n in later else "  (leave)" if n == "3V3" else "")))
# S3
ry = {}; out.append('<rect x="%d" y="%d" width="300" height="%d" rx="10" fill="#efeae0" stroke="#b3a68c"/>' % (R0 - 30, TOP - 40, len(s3) * ROW + 60))
out.append('<text x="%d" y="%d" font-weight="700" fill="#1f2328">ESP32-S3 board, left header</text>' % (R0 - 20, TOP - 16))
out.append('<text x="%d" y="%d" fill="#57606a" font-size="11">USB sockets at this end</text>' % (R0 + 20, TOP + len(s3) * ROW + 28))
used_s3 = {w[1] for w in wires}
for i, n in enumerate(s3):
    y = TOP + i * ROW + 10; ry.setdefault(n, []).append(y)
    u = n in used_s3; out.append('<circle cx="%d" cy="%d" r="6" fill="%s" stroke="#1f2328"/>' % (R0, y, "#ffffff" if not u else "#1f2328"))
    out.append('<text x="%d" y="%d" fill="%s" font-weight="%s">%s</text>' % (R0 + 16, y + 4, "#1f2328" if u else "#9aa1aa", 700 if u else 400, n))
for i, n in enumerate(s3r):
    y = TOP + i * ROW + 10; out.append('<text x="%d" y="%d" fill="#9aa1aa" font-size="11">%s</text>' % (R0 + 150, y + 4, n))
out.append('<text x="%d" y="%d" fill="#9aa1aa" font-size="11">right header: none used now</text>' % (R0 + 20, TOP + len(s3) * ROW + 12))
# wires
for name, to, what in wires:
    y1 = sy[name]; y2 = ry[to][-1] if to != "GND" else ry[to][0]
    x1, x2 = L0 + 176, R0 - 6; mx = (x1 + x2) / 2
    out.append('<path d="M%d %d C %d %d, %d %d, %d %d" fill="none" stroke="%s" stroke-width="2.5"/>' % (x1, y1, mx, y1, mx, y2, x2, y2, col(name)))
out.append('<text x="30" y="%d" fill="#57606a">Avoid on an N16R8: GPIO 35, 36, 37 (the PSRAM), 26 to 32 (the flash), 19 and 20 (USB). GPIO 0 is BOOT, 48 the light.</text>' % (H - 34))
out.append('<text x="30" y="%d" fill="#57606a">Later, for the shield\'s SD card: SD_SS to 1, SD_DI to 2, SD_DO to 42, SD_SCK to 41 (right header). Not wired in this phase.</text>' % (H - 14))
out.append('</svg>')
open("../docs/wiring.svg", "w").write("\n".join(out))
rows = "\n".join("| %s | **%s** | %s |" % w for w in wires)
open("../docs/wiring_table.md", "w").write("| Screen label | S3 pin label | What the wire carries |\n|---|---|---|\n" + rows + "\n")
print("wiring.svg and wiring_table.md:", len(wires), "wires")
