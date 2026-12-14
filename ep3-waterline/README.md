# Waterline

Waterline is an original Source test chamber. Use the amber isolator at the near end of the catwalk, cross during the nine-second shutdown, then press the release on the far side to open the service exit. The water makes the hazard visible, and the sparks show when power is live.

The chamber reuses a brick brush from `scratch/control_room.vmf` and material references from the supplied Portal 2 map archive. The layout, lighting, and puzzle are new. The stock Half-Life 2 installation supplies the textures.

## Play in Half-Life 2

Copy `maps/ep3_waterline.bsp` into `Half-Life 2/hl2/custom/waterline/maps/` in your Steam library. Create the folders if needed. Start or restart Half-Life 2, open the developer console, and run `map ep3_waterline`. The editable Hammer source is `mapsrc/ep3_waterline.vmf`.

The stock version uses standard Source entities for the timed electrical hazard. Both Waterline BSPs completed VBSP, VVIS, and VRAD with LDR and HDR lighting, and their materials were verified against the installed game archives. The compiled `source-engine/build-hl2-2024` build loaded the stock map and showed the opening hint. The full puzzle still needs a playthrough.

## Physics Bay

Run `map ep3_physics_bay` in the compiled Half-Life 2 build. Pick up the gravity gun on the plinth. Place the steel drum on the yellow pad to open the gate, launch a crate at the wooden panel, then drop the spare drum and crate into the tank to compare how they float. Use `restart` to reset the test.

`maps/ep3_physics_bay.bsp` is the compiled level and `mapsrc/ep3_physics_bay.vmf` is the Hammer source. It uses standard Half-Life 2 entities. The map compiled through VBSP, VVIS, and VRAD and was installed in `build-hl2-2024`. Its three interactions still need an in-game test.

## Episode Three variant

`mapsrc/ep3_waterline_native.vmf` and `maps/ep3_waterline_native.bsp` add `func_weaponizer_water`, `func_electricity`, and `env_dustcloud` using the entity names, keyvalues, and inputs in the Episode Three source. The map calls `StartWaterShock` at startup and when the channel powers back up. The standard damage trigger remains responsible for the gameplay hazard because damage application in the archived `WaterShock` implementation is disabled.

This variant requires compatible Episode Three client and server DLLs and the content those entities reference, including the `water_volume_electrified` particle effect. The archived projects target different engine interfaces from the installed Half-Life 2 binaries. The Episode Three server project also references a missing `game/server/hl2/weapon_stunstick.h`. The native variant is a compiled map for a future runtime, and its Episode Three behavior remains untested.

## Blob and Advisor exhibits

**Blob Lab** runs the experimental `npc_blob` that ships in the local Half-Life 2 build. In Half-Life 2 mode, enter `npc_blob_use_model 1; blob_radius 125; map ep3_blob_lab`. The model setting gives each blob element a watermelon model from the installed game. The left, center, and right switches call the NPC's own hemisphere, two-sphere, and chase inputs. The game log confirmed the map loaded and the NPC initialized.

**Advisor Lab** uses the Episode Two `npc_advisor` entity and its installed model. Open the compiled launcher in Episode Two mode with `-game ep2 +map ep3_advisor_lab`. The switch moves props with map logic to illustrate levitation. The Advisor's autonomous special behavior is disabled in this build. The smoke test confirmed the map loaded in Episode Two mode. Some Advisor sound scripts were unavailable.

The recovered Episode Three blob is a different implementation with custom client rendering, material and particle definitions, and gameplay such as tentacle attacks and regeneration. Its game interface and content dependencies still need a port before it can run in these exhibits.
