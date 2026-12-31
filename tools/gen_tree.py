"""Paths of the Elements: builds data/tree.json, the passive tree, laid out like Path of Exile's.

    python -I tools/gen_tree.py          writes data/tree.json and prints a short check

What we took from PoE's real tree (Ranger start, read from pathofexile.com on 25.12.2026):
  - a class start has several exits in different directions, and each exit starts with a different passive
    (Ranger: "Evasion and Life", "Projectile Damage and Accuracy", then Dexterity paths branching off);
  - early passives often carry two stats, and the choice branches every one or two points;
  - after 4-5 points you reach the first notables; at 7 points about ten notables and a few keystones are in reach;
  - clusters: a ring of 3-5 themed passives around a notable that sums them up; travel paths between clusters
    are attribute passives (here: +Health / +Stamina / +Magicka);
  - defence and utility clusters sit between the damage clusters.
Only stats the DLL knows are used (native/src/Combat.cpp, Tree.cpp kAv). Never edit tree.json by hand: change this file.
"""
import json, math, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'data' / 'tree.json'
sys.stdout.reconfigure(encoding='utf-8')

TRAINERS = [
    ('faendal', 'Faendal', 'Skyrim.esm|0x013480', 'Riverwood', ['ranger']),
    ('aela', 'Aela the Huntress', 'Skyrim.esm|0x01A696', 'Whiterun', ['ranger']),
    ('vilkas', 'Vilkas', 'Skyrim.esm|0x01A694', 'Whiterun', ['warrior']),
    ('athis', 'Athis', 'Skyrim.esm|0x01A6D5', 'Whiterun', ['duelist']),
    ('niruin', 'Niruin', 'Skyrim.esm|0x01CD91', 'Riften', []),
    ('torbjorn', 'Torbjorn Shatter-Shield', 'Skyrim.esm|0x01413F', 'Windhelm', []),
    ('wuunferth', 'Wuunferth the Unliving', 'Skyrim.esm|0x014146', 'Windhelm', []),
    ('sybille', 'Sybille Stentor', 'Skyrim.esm|0x0132AA', 'Solitude', []),
    ('calcelmo', 'Calcelmo', 'Skyrim.esm|0x01338E', 'Markarth', []),
    ('faralda', 'Faralda', 'Skyrim.esm|0x01C197', 'Winterhold', ['arcanist']),
    ('burguk', 'Burguk', 'Skyrim.esm|0x013B79', 'Dushnikh Yal', []),
    ('falion', 'Falion', 'Skyrim.esm|0x0135E9', 'Morthal', []),            # 1.1
    ('brina', 'Brina Merilis', 'Skyrim.esm|0x01A6B7', 'Dawnstar', []),      # 1.1
]
CLASSES = [
    ('ranger', 'Ranger', 'start_ranger', 'Bows. Elemental arrows from any bow, quick on their feet.'),
    ('warrior', 'Warrior', 'start_warrior', 'Two-handed weapons, heavy armour, elemental power attacks.'),
    ('duelist', 'Duelist', 'start_duelist', 'One-handed weapons, precise and relentless. With Soulcore Blades a spellblade.'),
    ('arcanist', 'Arcane Archer', 'start_arcanist', 'Bow and the three elements. With Soulcore Bows spells through the bow.'),
]

# stat -> (short name for passive titles, text with the number)
STAT = {
    'bow_inc': ('Bow Damage', '{}% increased Damage with Bows'),
    'melee_inc': ('Melee Damage', '{}% increased Melee Damage'),
    'melee2h_inc': ('Two-Handed Damage', '{}% increased Damage with Two-Handed Weapons'),
    'melee1h_inc': ('One-Handed Damage', '{}% increased Damage with One-Handed Weapons'),
    'elem_inc': ('Elemental Damage', '{}% increased Elemental Damage'),
    'fire_inc': ('Fire Damage', '{}% increased Fire Damage'),
    'frost_inc': ('Frost Damage', '{}% increased Frost Damage'),
    'shock_inc': ('Shock Damage', '{}% increased Shock Damage'),
    'power_inc': ('Power Attacks', '{}% increased Damage with Power Attacks'),
    'sneak_inc': ('Sneak Attacks', '{}% increased Damage with Sneak Attacks'),
    'crit_inc': ('Critical Damage', '{}% increased Damage with Critical Hits'),
    'inc_vs_burning': ('Damage against Burning', '{}% increased Damage against Burning Enemies'),
    'inc_vs_chilled': ('Damage against Chilled', '{}% increased Damage against Chilled or Frozen Enemies'),
    'inc_vs_shocked': ('Damage against Shocked', '{}% increased Damage against Shocked Enemies'),
    'ailment_eff': ('Ailment Effect', '{}% increased Effect of Burning, Chill, Freeze and Shock'),
    'power_ailment': ('Power Attack Ailments', 'Power Attacks build up Ailments {}% faster'),
    'freeze_build': ('Freeze Build-up', 'Freeze builds up {}% faster'),
    'burn_duration': ('Burning Duration', 'Burning lasts {}% longer'),
    'shock_max': ('Shock Effect', 'Shock increases Damage taken by up to {}% instead of 20%'),
    'shatter': ('Shatter', 'Frozen Enemies take {}% increased Damage from your next Hit'),
    'life': ('Health', '+{} to maximum Health'),
    'stamina': ('Stamina', '+{} to maximum Stamina'),
    'magicka': ('Magicka', '+{} to maximum Magicka'),
    'armor': ('Armour', '+{} to Armour Rating'),
    'res_fire': ('Fire Resistance', '+{}% to Fire Resistance'),
    'res_frost': ('Frost Resistance', '+{}% to Frost Resistance'),
    'res_shock': ('Shock Resistance', '+{}% to Shock Resistance'),
    'res_all': ('Elemental Resistances', '+{}% to Fire, Frost and Shock Resistance'),
    'move': ('Movement Speed', '{}% increased Movement Speed'),
    'life_regen': ('Health Regeneration', '{}% increased Health Regeneration'),
    'stamina_regen': ('Stamina Regeneration', '{}% increased Stamina Regeneration'),
    'bow_speed': ('Draw Speed', 'Draw Bows {}% faster'),
    'life_on_hit': ('Health on Hit', 'Gain {} Health per Enemy hit with Weapons'),
    'stamina_on_hit': ('Stamina on Hit', 'Gain {} Stamina per Enemy hit with Weapons'),
    'carry': ('Carry Weight', '+{} to Carry Weight'),
    'conv_bow_fire': ('', '{}% of Physical Bow Damage converted to Fire'),
    'conv_bow_frost': ('', '{}% of Physical Bow Damage converted to Frost'),
    'conv_bow_shock': ('', '{}% of Physical Bow Damage converted to Shock'),
    'conv_melee_fire': ('', '{}% of Physical Melee Damage converted to Fire'),
    'conv_melee_frost': ('', '{}% of Physical Melee Damage converted to Frost'),
    'conv_melee_shock': ('', '{}% of Physical Melee Damage converted to Shock'),
    'extra_as_conv': ('', 'Gain {}% of Physical Melee Damage as Extra Damage of the Element your weapon converts to'),
    'soulcore_power': ('', 'Spells from Soulcore Bows and Blades are {}% stronger (needs Marvellite Soulcore)'),
    'burn_explode': ('', 'Enemies that die while Burning explode for {}% of their maximum Health as Fire Damage within 4 m'),
    'chain_bow': ('', 'Bow Hits with Elemental Damage chain to one more Enemy within 8 m (50% of the Elemental Damage)'),
    'chain_shock': ('', 'Shock Hits chain to one more Enemy within 8 m (50% of the Shock Damage)'),
    # 1.1 (DLL part still open, see Pfade-1.1-Konzept.md)
    'expose_fire': ('', 'Your first Fire Hit on an Enemy Exposes it to Fire: -20% Fire Resistance for 6 seconds'),
    'expose_frost': ('', 'Your first Frost Hit on an Enemy Exposes it to Frost: -20% Frost Resistance for 6 seconds'),
    'expose_shock': ('', 'Your first Shock Hit on an Enemy Exposes it to Shock: -20% Shock Resistance for 6 seconds'),
    'expose_eff': ('Exposure Effect', '{}% increased Effect of Exposure'),
    'ailment_dur_exposed': ('', 'Burning, Chill and Shock are {}% stronger on Exposed Enemies'),
    'fork_bow': ('', 'Elemental Bow Hits fork to two more Enemies within 8 m (50% of the Elemental Damage), once per Arrow'),
    'block_inc': ('Block', '{}% increased Block Effectiveness'),
}
KEYSTONE_TXT = {
    'ks_pointblank': 'Up to 30% more Bow Damage within 10 m, 20% less beyond 30 m',
    'ks_overload': 'After a Critical Hit, 40% more Elemental Damage from Weapons and Arrows for 8 seconds. Increased Damage with Critical Hits no longer applies to you',
    'ks_equilibrium': 'Elemental Weapon Hits make the target take 25% more Damage from the other two Elements and 25% less from the same one for 5 seconds',
    'ks_avatar': '50% of Shock and Frost Damage is converted to Fire. You can no longer Chill, Freeze or Shock',
}
# icon of a passive by its first stat; colour group by stat
ICON = {'bow_inc': 'small_bow', 'melee_inc': 'small_melee', 'melee2h_inc': 'small_2h', 'melee1h_inc': 'small_1h', 'elem_inc': 'small_core',
        'fire_inc': 'small_fire', 'frost_inc': 'small_frost', 'shock_inc': 'small_shock', 'power_inc': 'small_power', 'sneak_inc': 'small_sneak',
        'crit_inc': 'small_crit', 'inc_vs_burning': 'small_fire', 'inc_vs_chilled': 'small_frost', 'inc_vs_shocked': 'small_shock',
        'ailment_eff': 'small_core', 'life': 'small_life', 'stamina': 'small_stamina', 'magicka': 'small_magicka', 'armor': 'small_armor',
        'res_fire': 'small_res', 'res_frost': 'small_res', 'res_shock': 'small_res', 'res_all': 'small_res', 'move': 'small_move',
        'life_regen': 'small_life', 'stamina_regen': 'small_stamina', 'bow_speed': 'small_speed', 'life_on_hit': 'small_life',
        'stamina_on_hit': 'small_stamina', 'carry': 'small_stamina', 'freeze_build': 'small_frost', 'burn_duration': 'small_fire',
        'power_ailment': 'small_power', 'shock_max': 'small_shock'}
ELEM = {'fire_inc': 'fire', 'inc_vs_burning': 'fire', 'burn_duration': 'fire', 'res_fire': 'def', 'frost_inc': 'frost', 'inc_vs_chilled': 'frost',
        'freeze_build': 'frost', 'shock_inc': 'shock', 'inc_vs_shocked': 'shock', 'shock_max': 'shock', 'life': 'def', 'stamina': 'def',
        'magicka': 'def', 'armor': 'def', 'res_frost': 'def', 'res_shock': 'def', 'res_all': 'def', 'move': 'def', 'life_regen': 'def',
        'stamina_regen': 'def', 'life_on_hit': 'def', 'stamina_on_hit': 'def', 'carry': 'def'}

N, ORDER = {}, []
_auto = [0]


def text_of(fx):
    out = []
    for k, v in fx.items():
        if k in STAT: out.append(STAT[k][1].format(int(v) if float(v).is_integer() else v))
        elif k in KEYSTONE_TXT: out.append(KEYSTONE_TXT[k])
    return '. '.join(out)


def name_of(fx):
    parts = [STAT[k][0] for k in fx if k in STAT and STAT[k][0]]
    return ' and '.join(parts[:2])


def add(id, typ, name, trainer, x, y, fx, desc=None, icon=None, elem=None, **extra):
    assert id not in N, id
    first = next(iter(fx), '')
    n = dict(id=id, type=typ, name=name or name_of(fx), trainer=trainer, x=round(x), y=round(y), links=[], fx=dict(fx),
             desc=desc or text_of(fx), icon=icon or (id if typ != 'small' else ICON.get(first, 'small_core')),
             elem=elem or ELEM.get(first, ''))
    n.update(extra)
    N[id] = n; ORDER.append(id)
    return id


def small(trainer, x, y, fx, name=None, **extra):
    _auto[0] += 1
    return add(f'p{_auto[0]:03d}', 'small', name, trainer, x, y, fx, **extra)


def link(a, b):
    if b not in N[a]['links']: N[a]['links'].append(b)
    if a not in N[b]['links']: N[b]['links'].append(a)


def path(a, b, specs, trainer, bend=0.0):
    """passives evenly between a and b (bowed sideways by `bend`), linked a - ... - b. specs: list of fx dicts"""
    ax, ay, bx, by = N[a]['x'], N[a]['y'], N[b]['x'], N[b]['y']
    px, py = -(by - ay), bx - ax; L = math.hypot(px, py) or 1; px, py = px / L, py / L
    prev, ids = a, []
    for i, fx in enumerate(specs, 1):
        t = i / (len(specs) + 1); off = bend * math.sin(math.pi * t)
        nid = small(trainer, ax + (bx - ax) * t + px * off, ay + (by - ay) * t + py * off, fx)
        link(prev, nid); prev = nid; ids.append(nid)
    link(prev, b)
    return ids


def cluster(cx, cy, r, ring, notable, trainer, a0=0, closed=False):
    """PoE cluster: passives on a ring (from angle a0, evenly around) with the notable in the middle.
    The notable hangs on two ring passives, so it is a short detour from any way through the ring."""
    ids = []
    k = len(ring)
    # at most 120 degrees between two ring passives, else the line between them cuts through the notable in the middle
    span = 360 if closed else min(300, 120 * max(1, k - 1))
    for i, fx in enumerate(ring):
        a = math.radians(a0 + span * i / (k if closed else max(1, k - 1)))
        ids.append(small(trainer, cx + r * math.cos(a), cy + r * math.sin(a), fx))
        if i: link(ids[i - 1], ids[i])
    if closed: link(ids[-1], ids[0])
    nid, nname, nfx = notable[:3]
    extra = notable[3] if len(notable) > 3 else {}
    add(nid, 'notable', nname, trainer, cx, cy, nfx, **extra)
    link(ids[0], nid); link(ids[k // 2], nid)
    return ids


def near(ids, x, y):
    return min(ids, key=lambda i: math.hypot(N[i]['x'] - x, N[i]['y'] - y))


HP, ST, MG = {'life': 10}, {'stamina': 10}, {'magicka': 10}   # travel passives, like PoE's +10 Dexterity

# ====================================================================== centre: Arcane Archer
add('start_arcanist', 'start', 'Arcane Archer', 'faralda', 0, 0, dict(bow_inc=5, elem_inc=5), elem='phys')
core = []
for i, fx in enumerate([dict(elem_inc=5, magicka=8), dict(shock_inc=6, bow_inc=4), dict(melee_inc=5, life=8),
                        dict(elem_inc=5, res_all=3), dict(bow_inc=5, stamina=8), dict(fire_inc=6, bow_inc=4)]):
    a = math.radians(-90 + 60 * i)
    core.append(small('faralda', 175 * math.cos(a), 175 * math.sin(a), fx))
for i in range(6): link(core[i], core[(i + 1) % 6])
for c in core: link('start_arcanist', c)   # six exits, one into every region
CORE_TOP, CORE_SHOCK, CORE_WAR, CORE_BOT, CORE_RAN, CORE_FIRE = core

# ====================================================================== Ranger (bottom left): six different exits
RX, RY = -780, 540
add('start_ranger', 'start', 'Ranger', 'faendal', RX, RY, dict(bow_inc=10, stamina=10), elem='phys')
r_ne = small('faendal', RX + 175, RY - 120, dict(bow_inc=6, elem_inc=4))             # towards the centre
r_n = small('faendal', RX - 20, RY - 210, dict(bow_inc=6, life=8))                    # towards the hunter cluster
r_w = small('faendal', RX - 210, RY - 40, dict(stamina=10, move=2))                   # towards fleet foot
r_sw = small('faendal', RX - 150, RY + 160, dict(bow_speed=4))                        # towards quick draw
r_s = small('faendal', RX + 30, RY + 215, dict(bow_inc=6, armor=15))                  # towards the arrow wheel
r_e = small('faendal', RX + 215, RY + 60, dict(life=12))                              # towards the weapon master
for x in (r_ne, r_n, r_w, r_sw, r_s, r_e): link('start_ranger', x)
path(r_ne, CORE_RAN, [dict(bow_inc=5, magicka=8), HP], 'faendal')

hunter = cluster(-820, 50, 125, [dict(bow_inc=8), dict(crit_inc=12), dict(bow_inc=5, crit_inc=8), dict(crit_inc=12)],
                 ('bow_eagle', 'Eagle Eye', dict(bow_inc=15, crit_inc=20)), 'aela', a0=100)
path(r_n, near(hunter, RX, RY), [ST], 'faendal')
fleet = cluster(-1180, 330, 115, [dict(move=2), dict(stamina_regen=10), dict(stamina=12), dict(move=2, stamina_regen=6)],
                ('fleet_foot', 'Fleet Foot', dict(move=6, stamina_regen=25)), 'faendal', a0=20)
link(r_w, near(fleet, RX, RY))
ambush = cluster(-1190, -50, 115, [dict(sneak_inc=15), dict(bow_inc=6), dict(sneak_inc=15), dict(sneak_inc=10, bow_inc=4)],
                 ('bow_ambush', 'Ambush', dict(sneak_inc=50, bow_inc=10)), 'niruin', a0=90)
link(near(fleet, -1190, -50), near(ambush, -1180, 330))
link(near(ambush, -820, 50), near(hunter, -1190, -50))
quick = cluster(-1120, 820, 115, [dict(bow_speed=4), dict(bow_inc=6), dict(bow_speed=4), dict(bow_speed=3, bow_inc=4)],
                ('bow_quick', 'Quick Draw', dict(bow_speed=12, bow_inc=10)), 'aela', a0=-60)
link(r_sw, near(quick, RX, RY))
calm = cluster(-860, 1080, 105, [dict(bow_inc=8), dict(crit_inc=10), dict(bow_inc=8)],
               ('bow_calm', 'Steady Breath', dict(bow_inc=20)), 'aela', a0=180)
link(near(quick, -860, 1080), near(calm, -1120, 820))
add('bow_split', 'notable', 'Split Arrow', 'niruin', -1300, 1060, dict(chain_bow=1))
path(near(quick, -1300, 1060), 'bow_split', [dict(bow_inc=6)], 'niruin')
add('ks_pointblank', 'keystone', 'Point Blank', 'niruin', -1180, 1290, dict(ks_pointblank=1), minLevel=25, elem='phys')
path('bow_split', 'ks_pointblank', [dict(bow_inc=8)], 'niruin')
link(near(calm, -1180, 1290), 'ks_pointblank')
# arrow wheel: three conversions to choose from
wheel = cluster(-560, 1010, 120, [dict(bow_inc=6), dict(elem_inc=6), dict(bow_inc=6), dict(elem_inc=6)],
                ('bow_conv_frost', 'Frost Tips', dict(conv_bow_frost=30), {'elem': 'frost'}), 'aela', a0=170)
add('bow_conv_fire', 'notable', 'Ember Tips', 'aela', -760, 1240, dict(conv_bow_fire=30), elem='fire')
add('bow_conv_shock', 'notable', 'Spark Tips', 'aela', -380, 1240, dict(conv_bow_shock=30), elem='shock')
link(wheel[0], 'bow_conv_fire'); link(wheel[-1], 'bow_conv_shock')
link(r_s, near(wheel, RX, RY))

# ====================================================================== Warrior (bottom right): six exits
WX, WY = 780, 540
add('start_warrior', 'start', 'Warrior', 'vilkas', WX, WY, dict(melee2h_inc=10, life=15), elem='phys')
w_nw = small('vilkas', WX - 175, WY - 120, dict(melee_inc=6, life=8))
w_n = small('vilkas', WX + 20, WY - 210, dict(melee2h_inc=6, power_inc=6))
w_e = small('vilkas', WX + 210, WY - 40, dict(armor=20, life=8))
w_se = small('vilkas', WX + 150, WY + 160, dict(power_inc=10))
w_s = small('vilkas', WX - 30, WY + 215, dict(melee_inc=6, elem_inc=4))
w_w = small('vilkas', WX - 215, WY + 60, dict(life=12))
for x in (w_nw, w_n, w_e, w_se, w_s, w_w): link('start_warrior', x)
path(w_nw, CORE_WAR, [dict(melee_inc=5, stamina=8), HP], 'vilkas')
berserk = cluster(830, 60, 125, [dict(melee2h_inc=8), dict(power_inc=10), dict(melee2h_inc=8), dict(life_on_hit=2)],
                  ('m_berserk', 'Berserker', dict(melee2h_inc=20, power_inc=15)), 'vilkas', a0=80)
path(w_n, near(berserk, WX, WY), [HP], 'vilkas')
iron = cluster(1190, 350, 115, [dict(armor=25), dict(life=12), dict(life_regen=15), dict(armor=15, life=8)],
               ('m_unbreakable', 'Unbreakable', dict(armor=80, life=40)), 'burguk', a0=160)
link(w_e, near(iron, WX, WY))
heavy = cluster(1120, 830, 115, [dict(power_inc=10), dict(power_ailment=15), dict(power_inc=10), dict(power_ailment=10, power_inc=5)],
                ('m_heavy', 'Heavy Blow', dict(power_ailment=50, power_inc=10)), 'burguk', a0=-120)
link(w_se, near(heavy, WX, WY))
blood = cluster(870, 1090, 105, [dict(life_on_hit=2), dict(stamina_on_hit=2), dict(life_on_hit=2)],
                ('m_bloodlust', 'Bloodlust', dict(life_on_hit=6, stamina_on_hit=6)), 'vilkas', a0=0)
link(near(heavy, 870, 1090), near(blood, 1120, 830))
mwheel = cluster(560, 1010, 120, [dict(melee_inc=6), dict(elem_inc=6), dict(melee_inc=6), dict(elem_inc=6)],
                 ('m_conv_frost', 'Frost Blade', dict(conv_melee_frost=30), {'elem': 'frost'}), 'torbjorn', a0=10)
add('m_conv_shock', 'notable', 'Spark Blade', 'torbjorn', 760, 1240, dict(conv_melee_shock=30), elem='shock')
add('m_conv_fire', 'notable', 'Ember Blade', 'torbjorn', 380, 1240, dict(conv_melee_fire=30), elem='fire')
link(mwheel[0], 'm_conv_shock'); link(near(mwheel, 380, 1240), 'm_conv_fire')   # nearest ring passive: the line must not cross Frost Blade
link(w_s, near(mwheel, WX, WY))

# ====================================================================== Duelist (right)
DX, DY = 1160, -230
add('start_duelist', 'start', 'Duelist', 'athis', DX, DY, dict(melee1h_inc=10, stamina=10), elem='phys')
d_w = small('athis', DX - 200, DY + 40, dict(melee1h_inc=6, elem_inc=4))
d_s = small('athis', DX - 70, DY + 190, dict(melee1h_inc=6, life=8))
d_n = small('athis', DX - 30, DY - 200, dict(melee1h_inc=6, stamina_on_hit=1))
d_e = small('athis', DX + 160, DY + 110, dict(crit_inc=12))
for x in (d_w, d_s, d_n, d_e): link('start_duelist', x)
path(d_w, CORE_SHOCK, [dict(melee_inc=5, magicka=8), ST, HP], 'athis', bend=-40)
link(d_s, near(berserk, DX, DY))
prec = cluster(1290, 70, 100, [dict(crit_inc=12), dict(melee1h_inc=6), dict(crit_inc=12)],
               ('m_precision', 'Deadly Precision', dict(crit_inc=35, melee1h_inc=10)), 'athis', a0=-90)
link(d_e, near(prec, DX, DY))
link(near(prec, 1190, 350), near(iron, 1290, 70))
dance = cluster(1220, -560, 115, [dict(melee1h_inc=8), dict(stamina_on_hit=2), dict(melee1h_inc=8), dict(move=2)],
                ('m_dance', 'Blade Dance', dict(melee1h_inc=20, stamina_on_hit=4)), 'athis', a0=100)
link(d_n, near(dance, DX, DY))
add('m_edge', 'notable', 'Elemental Edge', 'burguk', 1260, -900, dict(extra_as_conv=15), elem='phys')
path(near(dance, 1260, -900), 'm_edge', [dict(melee_inc=5, elem_inc=5)], 'burguk')


# ====================================================================== the three elements (top)
def element(key, word, tr, perks, hub_xy, entry, first, second, far, keystone, res_key):
    inc = f'{key}_inc'
    hub = small(tr, hub_xy[0], hub_xy[1], {inc: 6, res_key: 6})
    ids = path(entry, hub, [{inc: 6} for _ in range(3)], tr)
    for i, nid in enumerate(ids):  # the three spell perks of the element sit on the way in
        N[nid]['perk'] = hex(perks[i]); N[nid]['name'] = f'{word} Lore {"I" * (i + 1)}'
        N[nid]['desc'] = text_of(N[nid]['fx']) + f'. {word} spells are 10% stronger'
    c1 = cluster(*first[0], 115, first[1], first[2], tr, a0=first[3])
    link(hub, near(c1, *hub_xy))
    c2 = cluster(*second[0], 115, second[1], second[2], tr, a0=second[3])
    link(hub, near(c2, *hub_xy))
    fid = add(far[0], 'notable', far[1], tr, far[2], far[3], far[4], elem=key)
    path(near(c1, far[2], far[3]), fid, [{inc: 5}, {res_key: 8}], tr)
    kid = add(keystone[0], 'keystone', keystone[1], 'faralda', keystone[2], keystone[3], {keystone[0]: 1}, minLevel=25, elem=key)
    path(fid, kid, [{'elem_inc': 6}], 'faralda')
    return hub, c1, c2


f_hub, f_c1, f_c2 = element(
    'fire', 'Fire', 'sybille', (0x901, 0x902, 0x903), (-470, -390), CORE_FIRE,
    ((-800, -470), [dict(burn_duration=15), dict(fire_inc=8), dict(ailment_eff=8), dict(burn_duration=15)],
     ('fire_smoulder', 'Smoulder', dict(burn_duration=50, ailment_eff=10), {'elem': 'fire'}), 120),
    ((-540, -770), [dict(inc_vs_burning=10), dict(fire_inc=8), dict(inc_vs_burning=10)],
     ('fire_pyre', 'Pyre', dict(inc_vs_burning=25, fire_inc=10), {'elem': 'fire'}), 180),
    ('fire_heart', 'Heart of Flame', -1060, -760, dict(fire_inc=20, elem_inc=5)),
    ('ks_avatar', 'Avatar of Fire', -1180, -1080), 'res_fire')
add('fire_blaze', 'notable', 'Conflagration', 'sybille', -760, -930, dict(burn_explode=10), elem='fire')
path(near(f_c1, -760, -930), 'fire_blaze', [dict(fire_inc=6)], 'sybille')

i_hub, i_c1, i_c2 = element(
    'frost', 'Frost', 'wuunferth', (0x904, 0x905, 0x906), (0, -480), CORE_TOP,
    ((-230, -770), [dict(freeze_build=15), dict(frost_inc=8), dict(freeze_build=15)],
     ('frost_hand', 'Icy Hand', dict(freeze_build=50), {'elem': 'frost'}), 200),
    ((230, -770), [dict(inc_vs_chilled=10), dict(frost_inc=8), dict(inc_vs_chilled=10)],
     ('frost_snap', 'Cold Snap', dict(inc_vs_chilled=25, frost_inc=10), {'elem': 'frost'}), -20),
    ('frost_heart', "Winter's Heart", -170, -1090, dict(frost_inc=20, elem_inc=5)),
    ('ks_equilibrium', 'Elemental Equilibrium', 0, -1310), 'res_frost')
add('frost_shatter', 'notable', 'Shatter', 'wuunferth', 170, -1020, dict(shatter=30, frost_inc=10), elem='frost')
path(near(i_c2, 170, -1020), 'frost_shatter', [dict(frost_inc=6)], 'wuunferth')
link('frost_shatter', 'frost_heart')

s_hub, s_c1, s_c2 = element(
    'shock', 'Shock', 'calcelmo', (0x907, 0x908, 0x909), (470, -390), CORE_SHOCK,
    ((780, -560), [dict(shock_max=5), dict(shock_inc=8), dict(ailment_eff=8), dict(shock_max=5)],
     ('shock_surge', 'Overcharge', dict(shock_max=30, shock_inc=10), {'elem': 'shock'}), 60),
    ((540, -770), [dict(inc_vs_shocked=10), dict(shock_inc=8), dict(inc_vs_shocked=10)],
     ('shock_conductor', 'Conductor', dict(inc_vs_shocked=25, shock_inc=10), {'elem': 'shock'}), 0),
    ('shock_heart', 'Storm Heart', 950, -880, dict(shock_inc=20, elem_inc=5)),
    ('ks_overload', 'Overload', 1000, -1180), 'res_shock')
add('shock_chain', 'notable', 'Chain Lightning', 'calcelmo', 600, -1060, dict(chain_shock=1), elem='shock')
path(near(s_c2, 640, -980), 'shock_chain', [dict(shock_inc=6)], 'calcelmo')
link('m_edge', 'shock_heart')

# bridges between the elements and from the elements to the classes
link(near(f_c2, -230, -770), near(i_c1, -540, -770))
link(near(i_c2, 540, -770), near(s_c2, 230, -770))
hide = cluster(-1000, -200, 105, [dict(life=12), dict(res_fire=8), dict(res_all=4)],
               ('hunters_hide', "Hunter's Hide", dict(life=35, res_all=10)), 'aela', a0=0)
link(near(hide, -820, 50), near(hunter, -1000, -200))
link(near(hide, -800, -470), near(f_c1, -1000, -200))
link(near(hide, -1190, -50), near(ambush, -1000, -200))
add('soulcore_res', 'notable', 'Core Resonance', 'calcelmo', 920, -330, dict(soulcore_power=15), requires='soulcore', elem='shock')
link('soulcore_res', near(s_c1, 920, -330)); path('soulcore_res', 'start_duelist', [dict(magicka=12)], 'calcelmo')

# ====================================================================== bottom: Iron Will, Weapon Master, Elemental Conflux
will = cluster(0, 470, 115, [dict(armor=20), dict(res_all=4), dict(life=12), dict(res_all=4), dict(armor=20)],
               ('iron_will', 'Iron Will', dict(res_all=10, armor=50)), 'faralda', a0=-30)
link(CORE_BOT, near(will, 0, 175))
add('weapon_master', 'notable', 'Weapon Master', 'faralda', 0, 860, dict(bow_inc=10, melee_inc=10, life=20), elem='phys')
path(near(will, 0, 860), 'weapon_master', [ST], 'faralda')
path(r_e, 'weapon_master', [HP, dict(bow_inc=4, melee_inc=4), ST], 'faendal', bend=40)
path(w_w, 'weapon_master', [HP, dict(bow_inc=4, melee_inc=4), ST], 'vilkas', bend=-40)
add('conflux', 'notable', 'Elemental Conflux', 'faralda', 0, 1250, dict(elem_inc=15, ailment_eff=15))
path('bow_conv_shock', 'conflux', [dict(elem_inc=5)], 'faralda')
path('m_conv_fire', 'conflux', [dict(elem_inc=5)], 'faralda')
path('weapon_master', 'conflux', [dict(elem_inc=4, life=6)], 'faralda')

# ====================================================================== 1.1: Falion (Morthal) - Decay, between the fire and frost tracks
decay = cluster(-390, -1060, 120, [dict(ailment_eff=6), dict(burn_duration=8), dict(ailment_eff=6), dict(burn_duration=8), dict(ailment_eff=6)],
                ('exp_deep', 'Deep Wounds', dict(expose_eff=50), {'elem': 'phys', 'icon': 'frost_shatter'}), 'falion', a0=-200)
link(near(decay, -540, -770), near(f_c2, -390, -1060))
link(near(decay, -230, -770), near(i_c1, -390, -1060))
for nid, nm, key, xy, ic in (('exp_fire', 'Searing Mark', 'fire', (-640, -1180), 'fire_pyre'),
                             ('exp_frost', 'Frost Mark', 'frost', (-330, -1300), 'frost_snap'),
                             ('exp_shock', 'Storm Mark', 'shock', (390, -1300), 'shock_conductor')):
    add(nid, 'notable', nm, 'falion', *xy, {f'expose_{key}': 1}, elem=key, icon=ic)
path(near(decay, -640, -1180), 'exp_fire', [dict(burn_duration=8)], 'falion')
path(near(decay, -330, -1300), 'exp_frost', [dict(ailment_eff=6)], 'falion')
path('frost_shatter', 'exp_shock', [dict(ailment_eff=6), dict(shock_inc=6)], 'falion', bend=-60)
add('fal_curse', 'notable', 'Lingering Malice', 'falion', -560, -1380, dict(ailment_dur_exposed=25), elem='phys', icon='fire_smoulder')
link('fal_curse', 'exp_fire'); path('fal_curse', 'exp_frost', [dict(ailment_eff=6)], 'falion')

# ====================================================================== 1.1: Niruin - Forked Flight
add('bow_fork', 'notable', 'Forked Flight', 'niruin', -1500, 1420, dict(fork_bow=1), elem='phys', icon='bow_split')
path('bow_split', 'bow_fork', [dict(bow_inc=6), dict(bow_inc=6)], 'niruin', bend=50)
path('ks_pointblank', 'bow_fork', [dict(bow_inc=6), dict(bow_inc=6)], 'niruin', bend=-30)

# ====================================================================== 1.1: Brina Merilis (Dawnstar) - Shield Wall, between Weapon Master and Elemental Conflux
wall = cluster(300, 1480, 110, [dict(life=12), dict(armor=20), dict(block_inc=6), dict(armor=20), dict(life=12), dict(block_inc=6)],
               ('shield_wall', 'Shield Wall', dict(block_inc=20, armor=40), {'elem': 'def', 'icon': 'iron_will'}), 'brina', a0=180, closed=True)
link(near(wall, 380, 1240), 'm_conv_fire')
link(near(wall, 0, 1250), 'conflux')

# ====================================================================== write + check
nodes = [N[i] for i in ORDER]
for n in nodes:
    if not n['desc'] or not n['name']: raise SystemExit('no text: ' + n['id'])
out = {
    '_comment': 'Paths of the Elements - passive tree, generated by tools/gen_tree.py (do not edit by hand). x/y: position (centre 0/0). fx: values for the DLL. perk: local FormID in Pfade.esp. trainer: who teaches the node. icon: file in view/Pfade/icons. elem: colour group.',
    'version': 3,
    'trainers': [dict(id=a, name=b, npc=c, place=d, classes=e) for a, b, c, d, e in TRAINERS],
    'classes': [dict(id=a, name=b, start=c, desc=d) for a, b, c, d in CLASSES],
    'nodes': nodes,
}
ids = set(N)
for n in nodes:
    for l in n['links']:
        assert l in ids and n['id'] in N[l]['links'], (n['id'], l)
    for k in n['fx']:
        assert k in STAT or k in KEYSTONE_TXT, (n['id'], k)


def bfs(start):
    d, todo = {start: 0}, [start]
    while todo:
        c = todo.pop(0)
        for l in N[c]['links']:
            if l not in d: d[l] = d[c] + 1; todo.append(l)
    return d


for _, _, start, _ in CLASSES:
    d = bfs(start)
    assert set(d) == ids, (start, ids - set(d))
    notables7 = sum(1 for i in d if d[i] <= 7 and N[i]['type'] == 'notable')
    print(f'{start:15} exits {len(N[start]["links"])}  notables within 7 points: {notables7:2}  farthest {max(d.values())}')
R = {'small': 34, 'notable': 50, 'keystone': 64, 'start': 76}
close = [(a['id'], b['id'], round(math.hypot(a['x'] - b['x'], a['y'] - b['y'])))
         for i, a in enumerate(nodes) for b in nodes[i + 1:] if math.hypot(a['x'] - b['x'], a['y'] - b['y']) < (R[a['type']] + R[b['type']]) / 1.35 + 8]
OUT.write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding='utf-8')
cnt = {}
for n in nodes: cnt[n['type']] = cnt.get(n['type'], 0) + 1
print('nodes', len(nodes), cnt, '| icons', len({n["icon"] for n in nodes}), '| distinct passive names', len({n['name'] for n in nodes if n['type'] == 'small'}))
print('too close:', close)
xs = [n['x'] for n in nodes]; ys = [n['y'] for n in nodes]
print('extent x', min(xs), max(xs), 'y', min(ys), max(ys))
