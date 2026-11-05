# Embodied AI

## Current capabilities

**Implemented.** The walking G1 is a simulated robot with a learned low-level motor policy. It consumes proprioceptive state and a velocity command. The GDScript behavior chooses from four hard-coded waypoints, drives manually, or turns toward a fixed camera-relative direction. The camera provides player presentation. The policy does not consume rendered images. Read [MuJoCo](MUJOCO.md) for the observation layout, timing and reset behavior.

| Layer | Status | Current evidence or scope |
|---|---|---|
| Motor skill | Implemented | Recurrent G1 walking policy and PD control, in-process |
| Behavior | Implemented | Waypoint patrol, waiting, manual drive and camera-facing mode |
| General navigation | Planned | Waypoint steering currently has no route planner or obstacle avoidance |
| Perception | Planned | State reads exist. No image capture pipeline, object grounding or scene memory was found |
| VLM and LLM | Planned | No model adapter, prompting, structured task planner or reasoning loop was found |
| VLN and VLA | Planned | No instruction-conditioned navigation or vision-language-action policy was found |
| Recovery | Partially Implemented | Fall detection stops stepping. User reset is available. Learned get-up behavior is future work |

## Proposed control hierarchy

```mermaid
flowchart TD
    Obs["Sensors and scene observations"] --> Perception["Perception and grounding"]
    Goal["Player instruction or scripted goal"] --> Planner["Task selection"]
    Perception --> Planner
    Planner --> Nav["Navigation and skill selection"]
    Nav --> Gate["Validate bounded command"]
    Gate --> Motor["Local motor policy"]
    Motor --> World["Authoritative simulation"]
    World --> Obs
```

A VLM can summarize or ground visual observations. An LLM can choose a task or sequence skills. A VLN system can map instructions and observations to navigation goals or decisions. A VLA system can emit actions conditioned on visual and language inputs. These are candidate approaches with different contracts. The project has not selected models or providers. For early integration, prefer a typed goal such as a known waypoint ID or a bounded velocity request. Keep joint torque and collision handling in the proven control loop.

Use timestamped observations, explicit coordinate frames and confidence/validity flags. Include simulated time, model identity and action ordering in policy interfaces. Inference results should expire or be cancelled when observations or authority change. Validate model output against allowed actions, entity ownership, world bounds and speed limits. Keep the simulation independent of network or model response time.

A practical first embodied task is to select one of the existing waypoints using a scripted goal, approach it and stop with observable success/failure. Add a simple obstacle and navigation test before accepting open-ended language. Record completion, falls, unwanted contacts, time-to-goal and inference deadline misses separately.

Sources: [Unitree RL Gym G1 configuration](https://github.com/unitreerobotics/unitree_rl_gym/blob/276801e46c5d433564f24658bac64f254b7d2d4b/deploy/deploy_mujoco/configs/g1.yaml), [RT-2 vision-language-action research](https://robotics-transformer2.github.io/).
