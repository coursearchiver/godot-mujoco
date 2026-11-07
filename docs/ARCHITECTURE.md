# Architecture

[Current status and evidence](PROGRESS.md) · [Decision log](DECISIONS.md)

The repository contains a native MuJoCo integration and a Godot 4.7 demo project. It also contains a tracked EOS multiplayer template introduced in commit `8dc9262`. The robotics scenes and multiplayer template have separate runtime paths.

| Area | Responsibility | Status |
|---|---|---|
| `src/`, `CMakeLists.txt`, `cmake/` | Register `MjWorld`, own MuJoCo model/data, fetch and stage native libraries | Implemented |
| `demo/addons/godot_mujoco/` | Godot extension manifest, platform library mappings, debug draw | Implemented |
| `demo/`, `demo/scripts/`, `demo/lab/` | Godot project, scenes, input, control loops, rendering and smoke checks | Implemented |
| `demo/models/g1_walk/` | Versioned robot MJCF, mesh assets, policy weights and license | Implemented |
| `demo/models/mujoco_menagerie/` | Separate local checkout used by the G1 fall test | Implemented locally |
| `demo/addons/omni-sync/`, `demo/demo/scenes/` | EOS addon and separate 2D multiplayer template | Partially Implemented, live behavior Unverified |
| `.github/workflows/`, `scripts/` | Native build and platform checks, upstream version tracking | Implemented configuration |
| Robot authority, task reasoning and provider adapters | Future runtime systems | Planned |

## Entry points

Open `demo/project.godot`. Commit `2ace2b7` started `UnitreeG1Walk.tscn`. The current committed project starts `res://demo/scenes/menu.tscn` and enables Omni Sync and EOS autoloads. Use **F6** on the intended scene. Changing scenes does not bypass global autoloads. The repository root is the native build root. Paths prefixed with `res://` resolve from `demo/`. The prior parent-project layout mentioned in `demo/README.md` describes an earlier setup.

## Robotics runtime

The **G1 Multiplayer** menu entry loads a separate EOS lobby and a match that inherits the offline G1 Walk Lab. The host owns the native simulation and policy. Clients render interpolated poses and retain a checkpoint for promotion. See [Multiplayer](MULTIPLAYER.md#g1-windows-slice).

```mermaid
flowchart LR
    Input["Keyboard or waypoint behavior"] --> Cmd["Desired velocity"]
    Cmd --> Policy["GDScript recurrent policy"]
    World["Native MjWorld"] -->|"qpos, qvel"| Policy
    Policy -->|"Joint targets"| PD["PD torque loop"]
    PD -->|"Motor controls"| World
    MJCF["MJCF and relative assets"] --> World
    World -->|"Poses, contacts and diagnostics"| Visual["Godot scene and overlay"]
```

The diagram depicts the G1 walking scene. The other examples use different controls and the same native extension. Godot owns presentation, user input and scene lifetime. MuJoCo owns the G1 dynamic bodies and contact computation. Keep Godot physics for separate gameplay objects unless a deliberate coupling design is tested. GDScript maps MuJoCo Z-up poses into the Godot scene frame.

## Dependencies and distribution

CMake 3.24+, a C++17 compiler, Git and the binding-generation Python interpreter are build prerequisites. CMake defaults to MuJoCo 3.12.0 and `godot-4.5-stable` godot-cpp bindings. Editor/runtime tests used Godot 4.7.2. The extension ships native libraries per target and does not need a Python server. Desktop uses pinned official prebuilt MuJoCo archives by default. Mobile uses the upstream source-build path. Godot MCP is developer tooling outside the game runtime. See [MuJoCo](MUJOCO.md) and the [upstream-oriented README](../README.md) for build and platform details.

Treat EOS discovery and transport, authoritative game simulation, AI intent, and provider access as separate boundaries. See [Multiplayer](MULTIPLAYER.md), [Embodied AI](EMBODIED_AI.md), and [AI providers](AI_PROVIDERS.md).

Sources: [Godot GDExtension](https://docs.godotengine.org/en/stable/tutorials/scripting/gdextension/what_is_gdextension.html), [upstream integration](https://github.com/gstohl/godot-mujoco).

## Imported robot starter

The separate [robot starter](ROBOT_STARTER.md) uses MJCF as the physics source. An editor tool generates a reusable Godot placement scene, a definition resource and linked visuals. One match-level driver compiles the fixed roster, binds uniquely named bodies and actuators, and keeps per-actor motor state independent of the current input owner. The articulated arena currently exercises this path offline. The planar arena independently proves the Netfox transport and replay loop.
