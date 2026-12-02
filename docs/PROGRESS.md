# Project progress

Audit snapshot: 2026-11-06, branch `mujoco-godot-env-v1`, code baseline `8dc9262` plus local worktree changes. This was a source/configuration audit. Earlier test evidence is listed separately from current runtime verification.

## Status vocabulary

- **Implemented** — The capability exists in the inspected source or configuration. Read its evidence for runtime coverage.
- **Partially Implemented** — A scaffold or subset exists, or deployment is incomplete.
- **Planned** — A stated project goal with no verified implementation in scope.
- **Proposed** — A candidate design awaiting a decision or validation.
- **Unverified** — Runtime behavior, compatibility or deployment lacks supporting test evidence for the stated environment.

## Inventory

| Capability | Status | Evidence |
|---|---|---|
| Godot 4 project and MuJoCo GDExtension | Implemented | `demo/project.godot`, `src/`, CMake, native manifest and staged Windows DLLs |
| Pendulum, contact/debug and Drop Lab demos | Implemented | Godot scenes and scripts. Existing smoke scenes cover model load, numerical behavior and debug data |
| G1 fall and walking | Implemented | Separate scenes and model contracts. Fall test depends on a local nested Menagerie checkout. Walk assets and weights are tracked |
| G1 Windows export | Implemented at earlier verified baseline, current configuration Unverified | Prior standalone run passed using the G1-specific preset. The audited current presets are different and do not include that preset |
| EOS matchmaking, 2D sync and host handoff | Partially Implemented, live behavior Unverified | Tracked autoloads, plugin and template have source paths for login, P2P, replication, migration and player-position recovery |
| Networked robot authority and restoration | Implemented for the two-peer Windows G1 slice | Live direct and forced-relay EOS tests restored the G1 after host loss |
| Embodied task planning, perception, VLA/VLN/VLM/LLM | Planned | Fixed waypoint behavior and learned locomotion exist. Higher-level model integration is absent |
| General local/cloud/BYOK providers | Planned | Scene-specific local G1 inference exists. Generic adapters and credentials flow are absent |
| Mobile and web game builds | Unverified | Build scripts and current presets exist. A preset alone does not establish plugin or physics compatibility |

## Test history

Earlier Windows tests on Godot 4.7.2 covered debug/release native compilation, upstream headless, chaos and visual-debug tests, Drop Lab source/export, and G1 fall. At commit `4e00f3d`, the G1 Walk source and standalone passed four-waypoint patrol, facing and standing checks. The rendered EXE ran, and test outputs matched the original TorchScript policy within about `1e-6` over the tested recurrent samples. These checks preceded the EOS config and preset changes. This documentation pass did not launch Godot, build binaries, export, or connect to EOS.

## Gaps and next milestone

1. **Establish a reproducible baseline for both runtime paths.** Separate the offline robot validation path from the EOS startup path, document the source and version of Omni Sync and the Menagerie dependency, and audit export filters and environment-file exclusions before packaging. Acceptance is a clean checkout that can run the offline smoke scenes and build the G1 Windows export with documented dependencies.
2. **Validate the EOS template independently.** Verify two-peer login, match, replication and both graceful and abrupt host loss with approved local configuration. Record results without including credentials. This establishes which parts of the template can be reused.
3. **Choose the first gameplay integration after baseline validation.** For multiplayer, test a single authority-owned robot and client pose interpolation before implementing migration checkpoints. For embodied AI, test a bounded waypoint task and observable outcomes before integrating model providers.

During the audit, `8dc9262` moved the EOS template, addon, binaries, and `demo/.env` into tracked source. The separate Menagerie checkout remains untracked. The current Windows preset explicitly includes `.env`. The environment file was identified by path only. Review its Git history and packaging before distributing artifacts. A local ignore rule for addon binaries does not remove files that Git already tracks. See [Architecture](ARCHITECTURE.md) for project boundaries and [Decisions](DECISIONS.md) for proposed directions.

## Maintenance

Update only the affected rows and subsystem guide when work changes. Record the commit or working-tree distinction, command or test artifact, observed outcome, and remaining verification. Keep detailed API descriptions in subsystem docs and the root README.

## Windows G1 multiplayer verification

On the netfox branch, a two-process Blazium LAN smoke run negotiated a 30 Hz netfox clock and rendered motion on both client replicas. The earlier two-robot checkpoint comparison passed. These headless checks do not establish visual smoothness or the updated EOS migration behavior.

Built the matching Blazium 4.8 Windows debug template and exported the G1 project. Two rendered standalone EXEs passed the LAN replica-motion smoke under normal delivery and with 100 ms application-level pose delay and deterministic pose drops. A concurrent initial headless test could not bind the occupied LAN port. A later rendered pair passed on that port. No visual jitter metric or prediction comparison was established.

The final standalone LAN runs also confirmed separate host and client commands in both cases. The forced-relay EOS pair authenticated, found the matching lobby and attempted P2P, but the connection failed before robot replication. EOS migration with netfox timing remains unverified. The exported pack excludes the local environment file. Start the EOS build with credentials supplied through the process environment.

The two-robot variant passed the dual walking and checkpoint comparison marker with a 4,984-byte checkpoint. The test process timed out after printing the marker. The reported Windows disconnect was traced to a missing packed walking policy, which caused the exported peer to leave the lobby during scene startup.

- Offline patrol and checkpoint continuation passed. The checkpoint test measured zero integration-state error across 650 resumed steps.
- Direct-only EOS passed with two distinct identities. The client received poses and checkpoints without stepping its world. Graceful departure promoted the client, which restored epoch 2 and advanced.
- Forced relay passed with two distinct identities. Killing the host process promoted the client, which restored epoch 2 and advanced.
- Live tests used two Windows processes on one machine. Cross-machine play and rejoining after promotion remain unverified.
- An initial Windows export succeeded. The pack contained the G1 assets and excluded the local environment file and tested credential values. The final export rerun timed out during editor startup, so the final live-tested source and the earlier export have different verification coverage.

## Robot starter milestone

Implemented and verified the first shared-world rollback proof for planar bodies and a pushable object over same-machine ENet. The [robot starter guide](ROBOT_STARTER.md) records export tests and replay tolerances. G1 rollback, robot import, possession and EOS parity are separate acceptance gates.

The editor importer and offline articulated arena are implemented. Windows source tests verified G1 and rover import/reimport, separate bindings and contact between two rover copies, and replay of the G1 policy through possession handoffs. Connecting this articulated driver to the verified planar rollback transport remains a separate gate.


## 2026-12-02 contact audit for protected evacuation

Implemented backwards-compatible contact participant IDs and opt-in per-substep body-pair witness retention. Debug and release extensions compiled with VS18/MSVC14.51 against the existing prebuilt MuJoCo3.12.0. Nested netfox source test passed transient contacts, classification, drain/reset timeline handling and exact restored continuation (0.0 max state error). This instrumentation does not establish successful team protection, map portability or multiplayer replay of tactical state. See MUJOCO.md and the nested project's VIP evacuation documentation for separate scenario results.
