# SS64 rendering backlog

Lighting and stage work remain in progress. The integrated branch combines both. Keep combat timing, hit detection and replay state independent of rendering.

## Shared combat effects

- [ ] Start with selective bloom and a single super activation. Identify shared events by animation, material, action and player. Exclude the HUD, white clothing and bright scenery.
- [ ] Replace the startup ring with a short background dim, a highlighted initiator, converging particles and a transparent expanding sphere. Fit the full sequence into the original startup window. Keep the opponent readable.
- [ ] Add a budgeted set of local lights for weapon impacts, fire, water, explosions, lamps and fireflies.
- [ ] Distinguish blade clashes, hits, guards, deflections and ground impacts. Test a bright contact point with falling sparks and brief nearby reflections.
- [ ] Revisit tornado rendering with layered brush strokes and surface-dependent debris.

## Stage upgrades

- [ ] Improve the ninja house floor, tatami, frames and beams. Test warm candles against cool exterior light, then candles as the only key light downstairs.
- [ ] Add dimensional screens and timber to the inn. Try low lanterns and projected shadows.
- [ ] Improve cliffs, two pines, grass and individual firefly lights on the second shrine terrace.
- [ ] Add autumn leaf litter and airborne leaves disturbed by movement. Reuse the motion response for snow, footprints and powder.
- [ ] Review bridge ends, ropes and rooftop transitions from different camera angles.

## Lighting and character rendering

- [ ] Replace selected additive light shafts with occlusion-aware scattering. Check the shrine courtyard and the golden shafts in the curtained room first.
- [ ] Tune remaining stage and round profiles, environment bounce and moving mist.
- [ ] After improving the geometry, compare environment-only SSAO, added contact shadows and full character occlusion.
- [ ] Prototype cel shading, stable face shading and contour lines before increasing mesh density.

For each change, compare the same frame and moving camera with the option on and off. Include both player slots, alternate styles and colors, HD and native meshes, standard and widescreen views, 30 and 60 FPS, round changes and transitions caused by knockback.
