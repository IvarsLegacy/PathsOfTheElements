"""Paths of the Elements - own effect meshes for bow and arrow (1.0.2).

    python -B tools/make_fx.py      writes data/meshes/Pfade/FX/*.nif and data/textures/Pfade/FX/*.dds

Built with the effect builder of Ashen Nirn (C:\\SkyrimMods\\projects\\ARPGKern\\tools\\BodenFX\\make_body_fx.py, by the
"Poe skyrim" chat, used with permission), but with our own paths, our own textures and ONLY Skyrim's own particle systems
(ADDN forms of Skyrim.esm), so Paths needs no ADDN forms of its own and never clashes with Ashen Nirn.

  PF_Hand<El>.nif    glow, core and particles of the element; the DLL hangs it on the bow (node SHIELD) while the bow is drawn
  PF_Pfeil<El>.nif   small light core, halo and a particle trail; the DLL hangs it on the flying arrow
Loop controllers only (life='loop'); the DLL finishes the art itself.
"""
import os, sys
import numpy as np

AN = r'C:\SkyrimMods\projects\ARPGKern\tools\BodenFX'
sys.path.insert(0, AN)
import make_body_fx as M   # noqa: E402
G = M.G

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
BS = M.BS
M.OUTM = os.path.join(ROOT, 'data', 'meshes', 'Pfade', 'FX')
M.OUTT = os.path.join(ROOT, 'data', 'textures', 'Pfade', 'FX')
M.TREL = 'textures' + BS + 'Pfade' + BS + 'FX' + BS
M.TEILCHEN = True
G.TMP = os.path.join(os.environ.get('TEMP', ROOT), 'PfadeFX-tmp')

# Skyrim.esm particle systems (ADDN index): Y:\SkyrimArbeit\PoE-System\vanilla-effekte.txt
FIRE_SPARKS, FIRE_SMOKE_TRAIL, EMBERS, BOLT_FIRE = 5, 6, 7, 35
FROST_MIST, FROST_MIST_TRAIL = 14, 15
SHOCK1, SHOCK2 = 33, 72


def textures():
    N = M.N
    os.makedirs(M.OUTT, exist_ok=True)
    T = {}
    y, x = np.mgrid[0:N, 0:N] / (N - 1) * 2 - 1
    rr = np.hypot(x, y); ang = np.arctan2(y, x)
    glow = np.clip(np.exp(-(rr / 0.16) ** 2) + 0.55 * np.exp(-(rr / 0.42) ** 2) + 0.18 * np.clip(1 - rr, 0, 1) ** 2, 0, 1) * (rr < 1.0)
    T['softglow'] = M.save('PF_Schein', M.grey_rgba(glow))
    star = (M.ang_noise(ang, 14, 151) ** 3 * np.exp(-rr * 3.2) * 1.6 + M.ang_noise(ang, 40, 152) ** 4 * np.exp(-rr * 5.0)) * np.clip(1.15 - rr, 0, 1)
    T['sparkball'] = M.save('PF_Funkenball', M.grey_rgba(np.clip(np.exp(-(rr / 0.13) ** 2) + star, 0, 1) * (rr < 1.0)))
    T['fire'] = M.palette('PF_PalFeuer', [(0, (0, 0, 0)), (0.18, (120, 14, 0)), (0.42, (255, 90, 8)), (0.68, (255, 190, 60)), (1, (255, 250, 215))])
    T['frost'] = M.palette('PF_PalFrost', [(0, (0, 0, 0)), (0.25, (40, 100, 190)), (0.55, (150, 205, 255)), (0.8, (225, 242, 255)), (1, (255, 255, 255))])
    T['shock'] = M.palette('PF_PalBlitz', [(0, (0, 0, 0)), (0.2, (60, 30, 190)), (0.45, (120, 130, 255)), (0.7, (200, 215, 255)), (1, (255, 255, 255))])
    return T


def main():
    os.makedirs(G.TMP, exist_ok=True)
    T = textures()
    quad = M.quad
    hand_add = {'Feuer': [(BOLT_FIRE, (0.0, 0.0, 0.0), 0.35), (EMBERS, (0.0, 0.0, 0.0), 0.6)],
                'Frost': [(FROST_MIST, (0.0, 0.0, 0.0), 0.35)],
                'Blitz': [(SHOCK1, (0.0, 0.0, 0.0), 0.25)]}
    trail_add = {'Feuer': [(FIRE_SPARKS, (0.0, 0.0, 0.0), 0.5), (FIRE_SMOKE_TRAIL, (0.0, 0.0, 0.0), 0.25)],
                 'Frost': [(FROST_MIST_TRAIL, (0.0, 0.0, 0.0), 0.45)],
                 'Blitz': [(SHOCK2, (0.0, 0.0, 0.0), 0.2)]}
    for el, pal in (('Feuer', T['fire']), ('Frost', T['frost']), ('Blitz', T['shock'])):
        M.build(f'PF_Hand{el}.nif', [
            dict(name='Kern', geo=quad(12.0), bb=True, tex=T['sparkball'], pal=pal, add=True, emm=2.6,
                 anim=lambda B, s, shp, nd: B.flicker(s, 1.8, 3.2, 0.4, 7, 301)),
            dict(name='Schein', geo=quad(34.0), bb=True, tex=T['softglow'], pal=pal, add=True, emm=0.9,
                 anim=lambda B, s, shp, nd: B.pulse(s, 0.6, 1.1, 0.9)),
        ], life='loop', addons=hand_add[el])
        M.build(f'PF_Pfeil{el}.nif', [
            dict(name='Kern', geo=quad(8.0), bb=True, tex=T['sparkball'], pal=pal, add=True, emm=3.2,
                 anim=lambda B, s, shp, nd: B.flicker(s, 2.4, 4.0, 0.25, 6, 261)),
            dict(name='Schein', geo=quad(22.0), bb=True, tex=T['softglow'], pal=pal, add=True, emm=0.9,
                 anim=lambda B, s, shp, nd: B.pulse(s, 0.7, 1.1, 0.5)),
        ], life='loop', addons=trail_add[el])
    print('ok:', sorted(os.listdir(M.OUTM)), sorted(os.listdir(M.OUTT)))


if __name__ == '__main__':
    main()
