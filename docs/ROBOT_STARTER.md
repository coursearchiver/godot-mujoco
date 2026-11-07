# Shared MuJoCo rollback arena

Open `res://robot_starter/SharedRollback.tscn` in Blazium and run the current scene in two instances. Choose **Host** in one window and **Join** in the other. Keep the address at `127.0.0.1` for same-machine testing or enter the host's address for a second machine. The host drives grey and the client drives gold with WASD. Blue is the shared puck. The prototype uses UDP port 29476.

The Windows debug export runs the same scene with `-- --rollback-host` and `-- --rollback-client`. These flags enable scripted drives and end the client after it checks convergence. Add `--rollback-impaired` to both processes to delay gameplay messages by 80–110 ms per direction and drop every fifth input and snapshot. This impairment covers game messages. ENet connection and Netfox clock packets still travel normally. Run `-- --rollback-replay` for the standalone restore test. A pass prints `ROLLBACK NET PASS` or `ROLLBACK REPLAY PASS`, respectively. Keep the PCK and DLLs beside the EXE.

## Simulation and replay

- The host advances one authoritative `MjWorld`. All three spheres share its contacts. The client predicts a copy of the entire world.
- Netfox runs at 30 Hz. Every tick steps MuJoCo exactly five times at 150 Hz, so the substep remainder is always zero. The host buffers two ticks for incoming commands and acknowledges the newest input it consumed. It holds the last accepted command between inputs.
- The host publishes a post-step MuJoCo integration state every two ticks. The client restores a newer matching snapshot in `NetworkRollback.before_loop` and replays the still-predicted ticks in `on_process_tick`. The local drive is immediate. Grey and the puck use a separate interpolated render stream. Replay performs simulation only. The arena has no contact effects or gameplay events.
- The proof uses stateless motors, fixed ownership and a pinned Windows build. Articulated G1 policy memory, possession history and EOS migration are subsequent gates.

## Results

| Test | Result |
| --- | --- |
| Restore then replay 36 ticks through contact | Maximum integration-state component difference 0, tolerance 1e-9 |
| Two exported Blazium 4.8 debug EXEs, normal delivery | 90 replayed ticks, 2.92 mm peak local correction, 227 µs peak replay callback time |
| Same export, impaired game messages | 185 replayed ticks, 36.72 mm peak local correction, 250 µs peak replay callback time |
| Both export cases | Final matching-tick error 0, tolerance 1e-8. Payload estimate 520 bytes using Godot Variant serialization, excluding transport overhead. |

The export pack and packaging log were checked for `.env` and `NoteAboutEnv.txt` entries. The local Windows preset included `*.env`, so the verification export temporarily used safe asset filters. Check the Windows preset before making another build.

The Rocket League reference also uses Netfox ticks, rollback and visual interpolation. Its driver steps Godot physics, while this arena restores MuJoCo integration state as a single unit. Two reference instances connected, but the existing EOS watchdog then interrupted their LAN session. No visual smoothness comparison was measured in these automated runs.
