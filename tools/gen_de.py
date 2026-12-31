"""Builds SKSE/Plugins/Polyglot/Pfade/GERMAN.json (German for Polyglot) and TRANSLATION_TEMPLATE.txt next to it.

    python -I tools/gen_de.py      writes the file and fails if a text of the mod has no German yet

Fixed texts (interface, names, messages) are in FIX. The passive descriptions are built from clauses joined by ". ";
each clause is translated by the rules in RULES, so a changed number in gen_tree.py needs no new entry here.
Names follow the German Skyrim (Weißlauf, Rifton, Einsamkeit ...)."""
import json, re, subprocess, sys
from pathlib import Path

P = Path(__file__).resolve().parent.parent
OUT = P / 'SKSE' / 'Plugins' / 'Polyglot' / 'Pfade' / 'GERMAN.json'
sys.stdout.reconfigure(encoding='utf-8')

FIX = {
    # interface
    'Paths of the Elements': 'Pfade der Elemente', 'Class': 'Klasse', 'Path points': 'Pfadpunkte', 'Gold': 'Gold',
    '{0} free / {1}': '{0} frei / {1}', 'Trainer': 'Lehrer', 'Viewing only: you learn at a trainer': 'Nur ansehen: Lernen kannst du bei einem Lehrer',
    'You follow no path yet. Choose a class to begin.': 'Du folgst noch keinem Pfad. Wähle eine Klasse, um zu beginnen.',
    'Your class': 'Deine Klasse', 'Change (everything is lost, {0} gold)': 'Wechseln (alles geht verloren, {0} Gold)',
    'Choose this path': 'Diesen Pfad wählen', '(dead)': '(tot)', 'Cost': 'Kosten', '1 path point, {0} gold': '1 Pfadpunkt, {0} Gold',
    'Requires level': 'Benötigt Stufe', 'Requires': 'Benötigt', 'Status': 'Status', 'learned': 'gelernt', 'can be learned': 'kann gelernt werden',
    'locked': 'gesperrt', 'Forget ({0} gold)': 'Vergessen ({0} Gold)', 'Learned': 'Gelernt', 'Learn': 'Lernen', 'Learn only at a trainer': 'Lernen nur bei einem Lehrer',
    'Drag': 'Ziehen', 'move map': 'Karte bewegen', 'Wheel': 'Mausrad', 'zoom': 'zoomen', 'Click': 'Klick', 'select, click again to learn': 'auswählen, noch einmal: lernen',
    'Arrows / D-pad / stick': 'Pfeile / Steuerkreuz / Stick', 'move': 'bewegen', 'Enter / A': 'Enter / A', 'learn': 'lernen',
    'F / X': 'F / X', 'forget': 'vergessen', 'C / Y': 'C / Y', 'class': 'Klasse', 'Esc / B': 'Esc / B', 'close': 'schließen', 'none': 'keine',
    'Class start': 'Klassenstart', 'Passive': 'Passiv', 'Notable passive': 'Bedeutendes Passiv', 'Keystone': 'Schlussstein',
    'Fire': 'Feuer', 'Frost': 'Frost', 'Shock': 'Schock', 'Weapon': 'Waffe', 'Defence': 'Verteidigung',
    # messages
    'Change to {0}? Everything learned is lost and it costs {1} gold. Press again to confirm.':
        'Zu {0} wechseln? Alles Gelernte geht verloren, und es kostet {1} Gold. Zum Bestätigen noch einmal drücken.',
    '{0} is dead. A living trainer of your class teaches this now.': '{0} ist tot. Jetzt lehrt das ein lebender Lehrer deiner Klasse.',
    '{0} ({1}) teaches this.': '{0} ({1}) lehrt das.', 'Requires level {0}.': 'Benötigt Stufe {0}.', 'Not enough gold ({0}).': 'Nicht genug Gold ({0}).',
    'Only {0} can make you forget this.': 'Nur {0} kann dich das vergessen lassen.', '{0} does not teach this class.': '{0} lehrt diese Klasse nicht.',
    'Changing class costs {0} gold.': 'Ein Klassenwechsel kostet {0} Gold.', 'Choose a class first.': 'Wähle zuerst eine Klasse.',
    'Already learned.': 'Schon gelernt.', 'Starting points come with the class.': 'Startpunkte gehören zur Klasse.',
    'Not connected to your tree.': 'Nicht mit deinem Baum verbunden.', 'Needs Marvellite Soulcore.': 'Braucht Marvellite Soulcore.',
    'No free path points.': 'Keine freien Pfadpunkte.', 'Not enough gold.': 'Nicht genug Gold.', 'Not learned.': 'Nicht gelernt.',
    'You only lose the starting point by changing class.': 'Den Startpunkt verlierst du nur durch einen Klassenwechsel.',
    'Other nodes depend on it. Forget the outer ones first.': 'Andere Knoten hängen daran. Vergiss zuerst die äußeren.',
    'That is already your class.': 'Das ist schon deine Klasse.', 'Nobody teaches this.': 'Das lehrt niemand.', 'Nobody here can do that.': 'Das kann hier niemand.',
    'Paths: the tree needs Prisma UI or Magelight UI.': 'Pfade: Der Baum braucht Prisma UI oder Magelight UI.',
    'Paths: the tree is still loading.': 'Pfade: Der Baum lädt noch.',
    # classes
    'Ranger': 'Waldläufer', 'Warrior': 'Krieger', 'Duelist': 'Duellant', 'Arcane Archer': 'Arkaner Bogenschütze',
    'Bows. Elemental arrows from any bow, quick on their feet.': 'Bögen. Elementarpfeile aus jedem Bogen, schnell auf den Beinen.',
    'Two-handed weapons, heavy armour, elemental power attacks.': 'Zweihandwaffen, schwere Rüstung, Kraftangriffe mit Elementen.',
    'One-handed weapons, precise and relentless. With Soulcore Blades a spellblade.': 'Einhandwaffen, präzise und unerbittlich. Mit Soulcore-Klingen eine Zauberklinge.',
    'Bow and the three elements. With Soulcore Bows spells through the bow.': 'Bogen und die drei Elemente. Mit Soulcore-Bögen Zauber durch den Bogen.',
    # trainers and places (German Skyrim)
    # 1.1
    'Falion': 'Falion', 'Morthal': 'Morthal', 'Brina Merilis': 'Brina Merilis', 'Dawnstar': 'Dämmerstern',
    'Increased Damage with Critical Hits no longer applies to you': 'Mehr Schaden bei kritischen Treffern wirkt bei dir nicht mehr',
    'Deep Wounds': 'Tiefe Wunden', 'Searing Mark': 'Glutmal', 'Frost Mark': 'Frostmal', 'Storm Mark': 'Sturmmal',
    'Lingering Malice': 'Anhaltende Bosheit', 'Forked Flight': 'Gegabelter Flug', 'Block': 'Blocken', 'Shield Wall': 'Schildwall',
    'Your first Fire Hit on an Enemy Exposes it to Fire: -20% Fire Resistance for 6 seconds': 'Dein erster Feuertreffer an einem Gegner entblößt ihn: −20 % Feuerresistenz für 6 Sekunden',
    'Your first Frost Hit on an Enemy Exposes it to Frost: -20% Frost Resistance for 6 seconds': 'Dein erster Frosttreffer an einem Gegner entblößt ihn: −20 % Frostresistenz für 6 Sekunden',
    'Your first Shock Hit on an Enemy Exposes it to Shock: -20% Shock Resistance for 6 seconds': 'Dein erster Schocktreffer an einem Gegner entblößt ihn: −20 % Schockresistenz für 6 Sekunden',
    'Elemental Bow Hits fork to two more Enemies within 8 m (50% of the Elemental Damage), once per Arrow': 'Elementare Bogentreffer gabeln sich auf zwei weitere Gegner im Umkreis von 8 m (50 % des Elementarschadens), einmal je Pfeil',
    'Faendal': 'Faendal', 'Aela the Huntress': 'Aela die Jägerin', 'Vilkas': 'Vilkas', 'Athis': 'Athis', 'Niruin': 'Niruin',
    'Torbjorn Shatter-Shield': 'Torbjorn Splitterschild', 'Wuunferth the Unliving': 'Wuunferth der Untote', 'Sybille Stentor': 'Sybille Stentor',
    'Calcelmo': 'Calcelmo', 'Faralda': 'Faralda', 'Burguk': 'Burguk',
    'Riverwood': 'Flusswald', 'Whiterun': 'Weißlauf', 'Riften': 'Rifton', 'Windhelm': 'Windhelm', 'Solitude': 'Einsamkeit',
    'Markarth': 'Markarth', 'Winterhold': 'Winterfeste', 'Dushnikh Yal': 'Dushnikh Yal',
    # forms in Pfade.esp
    'Burning': 'Brennend', 'Chilled': 'Unterkühlt', 'Frozen': 'Erstarrt', 'Shocked': 'Geschockt',
    'Burns, taking health every second.': 'Brennt und verliert jede Sekunde Gesundheit.', 'Slowed.': 'Verlangsamt.',
    'Takes more elemental damage.': 'Erleidet mehr Elementarschaden.',
    'Shows your passive tree. You can only learn at a trainer.': 'Zeigt deinen passiven Baum. Lernen kannst du nur bei einem Lehrer.',
    'Contemplate the Paths': 'Die Pfade bedenken', 'Teach me your path.': 'Lehre mich deinen Pfad.',
    # passive names
    'Elemental Damage and Magicka': 'Elementarschaden und Magicka', 'Shock Damage and Bow Damage': 'Schockschaden und Bogenschaden',
    'Melee Damage and Health': 'Nahkampfschaden und Gesundheit', 'Elemental Damage and Elemental Resistances': 'Elementarschaden und Elementarresistenzen',
    'Bow Damage and Stamina': 'Bogenschaden und Ausdauer', 'Fire Damage and Bow Damage': 'Feuerschaden und Bogenschaden',
    'Bow Damage and Elemental Damage': 'Bogenschaden und Elementarschaden', 'Bow Damage and Health': 'Bogenschaden und Gesundheit',
    'Stamina and Movement Speed': 'Ausdauer und Bewegungstempo', 'Draw Speed': 'Spanntempo', 'Bow Damage and Armour': 'Bogenschaden und Rüstung',
    'Health': 'Gesundheit', 'Bow Damage and Magicka': 'Bogenschaden und Magicka', 'Bow Damage': 'Bogenschaden', 'Critical Damage': 'Kritischer Schaden',
    'Bow Damage and Critical Damage': 'Bogenschaden und kritischer Schaden', 'Eagle Eye': 'Adlerauge', 'Stamina': 'Ausdauer',
    'Movement Speed': 'Bewegungstempo', 'Stamina Regeneration': 'Ausdauerregeneration',
    'Movement Speed and Stamina Regeneration': 'Bewegungstempo und Ausdauerregeneration', 'Fleet Foot': 'Flinker Fuß',
    'Sneak Attacks': 'Schleichangriffe', 'Sneak Attacks and Bow Damage': 'Schleichangriffe und Bogenschaden', 'Ambush': 'Hinterhalt',
    'Draw Speed and Bow Damage': 'Spanntempo und Bogenschaden', 'Quick Draw': 'Schneller Griff', 'Steady Breath': 'Ruhiger Atem',
    'Split Arrow': 'Gespaltener Pfeil', 'Point Blank': 'Aus nächster Nähe', 'Elemental Damage': 'Elementarschaden',
    'Frost Tips': 'Frostspitzen', 'Ember Tips': 'Glutspitzen', 'Spark Tips': 'Funkenspitzen',
    'Two-Handed Damage and Power Attacks': 'Zweihandschaden und Kraftangriffe', 'Armour and Health': 'Rüstung und Gesundheit',
    'Power Attacks': 'Kraftangriffe', 'Melee Damage and Elemental Damage': 'Nahkampfschaden und Elementarschaden',
    'Melee Damage and Stamina': 'Nahkampfschaden und Ausdauer', 'Two-Handed Damage': 'Zweihandschaden', 'Health on Hit': 'Gesundheit pro Treffer',
    'Berserker': 'Berserker', 'Armour': 'Rüstung', 'Health Regeneration': 'Gesundheitsregeneration', 'Unbreakable': 'Unbeugsam',
    'Power Attack Ailments': 'Zustände durch Kraftangriffe', 'Power Attack Ailments and Power Attacks': 'Zustände durch Kraftangriffe und Kraftangriffe',
    'Heavy Blow': 'Schwerer Schlag', 'Stamina on Hit': 'Ausdauer pro Treffer', 'Bloodlust': 'Blutdurst', 'Melee Damage': 'Nahkampfschaden',
    'Frost Blade': 'Frostklinge', 'Spark Blade': 'Funkenklinge', 'Ember Blade': 'Glutklinge',
    'One-Handed Damage and Elemental Damage': 'Einhandschaden und Elementarschaden', 'One-Handed Damage and Health': 'Einhandschaden und Gesundheit',
    'One-Handed Damage and Stamina on Hit': 'Einhandschaden und Ausdauer pro Treffer', 'Melee Damage and Magicka': 'Nahkampfschaden und Magicka',
    'One-Handed Damage': 'Einhandschaden', 'Deadly Precision': 'Tödliche Präzision', 'Blade Dance': 'Klingentanz', 'Elemental Edge': 'Elementarschneide',
    'Fire Damage and Fire Resistance': 'Feuerschaden und Feuerresistenz', 'Fire Lore I': 'Feuerkunde I', 'Fire Lore II': 'Feuerkunde II', 'Fire Lore III': 'Feuerkunde III',
    'Burning Duration': 'Brenndauer', 'Fire Damage': 'Feuerschaden', 'Ailment Effect': 'Wirkung von Zuständen', 'Smoulder': 'Schwelen',
    'Damage against Burning': 'Schaden gegen Brennende', 'Pyre': 'Scheiterhaufen', 'Heart of Flame': 'Herz der Flamme', 'Fire Resistance': 'Feuerresistenz',
    'Avatar of Fire': 'Avatar des Feuers', 'Conflagration': 'Feuersbrunst',
    'Frost Damage and Frost Resistance': 'Frostschaden und Frostresistenz', 'Frost Lore I': 'Frostkunde I', 'Frost Lore II': 'Frostkunde II', 'Frost Lore III': 'Frostkunde III',
    'Freeze Build-up': 'Aufbau von Erstarren', 'Frost Damage': 'Frostschaden', 'Icy Hand': 'Eisige Hand', 'Damage against Chilled': 'Schaden gegen Unterkühlte',
    'Cold Snap': 'Kälteeinbruch', "Winter's Heart": 'Herz des Winters', 'Frost Resistance': 'Frostresistenz', 'Elemental Equilibrium': 'Elementares Gleichgewicht',
    'Shatter': 'Zersplittern',
    'Shock Damage and Shock Resistance': 'Schockschaden und Schockresistenz', 'Shock Lore I': 'Schockkunde I', 'Shock Lore II': 'Schockkunde II', 'Shock Lore III': 'Schockkunde III',
    'Shock Effect': 'Schockwirkung', 'Shock Damage': 'Schockschaden', 'Overcharge': 'Überladung', 'Damage against Shocked': 'Schaden gegen Geschockte',
    'Conductor': 'Leiter', 'Storm Heart': 'Sturmherz', 'Shock Resistance': 'Schockresistenz', 'Overload': 'Überlastung', 'Chain Lightning': 'Kettenblitz',
    'Elemental Resistances': 'Elementarresistenzen', "Hunter's Hide": 'Jägerhaut', 'Core Resonance': 'Kernresonanz', 'Magicka': 'Magicka',
    'Iron Will': 'Eiserner Wille', 'Weapon Master': 'Waffenmeister', 'Bow Damage and Melee Damage': 'Bogenschaden und Nahkampfschaden',
    'Elemental Conflux': 'Elementarer Zusammenfluss', 'Elemental Damage and Health': 'Elementarschaden und Gesundheit',
    # descriptions that are one of a kind (keystones and special notables)
    'Bow Hits with Elemental Damage chain to one more Enemy within 8 m (50% of the Elemental Damage)':
        'Bogentreffer mit Elementarschaden springen auf einen weiteren Gegner im Umkreis von 8 m über (50 % des Elementarschadens)',
    'Up to 30% more Bow Damage within 10 m, 20% less beyond 30 m': 'Bis zu 30 % mehr Bogenschaden innerhalb von 10 m, 20 % weniger ab 30 m',
    'Gain 15% of Physical Melee Damage as Extra Damage of the Element your weapon converts to':
        '15 % des physischen Nahkampfschadens zusätzlich als Schaden des Elements, in das deine Waffe umwandelt',
    '50% of Shock and Frost Damage is converted to Fire. You can no longer Chill, Freeze or Shock':
        '50 % des Schock- und Frostschadens werden zu Feuer. Du kannst nicht mehr unterkühlen, erstarren lassen oder schocken',
    'Enemies that die while Burning explode for 10% of their maximum Health as Fire Damage within 4 m':
        'Gegner, die brennend sterben, explodieren und verursachen 10 % ihrer maximalen Gesundheit als Feuerschaden im Umkreis von 4 m',
    'Elemental Weapon Hits make the target take 25% more Damage from the other two Elements and 25% less from the same one for 5 seconds':
        'Waffentreffer mit einem Element lassen das Ziel 5 Sekunden lang 25 % mehr Schaden durch die beiden anderen Elemente und 25 % weniger durch dasselbe erleiden',
    'After a Critical Hit, 40% more Elemental Damage from Weapons and Arrows for 8 seconds. Increased Damage with Critical Hits no longer applies to you':
        'Nach einem kritischen Treffer 8 Sekunden lang 40 % mehr Elementarschaden durch Waffen und Pfeile. Mehr Schaden bei kritischen Treffern wirkt bei dir nicht mehr',
    'Shock Hits chain to one more Enemy within 8 m (50% of the Shock Damage)':
        'Schocktreffer springen auf einen weiteren Gegner im Umkreis von 8 m über (50 % des Schockschadens)',
    'Spells from Soulcore Bows and Blades are 15% stronger (needs Marvellite Soulcore)':
        'Zauber aus Soulcore-Bögen und -Klingen sind 15 % stärker (braucht Marvellite Soulcore)',
}

ELEM = {'Fire': 'Feuer', 'Frost': 'Frost', 'Shock': 'Schock'}
WITH = {'Bows': 'Bögen', 'Critical Hits': 'kritischen Treffern', 'Sneak Attacks': 'Schleichangriffen', 'Two-Handed Weapons': 'Zweihandwaffen',
        'One-Handed Weapons': 'Einhandwaffen', 'Power Attacks': 'Kraftangriffen'}
INC = {'Elemental Damage': 'Elementarschaden', 'Fire Damage': 'Feuerschaden', 'Frost Damage': 'Frostschaden', 'Shock Damage': 'Schockschaden',
       'Melee Damage': 'Nahkampfschaden'}
REGEN = {'Movement Speed': 'mehr Bewegungstempo', 'Stamina Regeneration': 'schnellere Ausdauerregeneration', 'Health Regeneration': 'schnellere Gesundheitsregeneration'}
MAXI = {'Health': 'maximale Gesundheit', 'Stamina': 'maximale Ausdauer', 'Magicka': 'maximale Magicka'}
AGAINST = {'Burning Enemies': 'brennende Gegner', 'Chilled or Frozen Enemies': 'unterkühlte oder erstarrte Gegner', 'Shocked Enemies': 'geschockte Gegner'}
RULES = [
    (r'(\d+)% increased Effect of Exposure', lambda m: f'{m[1]} % stärkere Entblößung'),
    (r'(\d+)% increased Block Effectiveness', lambda m: f'{m[1]} % mehr Blockwirkung'),
    (r'Burning, Chill and Shock are (\d+)% stronger on Exposed Enemies', lambda m: f'Brand, Kälte und Schock wirken an entblößten Gegnern {m[1]} % stärker'),
    (r'(\d+)% increased Damage with (.+)', lambda m: WITH.get(m[2]) and f'{m[1]} % mehr Schaden mit {WITH[m[2]]}'),
    (r'(\d+)% increased (.+ Damage)', lambda m: INC.get(m[2]) and f'{m[1]} % mehr {INC[m[2]]}'),
    (r'(\d+)% increased (Movement Speed|Stamina Regeneration|Health Regeneration)', lambda m: f'{m[1]} % {REGEN[m[2]]}'),
    (r'\+(\d+) to maximum (Health|Stamina|Magicka)', lambda m: f'+{m[1]} {MAXI[m[2]]}'),
    (r'\+(\d+) to Armour Rating', lambda m: f'+{m[1]} Rüstungswert'),
    (r'\+(\d+)% to Fire, Frost and Shock Resistance', lambda m: f'+{m[1]} % Resistenz gegen Feuer, Frost und Schock'),
    (r'\+(\d+)% to (Fire|Frost|Shock) Resistance', lambda m: f'+{m[1]} % {ELEM[m[2]]}resistenz'),
    (r'Draw Bows (\d+)% faster', lambda m: f'Bögen {m[1]} % schneller spannen'),
    (r'Gain (\d+) (Health|Stamina) per Enemy hit with Weapons', lambda m: f'{m[1]} {"Gesundheit" if m[2] == "Health" else "Ausdauer"} pro Gegner, den du mit einer Waffe triffst'),
    (r'Power Attacks build up Ailments (\d+)% faster', lambda m: f'Kraftangriffe bauen Zustände {m[1]} % schneller auf'),
    (r'(\d+)% of Physical (Bow|Melee) Damage converted to (Fire|Frost|Shock)',
     lambda m: f'{m[1]} % des physischen {"Bogenschadens" if m[2] == "Bow" else "Nahkampfschadens"} werden zu {ELEM[m[3]]}'),
    (r'(Fire|Frost|Shock) spells are (\d+)% stronger', lambda m: f'{ELEM[m[1]]}zauber sind {m[2]} % stärker'),
    (r'Burning lasts (\d+)% longer', lambda m: f'Brennen hält {m[1]} % länger an'),
    (r'(\d+)% increased Effect of Burning, Chill, Freeze and Shock', lambda m: f'{m[1]} % stärkere Wirkung von Brennen, Kälte, Erstarren und Schock'),
    (r'(\d+)% increased Damage against (.+)', lambda m: AGAINST.get(m[2]) and f'{m[1]} % mehr Schaden gegen {AGAINST[m[2]]}'),
    (r'Freeze builds up (\d+)% faster', lambda m: f'Erstarren baut sich {m[1]} % schneller auf'),
    (r'Shock increases Damage taken by up to (\d+)% instead of 20%', lambda m: f'Schock erhöht den erlittenen Schaden um bis zu {m[1]} % statt 20 %'),
    (r'Frozen Enemies take (\d+)% increased Damage from your next Hit', lambda m: f'Erstarrte Gegner erleiden durch deinen nächsten Treffer {m[1]} % mehr Schaden'),
]


def clause(c):
    for pat, f in RULES:
        m = re.fullmatch(pat, c)
        if m:
            r = f(m)
            if r: return r
    return None


def translate(k):
    if k in FIX: return FIX[k]
    parts = k.split('. ')
    out = [clause(p) for p in parts]
    return '. '.join(out) if all(out) else None


keys = subprocess.run([sys.executable, '-I', str(P / 'tools' / 'lang_keys.py')], capture_output=True, text=True, encoding='utf-8', check=True).stdout.splitlines()
table = {'_name': 'Deutsch', '_by': 'LencevioX'}
missing = []
for k in keys:
    t = translate(k)
    if t is None: missing.append(k)
    else: table[k] = t
OUT.parent.mkdir(parents=True, exist_ok=True)
OUT.write_text(json.dumps(table, ensure_ascii=False, indent=1), encoding='utf-8')
print(f'{OUT}: {len(table) - 2} of {len(keys)} texts')
TEMPLATE_HEAD = '''# Paths of the Elements - translation template (English)
#
# One text per line: English, a TAB, your translation. Only change the part after the TAB.
# Keep {0}, {1} ... exactly as they are: the mod puts numbers or names there.
# _name is the language name shown in Polyglot, _by is your name for the credits.
#
# When you're done, check and convert it:
#   python tools/check_translations.py RUSSIAN.txt --json RUSSIAN.json
# The mod reads SKSE/Plugins/Polyglot/Pfade/<LANGUAGE>.json (same format as GERMAN.json).
# You can also send the filled .txt or a .json; both are fine.
'''
(OUT.parent / 'TRANSLATION_TEMPLATE.txt').write_text(TEMPLATE_HEAD + '_name\t\n_by\t\n' + ''.join(k + '\t\n' for k in keys), encoding='utf-8', newline='\n')
for k in missing: print('  missing:', k)
sys.exit(1 if missing else 0)
