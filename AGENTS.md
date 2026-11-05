# Repository instructions

Before making changes, read [Progress](docs/PROGRESS.md), [Architecture](docs/ARCHITECTURE.md), and the affected subsystem guide. Read [Decisions](docs/DECISIONS.md) before changing a system boundary.

- [MuJoCo](docs/MUJOCO.md) covers models, controllers, native APIs, and smoke tests.
- [Multiplayer](docs/MULTIPLAYER.md) covers EOS, authority, replication, and migration.
- [Embodied AI](docs/EMBODIED_AI.md) and [AI providers](docs/AI_PROVIDERS.md) separate current inference from planned work.

Inspect Git status and the active `demo/project.godot` before editing. The working tree includes the EOS template and may contain a separate local model checkout. Preserve user changes and stage only task-owned files. Keep generated binaries and imports out of commits. Never push without permission.

Use GDScript for game behavior and C++ for native simulation APIs. Keep model assets and policy contracts versioned, preserve upstream-compatible APIs, and keep one owner for each physics body and simulation clock. Avoid widening scope from documentation or planning into implementation.

For code changes, run the smallest relevant headless test and check its expected success marker and exit code. For editor-facing changes, test the intended scene. For native or packaging changes, build the relevant variant and run the packaged scene if templates are available. Record the actual environment and any skipped checks. See [MuJoCo verification](docs/MUJOCO.md#verification) and [multiplayer verification](docs/MULTIPLAYER.md#verification-plan).

Update affected docs and [Progress](docs/PROGRESS.md) when features or verification change. Record consequential decisions and alternatives in [Decisions](docs/DECISIONS.md). Use the status vocabulary from Progress. Keep secrets out of code, documentation, logs, exports, and Git. Avoid reading or printing local credential files when auditing configuration.
