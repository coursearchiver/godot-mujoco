# AI inference providers

## Current state

**Implemented.** The G1 scene loads a fixed local `policy.bin` and evaluates it in GDScript. The policy has a scene-specific observation and action contract. It is local inference, with no provider abstraction.

**Planned.** Optional local and cloud inference, BYOK and provider selection for higher-level embodied AI. No generic ONNX runtime, local model service, hosted model integration, provider credentials flow or automatic provider fallback was found. The EOS credential loader is multiplayer infrastructure.

## Proposed boundary

| Path | Intended use | Tradeoff |
|---|---|---|
| Embedded motor policy | Balance and locomotion at the fixed control rate | Narrow model contract and version-specific test fixtures |
| Local provider | Optional ONNX/native or local service for perception and planning | Hardware, model size, runtime packaging and startup cost |
| Cloud provider | Optional vision or language planning outside the physics loop | Latency, cost, availability, privacy and consent |
| BYOK | User-authorized account access for explicitly supported providers | Credential storage, scope, revocation and billing ownership |

Define a small asynchronous adapter keyed by capability and model identity. Requests should include a typed payload, timestamp, deadline and cancellation handle. Responses should carry a validated result or typed error. Classify timeouts, authentication, quota, invalid output and unsupported capabilities separately. Use one deterministic mock for offline tests before introducing provider SDKs.

Track queue delay, inference time, timeouts and fallback count. Bound concurrent calls and retries, discard stale responses and rate-limit expensive requests. When inference is unavailable, use a scripted behavior or a safe stop. Cloud fallback should be explicit opt-in. Keep high-rate motor control and multiplayer authority independent of provider availability.

## Credentials and data handling

Keep service-owned secrets on a trusted backend. Prefer OS-backed storage for user-owned desktop secrets if a future BYOK feature requires persistence. Collect minimal scopes, redact headers and payloads from diagnostics, and support removal and rotation. Never ship secrets in scenes, client binaries, resource packs, export presets, Git, logs or documentation. Treat local environment files as sensitive. The current Windows preset has an environment-file include filter, and `demo/.env` is tracked. Review the tracked file and export filter through an approved credential-handling workflow before distribution. Its contents were not inspected in this audit. Do not copy this credential-loading pattern into AI adapters.

Ask before sending sensor frames or game context off-device. Minimize payloads, document destination and retention, and validate the returned action independently of model text. Clients should send game intent or validated results through the host protocol. Provider credentials never participate in replication or migration.

Sources: [ONNX Runtime execution providers](https://onnxruntime.ai/docs/execution-providers/), [OpenAI API key security guidance](https://help.openai.com/en/articles/5112595-best-practices-for-api-key-safety).
