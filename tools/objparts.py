#!/usr/bin/env python3
"""The moving objects by part, from a PC run with D3_PROFILE: tools/objparts.py run/x/samples.txt
Each sample counts once, in the first part of the list whose function is on its call chain."""
import collections, runpy, sys, io, contextlib
with contextlib.redirect_stdout(io.StringIO()):
    hp = runpy.run_path(__file__.replace('objparts', 'hostprofile'))
name = hp['name']
PARTS = [
    ('AI: path search', 'AIPathAllocPath'), ('AI: sight, targets', 'AIDetermineTarget AISeeTarget AITurnTowardsPosition fvi_QuickDistObjectList BOA_IsVisible AIStatusCircleFrame'),
    ('AI: weapons', 'ai_fire WeaponCalcGun_ai do_melee_attack'), ('AI: moves', 'AIMoveTowardsPosition GoalDoAvoidWalls AIUpdateAnim ai_do_animation'), ('AI: other', 'AIDoFrame'),
    ('effects: collision', '@fvi_FindIntersection VisEffectMoveOne'), ('effects: other', 'VisEffectMoveAll'),
    ('flight: collision', '@fvi_FindIntersection do_physics_sim'), ('flight: other', 'do_physics_sim'),
    ('walkers: collision', '@fvi_FindIntersection do_walking_sim'), ('walkers: other', 'do_walking_sim'),
    ('other objects', 'ObjDoFrameAll')]
count, total, objects = collections.Counter(), 0, 0
for l in open(sys.argv[1]):
    chain = {name(int(a, 16)) for a in l.split()}
    if not chain:
        continue
    total += 1
    if 'ObjDoFrameAll' not in chain:
        continue
    objects += 1
    for part, f in PARTS:
        f = f.split()
        if (f[0][1:] in chain and f[1] in chain) if f[0][0] == '@' else any(x in chain for x in f):
            count[part] += 1
            break
print(f'{total} samples of a million instructions, moving objects {objects} ({100 * objects / total:.1f}%)')
for part, _ in PARTS:
    print(f'  {part:22s} {100 * count[part] / total:5.1f}% of the frame, {100 * count[part] / objects:5.1f}% of the objects')
