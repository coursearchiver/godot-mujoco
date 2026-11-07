# Architectural decisions

This log records decisions supported by the repository and proposals for later review. Append substantive changes with rationale and evidence. Preserve earlier entries and mark superseded decisions explicitly.

| ID | State | Decision and rationale | Tradeoffs and alternatives |
|---|---|---|---|
| ADR-001 | Implemented | Run MuJoCo in-process through `MjWorld` using the GDExtension. The native owner controls model/data lifetime and GDScript drives the scene. | An external simulator process would isolate crashes and support separate language runtimes, at the cost of IPC and deployment complexity. Native builds require matching packaged libraries. |
| ADR-002 | Implemented | Load MJCF and companion assets through Godot file access and MuJoCo VFS. Use static directory queries for the observed Windows binding issue. | Direct OS paths simplify loose-file runs but fail for packed resources. Directory traversal requires scoped asset folders and explicit export inclusion. See commit `8bd65af`. |
| ADR-003 | Implemented | Pair the G1 walking policy with Unitree RL Gym's 12-actuator model. Preserve the 29-DoF Menagerie fall example separately. Evaluate the original network in GDScript. | A generic native inference runtime would support more networks. The current evaluator keeps packaging small and has a specific fixed tensor contract. See commit `4e00f3d`. |
| ADR-004 | Proposed | Use a single authoritative MuJoCo simulator in multiplayer, with ticked pose snapshots for clients. Keep the existing EOS template as a separate validation path. | Running all clients in lockstep would reduce pose bandwidth but requires determinism and recovery guarantees that have not been tested. A dedicated server is an alternative to a migrating listen host. |
| ADR-005 | Proposed | Separate lobby ownership migration from authoritative state restoration. Version the complete checkpoint and invalidate stale authority epochs. | Restarting on host loss is a simpler initial fallback. Full continuation requires native state serialization and gameplay/controller state capture. |
| ADR-006 | Proposed | Keep optional provider inference outside the real-time motor loop. Use typed goals and a scripted fallback before choosing model vendors. | Tighter end-to-end VLA control may be useful later. It increases coupling to observation, timing and safety constraints. |

See [Progress](PROGRESS.md) for implementation evidence and next milestones.

### ADR-007 — G1 Windows transport and handoff

Implemented for two peers. Reuse the OmniSync EOS lobby and peer with a single host-owned MuJoCo simulator. Send render poses independently of reliable checkpoint chunks. Wait for EOS promotion and restore physics and controller state under a new authority epoch. The bounded rewind to the most recent complete checkpoint avoids lockstep determinism requirements.

## Predict the entire shared MuJoCo contact world

Use one match-level MuJoCo driver with Netfox tick and rollback hooks. Predict and restore every body that can affect a contact. Per-character rollback would leave coupled contact state at different ticks. Keep remote interpolation at the presentation layer. Verify bounded replay and measure snapshot cost before moving from planar bodies to articulated robots. See [robot starter verification](ROBOT_STARTER.md).

## Separate imported robot data from placement scenes

The importer regenerates model bindings and preview geometry, and creates the placement scene on first import. Assign movement controllers and instance IDs in the placement scene or in its level instance. This keeps reimport from overwriting gameplay configuration. At match start, build one MuJoCo model from the fixed roster using named attachments, and switch input ownership without recreating motors or bodies.
