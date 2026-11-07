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

## Import and place a robot

1. Put the robot-only MJCF and its asset folder inside the demo project. For G1 select `models/g1_walk/g1_12dof.xml`. For the sample wheeled robot select `robot_starter/models/rover/rover.xml`.
2. In Blazium, use **Project → Tools → Import Robot (MuJoCo)**. Enable **MuJoCo Robot Import** in Project Settings → Plugins if needed. The tool compiles the MJCF and generates a placement scene, definition and linked visuals under `robot_starter/imported/<model name>/`. Reimport updates the definition and generated visuals. Controller assignments and placement scene edits are kept in `Robot.tscn`.
3. Open `RobotArena.tscn` and instance the placement scene under **Robots**. Give each copy a unique **Stable ID** using letters, numbers and underscores, starting with a letter or underscore. Position and yaw it in the arena. Use unit scale. The stock roster runs when **Robots** is empty and **Use Sample Roster** is on.
4. Assign **G1Motor.tres** to the compatible 12-actuator G1, or **RoverMotor.tres** to the stock rover. Run the scene, select a robot and press **Take control**. W/S drive and A/D turn. **Release to AI** hands the same robot back to the sample AI. For an actor with an empty **Motor Controller**, the joint test menu lets you choose an actuator and use W/S to test it at reduced power.

The importer accepts one named robot root, named bodies, named joints and named actuators. The preview supports explicit sphere, box, cylinder, capsule and binary STL geoms, with local position and quaternion. Keep STL paths relative to the source folder. Import the robot definition rather than a scene XML that includes ground and lighting. Nested includes, MJCF attachments in the source, textures, heightfields, skin, flex, keyframes and plugin extensions are outside the starter subset. Locomotion controllers require matching actuator and model semantics.

The roster compiler uses MuJoCo [MJCF attachments](https://mujoco.readthedocs.io/en/3.6.0/XMLreference.html#body-attach) to compile the fixed roster into one simulation with unique prefixes. Keep the source MJCF, meshes and policy in the export filters. A Windows editor verification run imported the G1 and rover, then reimported both without altering the placement scenes. A separate roster test compiled the G1 and two rover copies into one world and confirmed the rover collision. The offline arena replay restored MuJoCo integration state, substep remainder, ownership revisions, LSTM hidden/cell memory, previous action and motor targets. The replay reproduced the same result through two possession changes, with zero integration-state error, identical policy memory, 1.10 m of upright G1 movement and a 3,380-byte checkpoint in that run.

## Netfox reference

The first exported proof used the committed Netfox 1.33.1 add-on. A later two-window source run also passed on the local 1.49.4 installation after the editor registered its new autoloads. The latest documentation and the adjacent Netfox checkout cover components such as PredictiveSynchronizer and NetworkSchemas. Check the installed add-on version before using those APIs. The shared planar proof uses the installed rollback-loop signals directly because the MuJoCo integration state is one coupled simulation unit. The current test harness impairs gameplay messages in exported builds because Netfox's built-in simulator disables itself outside the editor.

- [Responsive player movement](https://foxssake.github.io/netfox/latest/netfox/tutorials/responsive-player-movement/)
- [Physics drivers](https://foxssake.github.io/netfox/latest/netfox.extras/guides/physics/)
- [NetworkRollback](https://foxssake.github.io/netfox/latest/netfox/guides/network-rollback/)
- [Interpolation caveats](https://foxssake.github.io/netfox/latest/netfox/tutorials/interpolation-caveats/)
- [NetworkSimulator](https://foxssake.github.io/netfox/latest/netfox.extras/guides/network-simulator/)
