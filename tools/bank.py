"""The 64 programs of Dronez. Writes src/dz_bank.h.

    python tools/bank.py            writes the bank with the levels in tools/bank_levels.json
    python tools/bank.py --level    first reads build/levels*.txt (from build/probe bank) and evens the loudness out

Each line: name, four stations as "Source ratio beat colour level" (with +1 / -1 for an octave), then what differs from
the starting point. The order is permanent once released: append, never insert.
"""
import json
import math
import sys
from pathlib import Path

import panel

root = Path(__file__).resolve().parents[1]
TARGET_DB, PEAK_MAX = -17.0, 0.82
PROGRAMS = []


def prog(name, a, b, c, d, root_="C2", **kw):
    v = dict(root=root_, season=len(PROGRAMS) * 13 % 997 + 7)
    for s, text in zip("abcd", (a, b, c, d)):
        t = text.split()
        v["src_" + s], v["ratio_" + s] = t[0], t[1]
        v["beat_" + s], v["col_" + s], v["lvl_" + s] = float(t[2]), float(t[3]), float(t[4])
        if len(t) > 5:
            v["oct_" + s] = int(t[5])
    v.update(kw)
    out = {}
    for k, x in v.items():
        p = panel.params[panel.ID[k]]
        out[k] = p[7].index(x) if isinstance(x, str) else x
    PROGRAMS.append((name, out))


# ---- first: what Dronez is ---------------------------------------------------------------------------------------------
prog("First Light", "Hum 1/2 0.15 45 80", "Reed 1/1 0.4 30 75", "Bowl 2/1 0.9 55 80", "Reed 3/2 0.6 20 60", rise=0.35, fall=8.0,
     cross=8, haze=38, hall=48, delay=22, cutoff=5200.0, tide=30, wander=35, strike=55, shape="Low")
prog("Slow Organ", "Reed 1/2 0.15 25 80", "Reed 1/1 0.15 40 75", "Reed 3/2 0.15 30 60", "Reed 2/1 0.15 15 45", rise=2.5, fall=12.0,
     cross=0, wdrift=15, tide=15, hall=45, haze=10, delay=0, cutoff=3000.0, bellows=35)
prog("Dawn Strings", "String 3/4 0.3 55 80", "String 1/1 0.5 45 80", "String 1/1 0.8 60 70", "String 1/2 0.3 35 85", "D2", buzz=62,
     pluck=4.0, cross=0, hall=40, haze=25, delay=10, cutoff=9000.0, fall=20.0, rise=0.2)
prog("Reed Room", "Pipe 1/1 0.8 25 75", "Pipe 1/1 1.1 45 65", "Hum 1/2 0.4 30 70", "Pipe 3/2 0.9 35 40", "G2", bellows=65, cross=0,
     hall=30, size=45, haze=8, delay=0, cutoff=4200.0, rise=1.2, fall=4.0)
prog("Crank Wheel", "Wheel 3/4 0.3 35 70", "Wheel 1/1 0.4 45 75", "Wheel 1/1 1.2 55 60", "Wheel 1/2 0.2 25 75", "D2", buzz=58, cross=4,
     hall=28, size=40, haze=6, delay=8, cutoff=4800.0, rise=1.8, fall=3.0, swell=80)
prog("War Pipes", "Pipe 1/1 0.2 55 85", "Pipe 1/1 0.3 60 80 1", "Pipe 1/1 0.45 50 70 1", "Under 1/2 0.2 20 45", "A2", cross=0, rise=2.0,
     fall=2.5, hall=38, haze=5, delay=0, wdrift=8, tide=8, wander=10, cutoff=6500.0, bellows=30)
prog("Sine Temple", "Reed 1/1 0.05 0 80", "Reed 9/8 0.05 0 55", "Reed 21/16 0.07 0 55", "Reed 7/4 0.09 0 50", "C3", cross=0, hall=55,
     haze=0, delay=0, cutoff=18000.0, reso=0, wdrift=4, tide=45, rise=6.0, fall=20.0)
prog("Tape Breath", "Hum 1/1 0.07 30 80", "Hum 1/1 0.11 45 75", "Hum 1/2 0.05 25 70", "Hum 2/1 0.13 20 30", "A1", cutoff=600.0, reso=30,
     swdepth=45, swrate=0.011, hall=30, haze=15, delay=12, wdrift=45, drive=30)
# ---- low and heavy ------------------------------------------------------------------------------------------------------
prog("Undertow", "Under 1/1 0.2 40 85", "Under 1/1 0.35 70 60", "Under 1/2 0.15 30 70", "Under 3/2 0.4 55 35", "A1", under=3, cutoff=420.0,
     reso=35, swdepth=35, hall=35, haze=18, delay=15, wander=55, pace=20.0)
prog("Sub Monolith", "Reed 1/2 0.3 0 90", "Reed 1/2 0.3 8 80", "Hum 3/4 0.2 10 50", "Under 1/1 0.1 20 45", "D2", cutoff=350.0, reso=10, drive=40,
     hall=20, haze=8, delay=0, width=60, wdrift=10, tide=20, rise=3.0)
prog("Cave Mouth", "Hum 1/1 0.3 40 75", "Reed 6/5 0.5 30 60", "Pipe 3/2 0.7 40 40", "Wind 9/5 2.0 40 55", "E2", time_a=0.37, time_b=0.53,
     dfeed=82, delay=42, dtone=40, hall=55, size=82, cutoff=2500.0, haze=20)
prog("Tar Pit", "Under 1/2 0.4 60 80", "Hum 1/1 0.2 70 70", "Reed 16/15 0.6 80 40", "Under 1/1 0.1 30 60", "C2", drive=65, cutoff=900.0, reso=55,
     swdepth=55, swrate=0.02, hall=25, haze=12, delay=20, dtone=25, pace=40.0, cross=35, fm_a=45, fm_c=45)
prog("Deep Keel", "Endless 1/2 0.1 30 75", "Under 1/1 0.2 50 55", "Bowl 1/1 0.3 20 60", "Wind 2/1 3.0 30 30", "F1", stair=-18, cutoff=1400.0,
     hall=58, size=88, haze=35, hlong=75, delay=18, pace=60.0)
# ---- glass, bowls, air ---------------------------------------------------------------------------------------------------
prog("Frost Bowl", "Bowl 1/1 0.4 35 90", "Bowl 3/2 0.7 50 70", "Bowl 2/1 1.3 45 55", "Reed 1/2 0.1 0 35", "C3", strike=45, hall=55, size=85,
     haze=40, delay=25, time_a=0.61, time_b=0.83, cross=0, cutoff=12000.0, rise=0.1, fall=25.0)
prog("Glass Harmonics", "Reed 1/1 0.11 0 70", "Reed 5/4 0.17 0 55 1", "Reed 3/2 0.23 0 50 1", "Bowl 2/1 0.6 40 45 1", "G3", tide=90, gather=-60,
     hall=60, size=80, haze=45, delay=20, cutoff=14000.0, wdrift=10, pace=14.0, rise=3.0)
prog("Window Wind", "Wind 1/1 0.7 35 80", "Wind 3/2 1.3 45 70", "Wind 2/1 2.1 30 55", "Wind 9/8 0.4 60 50", "D3", focus=85, tide=75, wander=60,
     hall=48, haze=30, delay=18, cutoff=9000.0, pace=15.0)
prog("Whistling Pass", "Wind 1/1 3.0 10 65", "Wind 1/1 4.5 70 60", "Wind 3/2 2.0 20 50", "Hum 1/2 0.2 20 30", "A3", focus=96, strike=0, throat=35,
     vowel=80, swdepth=40, hall=55, haze=35, delay=30, tide=85, gather=-40, pace=9.0)
prog("Chapel Bells", "Bowl 1/1 0.2 85 85", "Bowl 5/4 0.35 70 70", "Bowl 3/2 0.5 75 65", "Bowl 2/1 0.8 65 55", "D3", strike=75, hall=62, size=78,
     haze=22, delay=0, rise=0.05, fall=30.0, cutoff=16000.0)
prog("Harbour Bell", "Bowl 1/2 0.3 45 80", "Wind 1/1 1.5 40 55", "Hum 3/4 0.2 15 35", "Bowl 16/9 0.9 30 45", "C2", strike=30, hall=50,
     haze=30, delay=28, time_a=0.8, time_b=1.1, cutoff=3600.0, tide=60)
# ---- swarms and choirs -----------------------------------------------------------------------------------------------------
prog("Swarm Hive", "Swarm 1/1 0.3 30 80", "Swarm 1/1 0.5 45 70", "Swarm 1/2 0.2 20 70", "Swarm 2/1 0.8 35 35", "C2", spread=45, gather=35,
     hall=42, haze=15, delay=12, cutoff=2800.0, swdepth=30, rise=4.0, fall=10.0)
prog("Choir Fog", "Swarm 1/1 0.4 40 75", "Swarm 5/4 0.6 50 65", "Swarm 3/2 0.5 45 60", "Hum 1/2 0.2 30 50", "C3", spread=22, throat=75, vowel=20,
     hall=55, size=75, haze=30, delay=15, cutoff=6000.0, wander=60, rise=3.0, bellows=30)
prog("Low Monks", "Under 1/1 0.3 60 75", "Hum 1/1 0.5 55 75", "Swarm 3/2 0.4 40 35", "Reed 1/2 0.2 70 55", "A1", throat=85, vowel=55, pace=30.0,
     wander=75, hall=45, haze=20, delay=10, cutoff=3200.0, rise=2.0)
prog("Northern Lights", "Swarm 1/1 0.2 55 65", "Endless 3/2 0.3 60 55", "Bowl 2/1 0.7 55 60", "Swarm 9/8 0.6 45 45", "E3", stair=14, hall=65,
     size=88, haze=55, hlong=80, delay=25, cutoff=10000.0, bdepth=45, wander=65, rise=3.0, fall=20.0)
# ---- machines that talk to themselves ----------------------------------------------------------------------------------------
prog("Living Circuit", "Reed 1/1 0.4 30 75", "Reed 5/4 0.7 20 65", "Reed 3/2 0.9 40 55", "Reed 7/4 1.4 30 45", "A1", cross=58, fm_a=60,
     fm_b=60, fm_c=60, fm_d=60, feed=30, wander=70, gather=10, pace=20.0, cutoff=5000.0, hall=32, haze=14, delay=22)
prog("Iron Ring", "Reed 1/1 0.3 70 80", "Reed 16/15 0.5 50 70", "Pipe 15/8 0.7 40 45", "Reed 1/1 2.4 20 55", "C2", cross=45, fm_a=50, fm_b=40,
     fm_c=55, fm_d=45, drive=40, hall=35, haze=18, delay=25, time_a=0.11, time_b=0.17, dfeed=70, cutoff=4000.0)
prog("Storm Front", "Reed 1/1 1.8 85 75", "Reed 16/15 3.1 80 65", "Wind 1/2 5.0 50 60", "Under 15/8 0.7 60 45", "C2", cross=80, fm_a=75,
     fm_b=70, fm_d=60, feed=62, drive=70, delay=40, bdepth=65, brate=0.21, dfeed=72, hall=45, size=80, haze=20, pace=12.0, tide=70)
prog("No Input", "Wind 1/1 0.3 0 100", "Hum 1/1 0.2 10 90", "Reed 2/1 0.1 0 70", "Wind 7/4 0.9 20 90", "C2", feed=88, feedtone=55, reso=75,
     cutoff=1500.0, shape="Twin", split=55, swdepth=55, swrate=0.017, hall=35, delay=35, dfeed=75, time_a=0.043, time_b=0.061, haze=12)
prog("Radio Ghost", "Reed 1/1 2.7 30 95", "Reed 9/8 4.3 30 90", "Reed 5/4 6.1 30 85", "Wind 11/8 8.0 50 90", "A3", cross=35, fm_a=30, fm_b=55,
     rust=45, shape="Twin", cutoff=1600.0, split=30, swdepth=50, hall=40, haze=38, delay=35, tone=-10, pace=11.0)
prog("Bit Weather", "Hum 1/1 0.5 60 75", "Under 3/2 0.8 70 60", "Pipe 2/1 1.1 80 40", "Reed 1/2 0.3 90 55", "C2", rust=68, fold=25, cutoff=5500.0,
     swdepth=40, swrate=0.09, delay=28, time_a=0.19, time_b=0.29, hall=25, haze=10, pace=8.0, tide=60)
prog("Howling Wire", "String 1/1 0.4 70 80", "String 3/2 0.7 60 65", "Wheel 1/1 0.3 40 40", "Reed 1/2 0.2 20 35", "E2", feed=68, cross=15,
     feedtone=60, time_a=0.012, time_b=0.018, dfeed=88, dcross=30, delay=38, dtone=55, buzz=72, drive=30, hall=35, haze=15, pluck=3.0)
prog("Folded Sky", "Reed 1/1 0.3 10 75", "Reed 3/2 0.5 15 65", "Hum 2/1 0.4 20 45", "Endless 1/1 0.2 40 40", "F2", fold=60, drive=20, top=60,
     hall=50, haze=30, delay=20, wander=55, swdepth=35, cross=20)
# ---- rising and falling ---------------------------------------------------------------------------------------------------------
prog("Endless Stair", "Endless 1/1 0.1 50 85", "Endless 1/1 0.2 40 60", "Endless 1/1 0.05 60 55", "Endless 1/1 0.3 30 40", "C3", stair=40,
     cross=0, wdrift=5, tide=15, hall=50, haze=25, delay=15, cutoff=15000.0, rise=1.0)
prog("Endless Fall", "Endless 1/1 0.1 55 85", "Endless 3/2 0.2 45 65", "Endless 1/2 0.15 35 60", "Under 1/1 0.2 30 30", "A2", stair=-28,
     drive=35, hall=45, haze=30, delay=25, cutoff=7000.0, cross=6)
prog("Two Tides", "Endless 1/1 0.1 45 75", "Hum 1/2 0.3 35 70", "Reed 3/2 0.5 20 50", "Endless 9/8 0.2 60 45", "D2", stair=10, tide=90,
     gather=-85, pace=16.0, hall=45, haze=20, delay=20, cutoff=4500.0)
# ---- calm, for work and sleep ------------------------------------------------------------------------------------------------------
prog("Study Lamp", "Hum 1/1 0.12 20 70", "Reed 3/2 0.18 5 45", "Reed 2/1 0.21 0 25", "Hum 1/2 0.08 15 60", "F2", cross=0, cutoff=1500.0,
     hall=35, haze=18, delay=0, wdrift=12, tide=20, wander=15, rise=4.0, fall=15.0)
prog("Night Shift", "Reed 1/2 0.1 10 80", "Hum 1/1 0.2 25 55", "Bowl 3/2 0.3 15 45", "Wind 2/1 1.0 25 22", "C2", cutoff=1100.0, hall=45,
     haze=25, delay=15, strike=18, pace=80.0, rise=8.0, fall=30.0, tide=30)
prog("Long Exhale", "Swarm 1/1 0.2 15 65", "Reed 4/3 0.3 10 50", "Hum 3/4 0.15 20 60", "Reed 16/9 0.25 0 30", "G2", spread=18, cutoff=2200.0,
     pace=18.0, gather=90, tide=75, hall=50, haze=30, delay=10, rise=5.0, fall=18.0)
prog("Rain on Tin", "Bowl 2/1 1.7 80 45", "Wind 3/1 6.0 60 40", "Hum 1/1 0.2 20 55", "Reed 1/2 0.1 10 60", "D2", strike=95, hall=42, size=55,
     haze=30, delay=40, time_a=0.23, time_b=0.31, dfeed=62, cutoff=6500.0)
prog("Warm Floor", "Reed 1/1 0.25 45 75", "Reed 5/4 0.3 30 55", "Reed 3/2 0.35 35 55", "Hum 1/2 0.2 30 70", "Eb2", cutoff=1300.0, reso=15,
     drive=22, hall=38, haze=20, delay=12, bellows=30, rise=2.0, floor_a=55, floor_d=55, fall=6.0)
# ---- old instruments remembered ------------------------------------------------------------------------------------------------------
prog("Temple Lute", "String 3/4 0.2 50 80", "String 1/1 0.4 60 85", "String 1/1 0.6 40 75", "String 1/2 0.2 45 80", "C#3", buzz=88,
     pluck=3.0, cross=0, delay=0, hall=30, size=50, haze=14, cutoff=12000.0, rise=0.05, fall=15.0, wdrift=8, tide=10)
prog("Box of Bellows", "Pipe 1/1 1.4 15 70", "Pipe 3/2 1.0 25 45", "Hum 1/1 0.9 45 65", "Hum 1/2 0.6 20 55", "C3", bellows=100, swell=70,
     hall=24, size=35, haze=4, delay=0, cutoff=3400.0, rise=0.6, fall=1.5, cross=0, wdrift=18)
prog("Fiddle Cart", "Wheel 1/2 0.3 50 80", "Wheel 1/1 0.6 65 70", "Wheel 3/2 0.9 45 45", "String 2/1 0.5 55 35", "G2", buzz=78, pluck=2.5,
     throat=30, vowel=65, hall=22, size=35, haze=5, delay=10, rise=0.5, fall=2.0, cutoff=5600.0)
prog("Bronze Gate", "Bowl 1/1 2.2 95 75", "Bowl 7/5 3.0 80 60", "String 1/2 0.4 75 70", "Wind 1/1 2.0 30 35", "B1", strike=60, pluck=7.0,
     buzz=70, hall=58, size=80, haze=28, delay=30, dfeed=60, cutoff=7000.0)
# ---- film and game -------------------------------------------------------------------------------------------------------------------
prog("Something Coming", "Under 1/1 0.3 40 80", "Reed 16/15 0.9 50 60", "Swarm 7/5 0.5 60 45", "Wind 1/1 3.0 30 40", "C2", rise=25.0,
     fall=4.0, spread=60, cross=25, drive=35, cutoff=1800.0, swdepth=50, swrate=0.02, hall=55, haze=30, delay=25, velo=30)
prog("Empty Station", "Hum 1/1 0.4 15 50", "Wind 2/1 0.8 70 45", "Bowl 6/5 0.5 25 55", "Reed 1/2 0.2 5 55", "B1", strike=22, throat=25,
     hall=65, size=90, pre=110, haze=45, hlong=78, delay=30, time_a=0.9, time_b=1.35, cutoff=2600.0)
prog("Deep Space Mail", "Reed 1/1 0.06 0 60", "Endless 1/1 0.1 40 50", "Reed 3/1 0.3 0 30", "Under 1/1 0.15 40 55", "F#2", stair=5, cross=28,
     fm_c=70, fm_d=10, bdepth=60, brate=0.03, delay=45, dfeed=78, time_a=1.2, time_b=1.7, hall=55, haze=40, pace=50.0)
prog("Red Desert", "Wheel 1/1 0.2 20 60", "Hum 3/2 0.4 35 55", "Wind 1/1 1.0 55 60", "String 1/2 0.3 30 75", "D2", pluck=9.0, buzz=40,
     hall=48, haze=26, delay=28, time_a=0.47, time_b=0.71, cutoff=3800.0, wander=60, pace=30.0)
prog("Reactor Idle", "Pipe 1/1 7.0 20 60", "Under 1/1 0.2 55 75", "Reed 1/1 0.4 75 60", "Reed 2/1 9.0 30 30", "C1", cross=30, fm_c=60,
     drive=45, shape="Twin", cutoff=700.0, split=60, reso=60, swdepth=20, swrate=0.3, hall=30, haze=10, delay=18, pace=10.0)
prog("Submarine", "Under 1/2 0.1 30 70", "Reed 1/1 0.3 0 55", "Bowl 3/1 0.4 10 40", "Wind 1/2 0.7 20 45", "D2", strike=12, cutoff=800.0,
     reso=45, swdepth=25, delay=42, time_a=1.5, time_b=1.9, dfeed=65, hall=60, size=85, haze=25)
# ---- for the pads and the keys -------------------------------------------------------------------------------------------------------
prog("Chord Cloud", "Swarm 1/1 0.3 35 70", "Swarm 1/1 0.4 40 70", "Swarm 1/1 0.5 30 70", "Swarm 1/1 0.6 45 70", "C3", keys="Chord",
     spread=28, glide=0.3, rise=1.0, fall=6.0, hall=45, haze=22, delay=18, cutoff=4200.0)
prog("Four Lamps", "Under 1/1 0.2 40 80", "Hum 1/1 0.3 35 70", "Reed 1/1 0.5 30 60", "Bowl 1/1 0.8 50 70", "C2", keys="Stations", rise=1.2,
     fall=10.0, hall=42, haze=25, delay=20, cutoff=5000.0)
prog("Pipe Choir", "Pipe 1/1 0.6 20 70", "Pipe 1/1 0.7 30 70", "Pipe 1/1 0.8 40 70", "Pipe 1/1 0.9 50 70", "C3", keys="Chord", hold=0,
     rise=0.08, fall=1.8, glide=0.01, hall=40, haze=12, delay=15, bellows=20, cutoff=5000.0, velo=80)
prog("Lead Weather", "Reed 1/1 0.8 60 85", "Hum 1/1 1.2 50 65", "Reed 1/2 0.3 30 60", "Reed 3/2 0.6 20 30", "C3", hold=0, rise=0.03,
     fall=1.2, glide=0.12, bend=12, cross=22, wheel="Filter", cutoff=2400.0, reso=45, drive=30, delay=32, time_a=0.28, time_b=0.42,
     hall=30, haze=10)
prog("Slow Glide", "Hum 1/1 0.3 40 80", "Swarm 3/2 0.4 25 50", "Reed 2/1 0.5 15 35", "Under 1/1 0.2 30 55", "C2", glide=14.0, rise=2.0,
     cutoff=3000.0, hall=45, haze=25, delay=20, tide=40)
# ---- far out -----------------------------------------------------------------------------------------------------------------------------
prog("Chaos Garden", "String 9/7 0.9 65 65", "Bowl 11/8 1.6 60 65", "Wheel 7/6 0.5 55 45", "Endless 8/7 0.3 50 45", "E2", wdrift=80, tide=80,
     wander=100, talk=90, gather=-30, pace=6.0, cross=35, feed=35, hall=45, haze=35, delay=30, bdepth=50, stair=22, pluck=2.0, strike=70)
prog("Seven Limit", "Reed 1/1 0.08 25 75", "Hum 7/6 0.1 30 55", "Reed 3/2 0.12 20 55", "Pipe 7/4 0.14 15 35", "Ab2", cross=0, hall=50,
     haze=20, delay=15, wdrift=6, tide=40, cutoff=6000.0, rise=3.0, fall=14.0)
prog("Slendro Rain", "Bowl 1/1 0.5 60 80", "Bowl 8/7 0.8 55 70", "String 21/16 0.4 40 65", "Bowl 3/2 1.1 70 55", "F3", strike=82, pluck=5.0,
     hall=50, haze=30, delay=34, time_a=0.33, time_b=0.5, cutoff=11000.0, rise=0.05)
prog("Overtone Field", "Reed 1/1 0.1 15 80", "Reed 2/1 0.2 10 55", "Reed 3/1 0.3 5 45", "Reed 4/1 0.4 0 35", "C2", cross=0, tide=95,
     gather=-70, pace=22.0, hall=40, haze=18, delay=10, cutoff=12000.0, throat=20, vowel=45, wander=50)
prog("Cluster Glow", "Swarm 1/1 0.3 25 60", "Reed 16/15 0.6 20 55", "Hum 15/8 0.5 30 45", "Reed 1/1 4.0 10 45", "Eb3", spread=15, cutoff=2400.0,
     swdepth=40, hall=60, size=85, haze=50, hlong=85, delay=22, rise=10.0, fall=25.0)
prog("Frozen Lake", "Bowl 1/1 0.3 70 75", "Reed 3/2 0.1 5 45", "Swarm 2/1 0.2 40 40", "Wind 3/1 1.4 70 30", "B2", haze=70, hlong=100,
     htone=80, hall=55, size=90, delay=15, strike=25, cutoff=9000.0, rise=1.5, fall=30.0, bdepth=8)


prog("Morning Window", "Reed 1/1 0.2 10 75", "Bowl 5/4 0.4 60 60", "Reed 3/2 0.3 5 55", "Bowl 2/1 0.7 40 45", "G2", strike=48, hall=48,
     haze=30, delay=22, cutoff=8000.0, rise=0.3, fall=14.0, wander=45)
prog("Mains Hum", "Reed 1/1 0.02 65 80", "Hum 2/1 0.05 35 55", "Pipe 3/1 0.08 20 35", "Wind 4/1 1.0 10 25", "G1", cross=0, drive=30,
     time_a=0.01, time_b=0.02, dfeed=80, delay=35, hall=15, haze=6, wdrift=3, tide=12, wander=12, cutoff=2800.0)
prog("Stone Circle", "Under 1/1 0.3 35 70", "String 3/2 0.5 45 80", "Bowl 2/1 0.9 45 60", "Wheel 1/2 0.25 30 45", "D2", pluck=8.0, buzz=65,
     strike=38, hall=55, size=80, haze=28, delay=20, time_a=0.66, time_b=0.99, cutoff=5000.0)
prog("Last Light", "Hum 1/1 0.15 25 70", "Reed 6/5 0.25 15 55", "Swarm 3/2 0.2 20 45", "Bowl 9/5 0.5 20 40", "A2", cutoff=1900.0, swdepth=30,
     swrate=0.008, hall=60, size=86, haze=40, delay=18, strike=15, rise=3.0, fall=35.0, pace=45.0)


def main():
    levels_file = root / "tools/bank_levels.json"
    levels = json.loads(levels_file.read_text()) if levels_file.exists() else {}
    if "--level" in sys.argv:
        for line in "\n".join(f.read_text() for f in sorted((root / "build").glob("levels?.txt"))).splitlines():
            parts = line.split("\t")
            if len(parts) < 4 or parts[0] != "LEVEL":
                continue
            name, rms, peak = parts[1], float(parts[2]), float(parts[3])
            now = levels.get(name, panel.params[0][2])
            step = TARGET_DB - rms
            if peak * 10 ** (step / 20) > PEAK_MAX:
                step = 20 * math.log10(PEAK_MAX / max(peak, 1e-6))
            levels[name] = round(max(-30.0, min(6.0, now + step)), 1)
        levels_file.write_text(json.dumps(levels, indent=1) + "\n")
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names) == 64, len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "dz_params.h"', "namespace dz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[80]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            lo, hi = panel.params[panel.ID[k]][3:5]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 80 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x) for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/dz_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
