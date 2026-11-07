# Multiplayer and EOS

## Current state

**Partially Implemented.** The active Godot config enables Omni Sync 1.2.0 and autoloads its EOS runtime, platform/auth/lobby/P2P helpers and `OmniManager`. The addon includes an EOS GDExtension manifest and Windows native libraries. The addon, its native binaries, and the 2D scenes are tracked as of `8dc9262`. The project starts the EOS menu. An earlier baseline started G1 Walk Lab.

| Capability | Source evidence | Status |
|---|---|---|
| EOS bootstrap, login and matchmaking | `OmniManager.gd` initializes EOS, searches or creates a lobby, and establishes an `EOSGMultiplayerPeer` | Partially Implemented, live connectivity Unverified |
| Spawning and movement | `demo/demo/scenes/game.tscn` uses `MultiplayerSpawner`. `player.tscn` assigns player-peer authority and syncs position, animation and visibility | Partially Implemented, live replication Unverified |
| Lobby/transport host migration | Graceful EOS member promotion, disconnect and ping-timeout handling, peer re-creation and reconnect paths in `OmniManager.gd` | Partially Implemented, failure cases Unverified |
| Player position recovery | Migration handler removes old nodes, respawns the new host and accepts reconnecting peers' saved positions | Partially Implemented, position-only |
| Authoritative G1 physics and migration | Separate Windows G1 scene, pose stream and versioned MuJoCo/controller checkpoints | Implemented for the two-peer slice |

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

A general checkpoint needs model and policy identity, schema version, authoritative tick, physics integration state, pending controls, policy memory and previous action, behavior state, entity ownership and any relevant RNG state. The G1 slice implements the physics and controller portions using the pinned MuJoCo integration-state mask. Its continuation test is documented in [MuJoCo](MUJOCO.md#verification).

## Verification plan

Before calling EOS operational, run two peers from a reproducible checkout and record login, lobby create/join, replication, disconnect and reconnect. Test graceful transfer, abrupt loss, late join, stale snapshots, host/client build mismatch and invalid input. For MuJoCo migration, compare a restored continuation with an uninterrupted run and define numeric tolerances. Repeat on the intended Windows export and verify package contents. Current template export presets are configuration evidence only.

Sources: [EOS Lobbies and Sessions](https://dev.epicgames.com/docs/epic-online-services/multiplayer/lobbies-and-sessions/lobbies-and-sessions-introduction?lang=en-US), [Godot high-level multiplayer](https://docs.godotengine.org/en/stable/tutorials/networking/high_level_multiplayer.html), [MuJoCo computation and state](https://mujoco.readthedocs.io/en/stable/computation/index.html).

## G1 Windows slice

Choose **G1 Multiplayer** from the main menu, select the same relay mode on both peers, and choose **Find or host a G1 match**. Direct-only, forced relay, and fallback use separate two-slot buckets. The 2D template retains its own bucket. WASD drives, P toggles host patrol, and Esc leaves. Host input takes priority and remote commands expire after 300 ms.

Only the host steps the robot. It sends poses at approximately 20 Hz and reliable checkpoints at approximately 4 Hz. The installed peer rejects unreliable-ordered delivery and oversized packets. Pose and input messages use unordered delivery with serial checks. Reliable checkpoints use bounded 800-byte chunks. A promoted peer restores the last complete compatible checkpoint before stepping under a new epoch. The client waits for EOS promotion, and returns to the lobby with a reason on timeout or missing checkpoint.

Two distinct authenticated local Windows processes passed direct-only replication and graceful handoff. Forced relay passed replication and restoration after a process kill. Cross-machine and post-promotion rejoin remain unverified. The Windows preset packs raw G1 assets and excludes the environment file. Launch an exported EOS test with configuration supplied through process environment variables.

## Two G1s and Windows export

The host drives the blue G1 and the client drives the gold G1. With no drive input, each can patrol its own lane. The robots have separate MuJoCo worlds and do not collide with one another. The host steps both, sends one pose packet per robot to stay under the EOS limit, and checkpoints both together. The two-robot lobby uses its own protocol bucket.

An exported client that lacked the raw walking policy failed during scene initialization and deliberately left the match, producing the host's disconnect message. The Windows preset must include the raw G1 XML, STL and policy files. The lobby now checks for the policy before joining. Pass `-- --g1-dual-smoke` when launching the multiplayer scene to check both walking controllers and their combined checkpoint.

For G1 matches, a missed heartbeat alone does not start migration. The client keeps sending inputs during pose delays. Transport disconnect and EOS lobby events still drive promotion and checkpoint restoration.

The G1 lobby now separates **Host** from **Join**. Join reports an empty search instead of creating another lobby. Peers must use the same relay mode and protocol version. Compare the role and epoch shown in each window before diagnosing pose drift. Two epoch-1 hosts indicate two simulations.

Robot control follows the local slot after migration. The original host starts grey and the joining client starts gold. If gold becomes the host, it keeps gold and assigns grey to the next client. Simulation authority and local robot ownership are separate.

## Shared EOS and LAN simulation

Select EOS or LAN (ENet) before hosting or joining. LAN uses the displayed UDP port and a host IP on the client. The lobby defaults to loopback for local testing. A LAN host disconnect returns the client to the lobby. EOS keeps its existing host promotion and checkpoint restoration path.

Both modes step the two authoritative MuJoCo worlds from netfox's `NetworkTime.on_tick`. The engine physics callback handles connection status and client input delivery. Both robot pose packets share a host timestamp. A bounded client buffer uses a common playback cursor targeting 120 ms behind the newest sample present for both robots. During packet gaps the cursor stops at the latest common sample. Host migration clears the pose timeline and restores both MuJoCo integration states and controller memory before ticking the new epoch.

Rocket League uses netfox rollback and a manual Godot physics-space driver. G1 uses netfox's clock and keeps a MuJoCo-specific checkpoint. Local input prediction and rollback replay are future work. The debug LAN smoke flags exercise the normal Host and Join paths. Launch the lobby with `-- --g1-lan-host-smoke` and `-- --g1-lan-client-smoke`. Append `--g1-smoke-impaired` on the host to delay pose packets by 100 ms and drop every tenth pose batch. This tests application-level pose delivery, not impairment of the full transport.

## Shared-world rollback proof

The separate [robot starter arena](ROBOT_STARTER.md) implements Netfox prediction and whole-world MuJoCo reconciliation for two planar actors and one shared puck. Same-machine exported Blazium ENet runs passed under normal and impaired gameplay delivery. The existing articulated G1 match retains its authoritative pose-stream path. See the starter guide for reproduction and measured results.
