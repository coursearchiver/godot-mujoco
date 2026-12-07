# MuJoCo integration

## Experimental shared G1 motion tracker (2026-12-07)

Follow-up: `_ardy_balanced` batches the original SONIC MLP across active actors (four CPU threads), checks optional scalar observation/action parity with `ARDY_TRACKER_PARITY=1`, and initializes each actor once in its first valid reference pose at time zero, matching Motion Bricks `mb_physics_start`. It does not assign poses on subsequent reference submissions. Short moving runs can still fall; this is not a qualified combat/balance controller integration. The Netfox application now propagates failed native stepping rather than silently advancing its tick after an error.

`src/mj_sonic_tracker.*` optionally connects independent SONIC whole-body controller histories to actors in one `MjWorld`. Enable with `GMJ_SONIC_SOURCE_DIR`, `GMJ_SONIC_LIBRARY` and `GMJ_VARIANT_SUFFIX=_ardy`; normal builds retain the stub. Apply all actuator commands before the world's single `mj_step`. The Netfox experimental ARDY scenes use 200 Hz integration and 50 Hz controller observations. Namespaced SONIC/ GGML inference DLLs avoid GladeCore collisions.

APIs: `configure_motion_tracker(policy, config, prefixes)`, `submit_motion_reference(actor, roots, rotations)`, `set_motion_defeated(actor, defeated)`. References use the pinned G1 34-joint quaternion contract. Active tracker histories are not serialized: capture/restore rejects active tracking, so this path is not rollback-ready. Seven-actor short headless and rendered tests advanced physical state, but rendered throughput missed the 24 Hz target. Combat contact, targeting and sustained stability remain unqualified. See `netfox/docs/ARDY_COMBAT.md` in the separate application repository for measurements and remaining work.

## Implemented

`src/register_types.cpp` registers `MjWorld`. Each instance owns an `mjModel` and `mjData`. Keep model loading, stepping and reads for each instance on a single owner thread. `load_model()` reads files through Godot and builds a MuJoCo VFS using files relative to the model directory. Static Godot directory queries avoid wrapping the problematic platform DirAccess instance. Successful compilation replaces the prior model. Failed compilation preserves it. Scope each MJCF and its asset tree to a dedicated folder. Add raw model dependencies to the export preset and test the packed build.

| API area | Examples |
|---|---|
| Lifecycle and clock | `load_model`, `load_model_from_string`, `is_ready`, `free_model`, `reset`, `forward`, `step(n)`, timestep/time access |
| Model and actuation | Dimensions, name/ID lookup, scalar controls and packed `qpos`, `qvel`, `ctrl` getters/setters |
| Sensors and geometry | `get_sensordata`, `get_sensor`, body transforms, contact points/forces, center of mass and joint axes |
| Diagnostics | Version, errors, contact count, energy, warnings, aggregate debug info and GDScript `MjDebugDraw` |

Use actual array dimensions. A floating base contributes different counts to `qpos` and `qvel`. State setters require exact lengths. After changing positions or velocities, call `forward()` before consuming derived transforms. Use explicit stepping for controllers, or `auto_step` with `steps_per_tick` for simple inspector-driven scenes. Avoid advancing one world from both paths. Sensors come from the MJCF. A native sensor getter alone does not imply that a particular robot has a configured sensor.

## Scenes and controllers

- `Main.tscn` and `ChaosPendulum.tscn` visualize single and double pendulums. `VisualDebug.tscn` exercises contact and geometry overlays.
- `lab/Lab.tscn` drops free bodies and exposes pause, step, and reset.
- `UnitreeG1.tscn` uses Menagerie's 29-DoF G1 as a fall test. It reads the local Menagerie checkout. The robot preview uses STL meshes loaded by an editor tool script.
- `UnitreeG1Walk.tscn` uses a distinct Unitree RL Gym 12-actuator model and bundled checkpoint tensors. The controller samples 47 observations, evaluates a 64-state LSTM and actor at 50 Hz, and uses 12 position targets to compute torques at 500 Hz. Observations include angular velocity, projected gravity, velocity command, joint state, previous action and gait phase. Reset clears MuJoCo state and controller memory. GDScript owns waypoint selection, manual driving, camera-facing mode and fall detection. A fall requires reset. See [Embodied AI](EMBODIED_AI.md).

## Limits

The wrapper exposes selected MuJoCo APIs, including integration-state serialization. The G1 scene owns network replication. Rollback prediction, generic scene-to-MJCF conversion, and a synchronized MuJoCo/Jolt collision world remain outside the wrapper. Godot body transforms are presentation data. `qpos`, `qvel`, and `ctrl` alone do not constitute a complete checkpoint. Native mobile build tooling exists. Mobile and web runtime were outside the Windows validation.

## Verification

The G1 checkpoint test compares 650 steps after restoration with an uninterrupted run and checks malformed checkpoint rejection. It measured zero integration-state error on Windows. Run the Walk Lab with `-- --g1-checkpoint-smoke` and require its PASS marker. `capture_state()` and `restore_state(state)` use `mjSTATE_INTEGRATION`. Restore checks readiness, size, finite values and simulation time, refreshes derived values, and reapplies the integration state to retain warm start. The controller adds recurrent memory, previous action, targets, tick and patrol state.

With an available Godot console executable and staged debug binaries, run from the repository root. The current EOS autoloads may affect even explicit scene launches. Use an isolated checkout with the intended config if necessary. Use the root README for CMake flags and preserve the existing project settings.

```powershell
godot --headless --path demo --editor --import
godot --headless --path demo --quit-after 600 res://HeadlessTest.tscn
godot --headless --path demo --quit-after 600 res://ChaosPendulumTest.tscn
godot --headless --path demo --quit-after 600 res://VisualDebugTest.tscn
godot --headless --path demo --quit-after 480 res://UnitreeG1.tscn -- --g1-smoke
godot --headless --path demo --quit-after 480 res://UnitreeG1Walk.tscn -- --g1-walk-smoke
```

Require the scene's PASS marker and a successful exit. A bounded engine exit can occur after a parse failure. The upstream headless test deliberately exercises invalid state input. For export, verify which preset is present first. The earlier G1 preset at `4e00f3d` had explicit XML, STL and policy filters. Current template presets differ. Test from the output directory with the shipped extension and MuJoCo DLLs.

Sources: [MuJoCo computation and state](https://mujoco.readthedocs.io/en/stable/computation/index.html), [Menagerie](https://github.com/google-deepmind/mujoco_menagerie), [pinned Unitree RL Gym](https://github.com/unitreerobotics/unitree_rl_gym/tree/276801e46c5d433564f24658bac64f254b7d2d4b).

The [robot starter importer](ROBOT_STARTER.md#import-and-place-a-robot) compiles the source MJCF before generating a definition and preview. The roster compiler builds a single MuJoCo model with attachment prefixes. It uses the existing Windows GDExtension and reads source assets through Godot's virtual filesystem.


## Substep contact auditing (2026-12-02)

Implemented additive API: `get_contacts()` retains its previous fields and adds `geom1`, `geom2`, `body1`, `body2` (native model indices; -1 when unavailable). Contact positions remain in MuJoCo's Z-up frame. `set_contact_audit_enabled(true)` opts one world into auditing; default is off. `drain_contact_events()` returns the first witness for each unordered body pair since the previous drain, then clears the buffer. Each witness contains body/geom indices, position, signed distance and simulation time. Every `mj_step` samples contacts, so a contact disappearing before the next game tick is retained. A distance <= 1e-6 m counts as geometric contact for this diagnostic, including zero-distance touching; positive margin-only pairs above that tolerance are omitted. This is not an impulse/damage threshold.

The buffer is diagnostic history, excluded from `mjSTATE_INTEGRATION`, and cleared on reset, successful state restore, model replacement/free, disabling/enabling and drain. A scenario must checkpoint its own accumulated breach/outcome history separately. No collision filtering or physics parameters change. Soft/flex pairs without two geom indices are not audited; the present G1 arena uses rigid geoms.

Verified in the nested netfox project's `vip_prototype/botmatch/contact_audit_test.gd` using Blazium 449ca99c7, MuJoCo 3.12.0 and MSVC 14.51: overlapping spheres, transient contact retained after separation, real floor contact excluded by scenario classifier, friendly contact, separated pair, first outsider witness, draining, restore invalidation and a 20-step restored continuation (maximum absolute integration-state error 0.0). Debug and release GDExtensions built with VS 18 2026; runtime test used template_debug. Reused the pinned prebuilt MuJoCo runtime, without recompiling MuJoCo itself. Tests/logs live in the separate netfox repository; see its protected-evacuation guide for physical scenario results.
