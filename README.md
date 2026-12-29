# Friday Night Funkin' — Wii U (Aurou's port)

An original C++/SDL2 engine that plays Friday Night Funkin' charts natively
on Wii U (Aroma), built with devkitPro/WUT. This is **our own port** — no
Funkin' Crew code or assets are in this repo. Friday Night Funkin' is
(c) The Funkin' Crew Inc.; this is an unofficial fan project.

## Status (v0.1)
- Title screen, freeplay song list (20 songs), gameplay, results screen
- Note highway: opponent + player receptors, sustains, judgements
  (Sick/Good/Bad/Shit/Miss), combo, score, health bar, pause
- Controls: D-pad or A/B/X/Y diamond (GamePad/Pro Controller), arrows/DFJK
  on keyboard; Start pauses
- Built-in demo charts + synth backing track, so it plays with zero game files
- Legacy chart loader: drop real charts at
  `sd:/wiiu/apps/funkin/assets/data/<song>/<song>.json`
  (also `-hard`/`-normal`/`-easy` suffixes) and they are used automatically

## Roadmap
1. Real audio: OGG instrumental + vocals via SDL2_mixer, audio-clock sync
2. Sprite atlas characters/stages from player-supplied assets
3. Story mode weeks, difficulty select, save data (scores/unlocks)
4. V-Slice chart format + mod folder support

## Build
GitHub Actions builds `funkin.wuhb` + `funkin.rpx` in the
`devkitpro/devkitppc` container (see `.github/workflows/build.yml`).
Install to `sd:/wiiu/apps/funkin/` on an Aroma Wii U.
