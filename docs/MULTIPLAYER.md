# Multiplayer and EOS

## Current state

**Partially Implemented in the local working tree.** The active Godot config enables Omni Sync 1.2.0 and autoloads its EOS runtime, platform/auth/lobby/P2P helpers and `OmniManager`. The addon includes an EOS GDExtension manifest and Windows native libraries. The addon and 2D scenes are untracked in the audited checkout. A clean checkout of the audited commit starts the G1 Walk Lab.

| Capability | Source evidence | Status |
|---|---|---|
| EOS bootstrap, login and matchmaking | `OmniManager.gd` initializes EOS, searches or creates a lobby, and establishes an `EOSGMultiplayerPeer` | Partially Implemented locally, live connectivity Unverified |
| Spawning and movement | `demo/demo/scenes/game.tscn` uses `MultiplayerSpawner`. `player.tscn` assigns player-peer authority and syncs position, animation and visibility | Partially Implemented locally, live replication Unverified |
| Lobby/transport host migration | Graceful EOS member promotion, disconnect and ping-timeout handling, peer re-creation and reconnect paths in `OmniManager.gd` | Partially Implemented locally, failure cases Unverified |
| Player position recovery | Migration handler removes old nodes, respawns the new host and accepts reconnecting peers' saved positions | Partially Implemented locally, position-only |
| Authoritative robot simulation, late join, integration-state restore | No connection from the EOS game scenes to a replicated `MjWorld` or controller | Planned |

Host-controlled spawning and peer-owned 2D movement are distinct from authoritative robot physics. EOS lobby ownership transfer supplies a new owner. The game must independently restore simulation state and reassign gameplay authority. Template position recovery relies in part on clients reporting saved positions. Treat that input as untrusted if extending the template into an authoritative game.

## Proposed authority and replication

```mermaid
flowchart LR
    Lobby["EOS lobby and membership"] --> Host["Game authority"]
    Client["Client input and intent"] -->|"Validate sender, tick and bounds"| Host
    Host --> Sim["Single authoritative MjWorld and policy"]
    Sim -->|"Ticked render state"| Client
    Sim -->|"Versioned recovery checkpoint"| Backup["Eligible successor"]
```

- Use stable entity IDs and a stable player identity mapping across peer reconnects. Peer IDs may change. Validate ownership, sequence numbers and rate limits at the host.
- Simulate at a fixed step on the authority. Send timestamped snapshots of render poses and relevant events. Interpolate on clients. Separate reliable spawn, ownership and checkpoint messages from disposable snapshots. Select transport channels and snapshot rates after profiling.
- Late join should negotiate schema, model and policy versions, then receive an initial snapshot before incremental updates. Client prediction can be evaluated independently of the robot contact solver.
- Apply Godot authority consistently on every peer when nodes are created or reassigned. Keep EOS membership, transport connections and authority epochs separately observable.

## Proposed migration and restoration

On host loss, stop accepting commands for the old authority epoch, establish a successor through the lobby, reconnect peers, restore the newest compatible checkpoint and publish a fresh baseline. Reject stale epochs and duplicate commands. Bound reconnect time. Return to the menu or restart the match when a valid checkpoint is unavailable.

A candidate checkpoint needs the model/policy identity, schema version, authoritative tick, engine/library compatibility, physics integration state, pending controls, policy LSTM hidden/cell state and previous action, behavior state, entity ownership and any relevant RNG state. MuJoCo exposes native state masks and get/set functions. Evaluate the integration-state mask and forward/recompute requirements against the pinned build before choosing an encoding. The current GDExtension exposes partial state arrays. A native snapshot/restore API and continuation tests are prerequisites.

## Verification plan

Before calling EOS operational, run two peers from a reproducible checkout and record login, lobby create/join, replication, disconnect and reconnect. Test graceful transfer, abrupt loss, late join, stale snapshots, host/client build mismatch and invalid input. For MuJoCo migration, compare a restored continuation with an uninterrupted run and define numeric tolerances. Repeat on the intended Windows export and verify package contents. Local template export presets are configuration evidence only.

Sources: [EOS Lobbies and Sessions](https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobbies-and-sessions-introduction?lang=en-US), [Godot high-level multiplayer](https://docs.godotengine.org/en/stable/tutorials/networking/high_level_multiplayer.html), [MuJoCo computation and state](https://mujoco.readthedocs.io/en/stable/computation/index.html).
