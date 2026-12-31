Paths of the Elements 1.1.0
Copyright (C) 2026 LencevioX
===========================

Class builds like Path of Exile for Skyrim SE / AE: bows and melee with fire, frost and shock, a big passive tree,
and trainers who teach it, like in Gothic.

Learning from trainers
- You get one path point per level above 1. This works on running saves too.
- You spend the points at trainers. Each trainer teaches his own part of the tree. Talk to him: "Teach me your path."
  Faendal (Riverwood), Aela, Vilkas, Athis (Whiterun), Niruin (Riften), Torbjorn, Wuunferth (Windhelm),
  Sybille Stentor (Solitude), Calcelmo (Markarth), Faralda (Winterhold), Burguk (Dushnikh Yal),
  Falion (Morthal), Brina Merilis (Dawnstar)
- Learning a passive costs one path point and gold (more the farther it is from your class start). Notables cost
  twice as much, keystones 2000 gold. Forgetting costs half, changing class 5000 gold.
- With the lesser power "Contemplate the Paths" you can look at your tree at any time.
- If a trainer dies, a living trainer of your class teaches his passives (marked "dead" in the tree).

Controls in the tree
- Mouse: drag, wheel, click to select, click again to learn.
- Keyboard: arrows move, Enter learns, F forgets, C chooses or changes the class (press twice to change), Esc closes.
- Controller: D-pad or left stick move, A learns, X forgets, Y class (press twice to change), B closes.

Visuals
- With a conversion the element gathers at your drawn bow and the arrow flies with an elemental trail (own effect meshes).
  "Weapon glow and arrow trails" on the MCM page (or bVisuals = 0 in Data\MCM\Config\Pfade\settings.ini) switches this off.

What the tree does
- About 215 passives: four class starts with up to six exits each, clusters with notables, four keystones.
- Damage: bow, one-handed, two-handed, power attacks, sneak attacks, critical hits, the three elements.
- Defence: health, stamina, magicka, armour, resistances, regeneration, movement speed, health and stamina on hit.
- Conversion: part of the physical damage of bow and weapon becomes fire, frost or shock.
- Ailments: fire sets Burning (damage over time). Frost Chills (slows) and builds up Freeze until the target is frozen.
  Shock makes the target take more damage. This works with ordinary spells too.
- Exposure (Falion): your first hit of an element marks the enemy, and for 6 seconds that element hurts it more.
- Forked Flight (Niruin): elemental arrows also strike the two nearest other enemies (half the elemental damage).
- Shield Wall (Brina Merilis): blocking lets fewer blows through.
- Keystones: Point Blank, Overload (no critical damage bonuses in return), Elemental Equilibrium, Avatar of Fire.
- Marvellite Soulcore (Blades or Bows) is not needed. If installed, it unlocks a passive of its own.

Requirements
- Skyrim SE 1.5.97 or AE 1.6.x (not VR, not the 1.7 beta), one download for both
- SKSE64, Address Library for SKSE Plugins
- Prisma UI or Magelight UI (one of the two)
- Optional: MCM Helper (settings page), Polyglot (switch the language in game), Mod Atlas (in-game guide:
  SKSE\Plugins\SkyrimTutorials\Packs\lenceviox-paths-of-the-elements.json)

Translations
- German is included. With Polyglot - In-Game Translation Framework installed (optional), the tree window, messages
  and the names of the effects and the power switch language live (F1 > Polyglot, or Automatic = your game language).
  Without Polyglot everything stays English. The trainer's spoken answer stays English.
- Translators: SKSE\Plugins\Polyglot\Pfade\<LANGUAGE>.json, a flat object {"English text": "translation"}.
  An English template with every text (TRANSLATION_TEMPLATE.txt) and a check script are in the source repository.
  Keep {0}, {1} as they are.

Uninstalling
- Health, armour, resistances etc. from the tree stay on your character if you remove the mod mid-game.
  Change your class at a trainer first (or forget the passives), save, then remove the mod.

Settings
- MCM page (with MCM Helper, also shown in MCM Replacer): damage bonuses of the tree, trainer prices, strength of
  Burning, Chill, Freeze and Shock, weapon glow and conversion on/off. Changes count as soon as you close the page
  (the last two after a restart). Without MCM: Data\MCM\Config\Pfade\settings.ini.
- More details (UI host, ailment fine-tuning): SKSE\Plugins\Pfade.ini
Log: Documents\My Games\Skyrim Special Edition\SKSE\Pfade.log

License
Paths of the Elements is free software: you can redistribute it and/or modify it under the terms of the GNU General
Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option)
any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied
warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with this program (LICENSE.txt, in the
download SKSE\Plugins\Pfade\LICENSE.txt). If not, see https://www.gnu.org/licenses/gpl-3.0.html

Pfade.dll is built with CommonLibSSE-NG (GPL-3.0), https://github.com/alandtse/CommonLibSSE-NG
It contains the Magelight UI API header by Severause (MIT License, SKSE\Plugins\Pfade\MagelightUI_LICENSE.txt),
the Prisma UI API header and the Polyglot API header (MIT License).
Complete source code: https://github.com/IvarsLegacy/PathsOfTheElements
Third-party mods and frameworks keep their own licenses and terms.
