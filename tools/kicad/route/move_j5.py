# MashTouch backpack, change of 2026-11-28 (applied to the routed board, DRC clean):
# - the notch top moves to y 118 and a cutout x 178-190, y 140-148.5 opens the panel's
#   U.FL antenna socket; J5 (level) and D17 move to the top-right corner, LEVEL_IN runs
#   down beside the notch to R29/R30 (which stay), LEVEL goes down on the back
# - UART nets follow the panel: J8.25 = ESP TX (GPIO43), J8.27 = ESP RX (GPIO44)
# Safe to run again on its own output. usage: move_j5.py board  (KiCad's python)
import pcbnew, sys, math
b = pcbnew.LoadBoard(sys.argv[1])
mm = pcbnew.FromMM; tomm = pcbnew.ToMM
F, B = pcbnew.F_Cu, pcbnew.B_Cu
def P(x, y): return pcbnew.VECTOR2I(mm(x), mm(y))
def net(n):
    ni = b.FindNet(n); assert ni, n; return ni

# ---------- UART: J8.25 is ESP TX (GPIO43), J8.27 is ESP RX (GPIO44)
tx, rx = net('/UART_TX'), net('/UART_RX')
fp = {f.GetReference(): f for f in b.GetFootprints()}
for ref, num, n in (('J8','25',tx), ('J9','3',tx), ('J8','27',rx), ('J9','2',rx)):
    for p in fp[ref].Pads():
        if p.GetNumber() == num: p.SetNet(n)
for t in b.GetTracks():
    if t.GetNetname() in ('/UART_TX', '/UART_RX'):
        x = tomm(t.GetStart().x)
        t.SetNet(tx if abs(x-156.48) < 0.1 else rx)
fp['J9'].SetField('Note', 'pin 2 = ESP RX (GPIO44), pin 3 = ESP TX (GPIO43); optional')

# ---------- Edge.Cuts: replace the notch
old = []
for d in b.GetDrawings():
    if d.GetLayer() == pcbnew.Edge_Cuts:
        s, e = d.GetStart(), d.GetEnd()
        xs = (tomm(s.x), tomm(e.x)); ys = (tomm(s.y), tomm(e.y))
        if max(xs) > 173.9 and min(ys) > 104 and max(ys) < 156: old.append(d)
for d in old: b.Remove(d)
def line(a, c):
    s = pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetLayer(pcbnew.Edge_Cuts)
    s.SetWidth(mm(0.1)); s.SetStart(P(*a)); s.SetEnd(P(*c)); b.Add(s)
def arc(a, mid, c):
    s = pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_ARC); s.SetLayer(pcbnew.Edge_Cuts)
    s.SetWidth(mm(0.1)); s.SetArcGeometry(P(*a), P(*mid), P(*c)); b.Add(s)
r2 = 1 - math.sqrt(0.5)
def mid(cx, cy, r, ang):  # point on a circle, angle in degrees (y down)
    return (cx + r*math.cos(math.radians(ang)), cy + r*math.sin(math.radians(ang)))
NT, NB, SX, UB = 118.0, 140.0, 178.0, 148.5   # notch top/bottom, U.FL cut left x and bottom
line((190,105), (190,NT-1));      arc((190,NT-1), mid(189,NT-1,1,-45+90), (189,NT))
line((189,NT), (175,NT));         arc((175,NT), mid(175,NT+1,1,225), (174,NT+1))
line((174,NT+1), (174,NB-1));     arc((174,NB-1), mid(175,NB-1,1,135), (175,NB))
line((175,NB), (SX-0.5,NB));      arc((SX-0.5,NB), mid(SX-0.5,NB+0.5,0.5,-45), (SX,NB+0.5))
line((SX,NB+0.5), (SX,UB-1));     arc((SX,UB-1), mid(SX+1,UB-1,1,135), (SX+1,UB))
line((SX+1,UB), (189,UB));        arc((189,UB), mid(189,UB+1,1,-45), (190,UB+1))
line((190,UB+1), (190,154))

# ---------- rule areas
def poly(z, pts):
    o = z.Outline(); o.RemoveAllContours(); o.NewOutline()
    for x, y in pts: o.Append(mm(x), mm(y))
for z in list(b.Zones()):
    if z.GetIsRuleArea():
        n = z.GetZoneName()
        if n == 'antenna':   # no copper at all next to the chip antenna; 173.6 leaves room for LEVEL_IN
            poly(z, [(173.6,NT-2),(190,NT-2),(190,NB+0.6),(173.6,NB+0.6)])
        elif n == 'edge3':
            poly(z, [(189.4,104),(190,104),(190,NT-1.5),(189.4,NT-1.5)])
        elif n == 'edge4':
            poly(z, [(189.4,UB+1),(190,UB+1),(190,155),(189.4,155)])
for z in list(b.Zones()):
    if z.GetIsRuleArea() and z.GetZoneName() == 'antenna_pour': b.Remove(z)
k = pcbnew.ZONE(b); k.SetIsRuleArea(True); k.SetLayerSet(pcbnew.LSET.AllCuMask())
k.SetDoNotAllowZoneFills(True); k.SetDoNotAllowTracks(False); k.SetDoNotAllowVias(True)
k.SetDoNotAllowPads(False); k.SetDoNotAllowFootprints(False); k.SetZoneName('antenna_pour')
poly(k, [(172,NT-2),(173.6,NT-2),(173.6,NB+0.6),(172,NB+0.6)]); b.Add(k)

# ---------- footprints
def place(ref, x, y, rot):
    f = fp[ref]; f.SetPosition(P(x, y)); f.SetOrientationDegrees(rot)
place('J5', 181.2, 114.5, 90)       # pad 1 GND at y 114.5, pad 2 LEVEL_IN at y 111.0
place('D17', 176.2, 112.35, 90)

d17 = {p.GetNumber(): p for p in fp['D17'].Pads()}
if tomm(d17['1'].GetPosition().y) > tomm(d17['2'].GetPosition().y):
    place('D17', 176.2, 112.35, -90)
for ref in ('J5','D17','R29','R30'):
    for p in fp[ref].Pads():
        q = p.GetPosition(); print(ref, p.GetNumber(), p.GetNetname(), round(tomm(q.x),2), round(tomm(q.y),2))

# silkscreen IN / GND beside J5
for d in b.GetDrawings():
    if d.GetClass() == 'PCB_TEXT' and abs(tomm(d.GetPosition().x)-178) < 0.05:
        if d.GetText() == 'IN': d.SetPosition(P(178, 111.0))
        if d.GetText() == 'GND' and tomm(d.GetPosition().y) > 140: d.SetPosition(P(178, 114.5))

# ---------- tracks: drop the old level routing on the right
LI, LV = net('/LEVEL_IN'), net('/LEVEL')
for t in list(b.GetTracks()):
    n = t.GetNetname()
    if n == '/LEVEL_IN': b.Remove(t); continue
    if n == '/LEVEL':
        ends = ((tomm(t.GetStart().x), tomm(t.GetStart().y)), (tomm(t.GetEnd().x), tomm(t.GetEnd().y)))
        if any(x > 176.5 and y < 157.6 for x, y in ends): b.Remove(t)   # keeps the run along y 157.7
    if n == 'GND' and t.GetClass() == 'PCB_VIA':
        q = t.GetPosition()
        if (round(tomm(q.x), 2), round(tomm(q.y), 2)) in ((185.5, 150.5), (179.5, 157.5)): b.Remove(t)
def T(n, w, layer, *pts):
    for a, c in zip(pts, pts[1:]):
        t = pcbnew.PCB_TRACK(b); t.SetStart(P(*a)); t.SetEnd(P(*c)); t.SetWidth(mm(w))
        t.SetLayer(layer); t.SetNet(n); t.SetLocked(True); b.Add(t)
def VIA(n, x, y):
    v = pcbnew.PCB_VIA(b); v.SetPosition(P(x, y)); v.SetWidth(mm(0.6)); v.SetDrill(mm(0.3))
    v.SetNet(n); v.SetLocked(True); b.Add(v)
# LEVEL_IN: J5 pin 2 -> left along y 111 (D17 on the way) -> down beside the notch -> R29 pin 1 -> R30 pin 1
T(LI, 0.3, F, (181.2,111.0), (176.2,111.0), (173.4,111.0), (172.9,111.5), (172.9,140.8), (173.4,141.3), (174.6,141.3), (175.1,141.8), (175.1,142.28))
T(LI, 0.3, F, (176.2,111.0), (176.2,112.0))
T(LI, 0.3, F, (175.1,142.28), (176.9,142.28))
# LEVEL: R30 pin 2 -> via -> back layer straight down to the run along the bottom edge
T(LV, 0.25, F, (176.9,143.98), (176.9,145.0)); VIA(LV, 176.9, 145.0)
T(LV, 0.25, B, (176.9,145.0), (176.9,157.7))

# GND stitching for the right tab (J5 pin 1 used to join its top pour to the back)
G = net("GND")
for x, y in ((185.5, 150.5), (179.5, 157.5)): VIA(G, x, y)
b.BuildConnectivity()
filler = pcbnew.ZONE_FILLER(b); filler.Fill(b.Zones())
b.Save(sys.argv[1])
print('saved')
