import schemdraw, schemdraw.elements as e
import matplotlib; matplotlib.use('Agg')
schemdraw.use('matplotlib')

with schemdraw.Drawing(show=False) as d:
    d.config(fontsize=11, unit=2.5, lw=1.5)

    def wire(*pts):
        for a,b in zip(pts, pts[1:]): d.add(e.Line().at(a).to(b))
    def dot(p): d.add(e.Dot().at(p))
    def gnd(p): d.add(e.Ground().at(p))
    def text(p, s, size=11, ha='center', color='black'):
        d.add(e.Label().at(p).label(s, fontsize=size, halign=ha, color=color))
    def two(cls, a, b, label='', loc='top', **kw):
        el = cls(**kw).at(a).to(b)
        if label: el.label(label, loc=loc)
        d.add(el)
    def part(cls, x, ytop, name, ybot=None, **kw):
        """vertikales Bauteil nach GND, Beschriftung rechts"""
        ybot = ytop-2.5 if ybot is None else ybot
        d.add(cls(**kw).at((x,ytop)).to((x,ybot)))
        gnd((x,ybot))
        text((x+0.45,(ytop+ybot)/2), name, 10, 'left')
    def port(p, s, left=True):
        d.add(e.Dot(open=True).at(p))
        text((p[0]+(-0.25 if left else 0.25), p[1]), s, 11, 'right' if left else 'left')

    # ---------- 1 Versorgung ----------
    y=0
    text((-3,2.0), '1  Versorgung mit Schutzbeschaltung', 14, 'left')
    port((0,y), 'J1.1  +12 V (Kl. 15)')
    two(e.Fuse, (0,y), (3,y), 'F1  1 A träge')
    two(e.Schottky, (3,y), (6,y), 'D1  SS3200 (200 V)')
    wire((6,y),(13.5,y))
    for x in (7,10,12.5): dot((x,y))
    part(e.Zener, 7, y, 'D2\nSM8S33A\n(TVS)', reverse=True)
    part(e.Capacitor2, 10, y, 'C1\n100 µF\n63 V')
    part(e.Capacitor, 12.5, y, 'C2\n100 nF\n100 V')
    text((9,0.55), '+12V_P', 11, color='firebrick')
    # Regler
    wire((13.5,y),(14,y))
    for a,b in [((14,0.9),(18,0.9)),((18,0.9),(18,-1.1)),((18,-1.1),(14,-1.1)),((14,-1.1),(14,0.9))]:
        wire(a,b)
    text((16,0.1), 'U1\nR-78HB5.0-0.5\n12 V → 5 V', 11)
    text((14.25,0.3), '1', 9); text((17.75,0.3), '3', 9); text((16,-0.85), '2  GND', 9)
    wire((16,-1.1),(16,-2.5)); gnd((16,-2.5))
    wire((18,y),(19.5,y)); dot((19,y))
    part(e.Capacitor, 19, y, 'C3\n10 µF')
    text((19,0.55), '5V_U1', 11, color='firebrick')
    two(e.Schottky, (19.5,y), (22.5,y), 'D6  SS14')
    port((22.5,y), '5V_ESP → U2 Pin 5V', left=False)
    port((0,-2), 'J1.2  GND (Kl. 31)'); wire((0,-2),(1.5,-2)); gnd((1.5,-2))

    # ---------- 2 Eingang ----------
    y=-10.5
    text((-3,-3.6), '2  Geber (3-adrig) und Eingang', 14, 'left')
    # Versorgungswahl
    yv=y+4.0
    text((8.0,yv+2.3), '5V_U1', 11, color='firebrick')
    wire((8.0,yv+1.9),(8.0,yv+1.5))
    two(e.Switch, (8.0,yv+1.5), (8.0,yv))
    text((8.6,yv+0.9), 'JP1  1-2: 5 V (Standard)', 11, 'left')
    two(e.Switch, (8.0,yv), (11.0,yv))
    text((9.6,yv-0.6), 'JP1  2-3: 12 V', 11)
    wire((11.0,yv),(11.5,yv)); text((12.4,yv), '+12V_P', 11, color='firebrick')
    dot((8.0,yv))
    two(e.Fuse, (4.5,yv), (8.0,yv), 'F2  PTC 100 mA')
    wire((0,yv),(4.5,yv)); port((0,yv), 'J2.1  Geber +')
    port((0,y), 'J2.2  Geber Signal')
    port((0,y-3.3), 'J2.3  Geber GND'); wire((0,y-3.3),(0.6,y-3.3)); gnd((0.6,y-3.3))
    wire((0,y),(4.5,y)); dot((2,y)); dot((4.5,y))
    part(e.Zener, 2, y, 'D3\nSMAJ33CA', reverse=True)
    # Pull-up vom gewaehlten Geber-Versorgungsnetz
    wire((8.0,yv),(8.0,yv-0.8),(4.5,yv-0.8))
    two(e.Resistor, (4.5,yv-0.8), (4.5,y), 'R8  4k7', loc='bottom')
    two(e.Resistor, (4.5,y), (8,y), 'R1  22k')
    wire((8,y),(14,y))
    for x in (8,10,12): dot((x,y))
    part(e.Resistor, 8, y, 'R2\n10k')
    d.add(e.Diode().at((10,y-2.5)).to((10,y))); gnd((10,y-2.5)); text((10.45,y-1.25),'D4\n1N4148',10,'left')
    part(e.Capacitor, 12, y, 'C4\n1 nF')
    q1 = e.BjtNpn(circle=True).right().at((14,y)).anchor('base'); d.add(q1)
    text((q1.emitter[0]+0.5, y), 'Q1\nBC846', 10, 'left')
    wire(q1.emitter, (q1.emitter[0], y-2.5)); gnd((q1.emitter[0], y-2.5))
    c=q1.collector; n=(c[0], y+1.4)
    wire(c,n); dot(n)
    two(e.Resistor, (n[0],n[1]+2.2), n, 'R3  10k', loc='bottom')
    text((n[0], n[1]+2.55), '3V3 (von U2)', 11, color='firebrick')
    wire(n,(18,n[1])); port((18,n[1]), 'GPIO4 (U2)', left=False)

    # ---------- 3 Ausgang ----------
    y=-20.5
    text((-3,-15.6), '3  Ausgang: Open Collector mit Strombegrenzung (ca. 14 mA)', 14, 'left')
    port((0,y), 'GPIO5 (U2)')
    wire((0,y),(1.5,y)); dot((1.5,y))
    part(e.Resistor, 1.5, y, 'R5\n100k')
    two(e.Resistor, (1.5,y), (5,y), 'R4  4k7')
    wire((5,y),(9,y))
    q2 = e.BjtNpn(circle=True).right().at((9,y)).anchor('base'); d.add(q2)
    ex, ey = q2.emitter
    text((ex+0.6, y), 'Q2\nBC846', 10, 'left')
    ym = ey-1.0
    wire((ex,ey),(ex,ym)); dot((ex,ym))
    two(e.Resistor, (ex,ym), (ex,ym-2.5), 'R6  47 Ω', loc='bottom'); gnd((ex,ym-2.5))
    q3 = e.BjtNpn(circle=True).left().flip().at((8.4,ym)).anchor('base'); d.add(q3)
    wire((8.4,ym),(ex,ym))
    c3, e3 = q3.collector, q3.emitter
    wire(c3,(c3[0],y)); dot((c3[0],y))
    wire(e3,(e3[0],ym-2.5)); gnd((e3[0],ym-2.5))
    text((e3[0]-1.0, ym), 'Q3\nBC846', 10, 'right')
    yo = y+2.2
    wire(q2.collector,(ex,yo),(18,yo)); dot((13,yo)); dot((15.5,yo))
    two(e.Resistor, (13,yo+2.0), (13,yo), 'R7  4k7', loc='bottom')
    two(e.Switch, (13,yo+3.0), (13,yo+2.0), 'JP2 (normal offen)', loc='bottom')
    text((13,yo+3.35), '+12V_P', 11, color='firebrick')
    part(e.Zener, 15.5, yo, 'D5\nSMAJ33CA', reverse=True)
    port((18,yo), 'J3  Tachosignal OUT\n(zum Kombiinstrument)', left=False)

    # ---------- 4 Stufenschalter ----------
    text((-3,-27.6), '4  Stufenschalter (4 Stellungen, binär codiert, schaltet nach GND)', 14, 'left')
    for gpio, sw, r, rp, c, y in (('GPIO6 (U2)', 'S1a  Wert 1', 'R9  470 Ω', 'R11  4k7', 'C5\n100 nF', -31.3),
                                  ('GPIO7 (U2)', 'S1b  Wert 2', 'R10  470 Ω', 'R12  4k7', 'C6\n100 nF', -36.8)):
        port((0,y), sw)
        two(e.Resistor, (0,y), (4,y), r, loc='bottom')
        wire((4,y),(10,y)); dot((5.5,y)); dot((8,y))
        two(e.Resistor, (5.5,y+2.2), (5.5,y), rp, loc='bottom')
        text((5.5,y+2.55), '3V3 (von U2)', 11, color='firebrick')
        part(e.Capacitor, 8, y, c)
        port((10,y), gpio, left=False)
    text((12,-32.8), 'Schalter-Gemeinsamer an GND.', 11, 'left')

    text((-3,-40.8), 'U2 = ESP32-C3-Modul: 5V ← D6, GND = Fahrzeugmasse, GPIO4 = Eingang, GPIO5 = Ausgang, GPIO6/7 = Schalter.\n'
                     'Gleiche Netznamen (+12V_P, 5V_U1, 3V3, GPIOx) sind miteinander verbunden.\n'
                     'JP1: nur EINE Brücke setzen (1-2 oder 2-3), nie beide. JP2 nur, wenn der Tacho keinen eigenen Pull-up hat.', 11, 'left')
    d.save('schaltplan.png', dpi=140, transparent=False)
    d.save('schaltplan.pdf', transparent=False)
