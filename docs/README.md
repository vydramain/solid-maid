# Solidmaid: Alkoldun Vasiliusavich — the reference disc

The main game for the [3dmppc console](https://github.com/vydramain/3dmppc-polymer), shipping as a
`.mppcdisc` package. A first-person folk-horror shooter set in the post-Soviet
1990s.

**Current version: the jam slice, built for the theme _Count Down_.**

You have five shifts left. Live the **Home → Street → Factory → Home** day loop,
fight with improvised tools (brick, pipe), assemble one lamppost per shift under
pressure — and watch the factory board count down while the town loses a
streetlight and your apartment loses an object every single time.

> He keeps producing light, and the world keeps getting darker.

The whole game runs off **one integer**, `shifts_remaining` (5 → 0). The board,
the streetlights, the apartment, the palette, and the music all derive from it.
There is no HUD counter and no second countdown anywhere.

It is also the project by which we **prove the console**: the first real
disc. The console and the game now live in **separate repositories** — so keep
this design free of console *implementation* detail (that belongs in
[the console's documentation](https://github.com/vydramain/3dmppc-polymer#readme)).

This directory holds only the **design**. The buildable content of the game
(assets, gameplay code, data) lives alongside it in the disc — see
[`../`](../).

## Documents

| Document                              | Contents                                                  |
| ------------------------------------- | --------------------------------------------------------- |
| [`overview.md`](overview.md)          | Pitch, pillars, the countdown, the shift loop, jam scope. |
| [`gameplay.md`](gameplay.md)          | Genre, camera/view, the console's rendering character, controls. |
| [`world.md`](world.md)                | Setting, tone, and fiction — and the count as fiction.    |
| [`environments.md`](environments.md)  | Buildable description of the apartment, street, and factory shop. |
| [`characters.md`](characters.md)      | Protagonist, bestiary, and the (post-jam) bosses.         |
| [`mechanics.md`](mechanics.md)        | Controls, countdown state, combat, light rules, assembly. |
| [`content.md`](content.md)            | The three areas, the countdown table, the final lap.      |
| [`art-and-audio.md`](art-and-audio.md)| Visual style, the impoverishment ramp, and the **full texture + audio asset manifest**. |
| [`production.md`](production.md)      | Milestones, backlog, metrics, risks, post-jam backlog.    |
| [`protagonist_profile.md`](protagonist_profile.md) | The protagonist's fixed visual canon (modeling reference). |
| [`scenes.md`](scenes.md)              | How area placements move into scene files, in two stages. |

Buildable content (art, models, gameplay code, data) lives alongside these docs
in the disc: [`../assets/`](../assets/), [`../scripts/`](../scripts/),
[`../data/`](../data/) — e.g. the protagonist `.glb` model and concept sketch
are in [`../assets/`](../assets/).

## Jam scope at a glance

**In:** five shifts + a final lap; one countdown state; the factory board
`ОСТАЛОСЬ: N`; five lampposts going out one per shift; six apartment states with
traces; two enemies; two weapons; one 3-step assembly; two street chunks; one
factory hall; 8–12 minutes total.

**Out (post-jam, still canon):** all bosses including Warehouse Manager + Zmey
Gorynych, Leshaki, the pillar ranged unlock, the Kipuchka steal, extra street
chunks, authored surreal events. See
[post-jam backlog](production.md#post-jam-backlog).

**Rejected outright:** limited bricks, spendable shifts, skippable ritual steps,
any second numeric system, procedural world corruption.

## Console compatibility

The disc targets PDK 2.6, as implemented by console commit
`3df70b487eae3e2b39189df542e29c100cd919eb`.
The console's current platform contract is documented in its
[PDK documentation](https://github.com/vydramain/3dmppc-polymer/blob/master/pdk/README.md).
The game supports gamepad and keyboard/mouse input; the desktop bindings are
listed in [`gameplay.md`](gameplay.md#4-controls). The on-screen phone pad
continues to expose sticks, triggers, face buttons and menu controls.

The disc is built around these compatibility requirements, declared in
[`disc.toml`](../disc.toml) and checked at startup in `src/sm_disc.cpp`:

- **Display:** the game renders for 320×240 and rejects a display below
  256×200.
- **Textures and video memory:** IDX4 textures up to 256×256; the disc requests
  384 KiB of video memory.
- **Frame capacity:** the disc requests 2048 primitives; startup requires at
  least 1024.
- **Input:** at least one input port. Gamepad and desktop keyboard/mouse are
  supported; the web build also retains its on-screen phone gamepad.
- **Audio:** the disc requests 1 MiB of sound memory for its resident bank;
  music is streamed. See
  [`art-and-audio.md`](art-and-audio.md#audio--read-this-before-writing-a-single-note).

The console defines its default budgets in
[`rv_manifest.hpp`](https://github.com/vydramain/3dmppc-polymer/blob/master/pdk/lib/include/pdklib/rv_manifest/rv_manifest.hpp).
