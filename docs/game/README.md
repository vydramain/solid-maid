# Alkoldun

You have five shifts left. Wake in a cramped apartment, cross a darkening street, and assemble a lamppost at the factory while fighting with bricks and a pipe. Each completed shift takes a light and one more important thing from you. Finish the plan, then walk one last lap through the dark.

## The game

Each shift starts at home. Pick up the brick and pipe by the door, then leave for the street. Follow the route to the factory gate and fight the Kipuchkas and Midnight Smokers along the way. In the factory, work at the assembly bench to build one lamppost in three steps. Completing the lamppost advances the countdown and sends you home for the next shift.

Repeat for all five shifts. The town grows darker as the factory board counts down.

### Combat

Pick up the brick and pipe beside the apartment door. Face and approach an item, then press either hand trigger to pick it up. Hold the right trigger to ready a brick and release it to throw; thrown bricks land and can be collected again. Press the left trigger to swing the pipe at nearby enemies. The brick works at range; the pipe is useful when an enemy gets close. Move out of the smokers' poison clouds.

### Controls

| Action | Physical gamepad | On-screen gamepad |
| --- | --- | --- |
| Move | Left stick | Left stick |
| Look | Right stick | Right stick |
| Right hand: pick up, charge and throw brick, or interact | Right trigger | RT |
| Left hand: pick up or swing pipe | Left trigger | LT |
| Confirm; hold to work at the assembly bench | South face button (A) | A |
| Cancel; on the title screen, abandon a saved run and start a fresh one | East face button (B) | B |
| Restart the game (hold) | Menu button | Menu |
| Toggle debug overlay | View button | View |

The on-screen layout is configured in `disc.toml`.

## Development history

### 2025: a 2D loop

The first 2D Alkoldun prototype took shape at Omsk's Игровое Варенье №4, held on the same weekend as GMTK Game Jam 2025. The theme was *Loop*, expressed as a route from home to street to factory and back home. The author chose to upload the project later, so its first commit appeared 18 days after the jam. The prototype already had music and bricks. Its level transitions are visible in the [first prototype's transition script](https://github.com/vydramain/solid-maid/blob/36c4f99ec74b67bae7da52530bc152c4f8a7ea15/resources/levels/services/Next_Level.gd). See [Игровое Варенье №4](https://leader-id.ru/events/561991) and [GMTK Game Jam 2025](https://itch.io/jam/gmtk-2025).

### From 2D to 3D

After the prototype, development continued in 2D before the game was tried in 3D with Godot. The preserved projects can be browsed in the [Godot 2D archive](https://github.com/vydramain/solid-maid/tree/archive/godot-2d) and [Godot 3D archive](https://github.com/vydramain/solid-maid/tree/archive/godot-3d). The repository's [archive catalog](../../archive/godot/README.md) describes the material retained from those versions.

### 2026: a 3dmppc remake

In 2026, the game was remade in 3D for the author's own 3dmppc console around the theme *Count Down*. GMTK Game Jam 2026 and Omsk's Игровое Варенье №6 took place on overlapping weekends. The five remaining work shifts became the structure of the remake; its title screen received the short name «АЛКОЛДУН». Read the [remake design document](https://github.com/vydramain/solid-maid/blob/c9945a646d3a86b31ae74d4658771f3b7defc324/docs/overview.md) and the [commit adding the title and shift counter](https://github.com/vydramain/solid-maid/commit/05694579f4646ab242fd3fd603445f11866ba3e3). See [Игровое Варенье №6](https://leader-id.ru/events/607990) and [GMTK Game Jam 2026](https://itch.io/jam/gmtk-jam-2026).
