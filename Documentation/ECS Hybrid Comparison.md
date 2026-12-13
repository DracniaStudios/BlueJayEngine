# flecs and EnTT in BlueJay: which system lives where

Comparison · 13 December 2026 · Status: **Proposed**. The split itself is decided (Roadmap, 14 Nov 2026, confirmed by Kuma on 13 Dec 2026: flecs in the engine, EnTT in the games, a hybrid is fine). The per-system homes and the bridge rules below wait on Kuma's approval.

flecs suits the engine because its data is structured and long-lived: hierarchies, prefabs, bulk iteration over stable sets, built-in threading, reflection and JSON. EnTT suits gameplay because gameplay state changes shape all the time: buffs, tags, cooldowns and AI flags are added and removed every few ticks, and sparse-set storage makes that cheap. Neither library's entity IDs, views, signals or snapshots leave the Entity API. Saves and the network use `PersistentId` and `NetId` only, and the two worlds meet at one fixed sync point per tick.

## The two libraries, side by side

Both are vendored and MIT-licensed. The facts below are read from the vendored source in `Source/ThirdParty/` unless another source is linked.

| Topic | flecs v4.2.0 (engine) | EnTT v4.0.0 (games) | What it means for BlueJay |
| --- | --- | --- | --- |
| Storage | Archetype tables. Adding or removing a component moves the whole entity to another table, which Unity calls "resource-intensive" ([Unity Entities](https://docs.unity3d.com/Packages/com.unity.entities@1.3/manual/concepts-archetypes.html)) | Sparse sets, one pool per component. Add and remove are cheap ([ECS FAQ](https://github.com/SanderMertens/ecs-faq)) | Data with a stable shape goes to flecs, and data that is constantly added and removed goes to EnTT |
| Entity ID | 64 bits: 32-bit index, 16-bit generation, flag bits on top (`private/api_defines.h:331-335`) | 32 bits by default: 20-bit index, 12-bit version (`entity/entity.hpp:44-45`) | Two ID spaces that never cross the wire or reach a save (contract #3). EnTT's format "can change in future" ([EnTT wiki](https://github.com/skypjack/entt/wiki/Entity-Component-System)) |
| Language and build | C99 core with a "C++17 API that doesn't use STL containers" (`flecs/README.md:12`). Compiled library | Header-only, requires C++20 (`entt/CMakeLists.txt:96`) | Both fit C++23. EnTT's templates cost compile time in every game file that includes it |
| Hierarchy | Built-in relationships: `ChildOf` and `IsA` (`flecs.h:1842-1845`) | None. Parent links are your own components | Scene graph and transforms belong in flecs |
| Prefabs | `IsA` inheritance with `EcsPrefab`, shared components and per-instance overrides ([Prefabs manual](https://github.com/SanderMertens/flecs/blob/master/docs/PrefabsManual.md)) | None built in | Prefabs belong in flecs, matching the Roadmap's "reference plus overrides" rule |
| Reacting to changes | Observers on `OnAdd`, `OnSet`, `OnRemove` (`flecs.h:1872-1875`). Query change detection works per table: "The changed state of a table is reset after it is iterated" (`flecs.h:4800-4812`) | `on_construct`, `on_update`, `on_destroy` signals (`registry.hpp:964-990`). `on_update` fires only through `patch` or `replace`, not on a direct write | Neither gives free per-field dirty bits. Replication marks fields dirty itself (see Netcode) |
| Event order | Observers run inside the operation that triggers them | Immediate dispatch order "is not guaranteed", and connecting listeners inside handlers "can result in undefined behavior" ([EnTT signals](https://github.com/skypjack/entt/blob/HEAD/docs/md/signal.md)) | Both feed queued events that flush at fixed tick points (contract #15) |
| Threading | Systems spread matched entities across worker threads with `ecs_set_threads`, or run on task threads (`addons/pipeline.h:219-231`). Structural changes are staged per thread ([Flecs Systems](https://www.flecs.dev/flecs/Systems.html)) | The registry "is not thread-safe" ([EnTT wiki](https://github.com/skypjack/entt/wiki/Entity-Component-System)). The organizer builds a task graph but its tasks "aren't executed in any case" (`organizer.hpp:108-114`) | The engine job API (14 Nov "foundational jobs" decision) runs both. flecs's task-thread hook looks like the place to plug it in, which is **unverified** until N0 tries it |
| Reflection | `meta` addon: runtime struct descriptions (`ecs_struct_init`, `addons/meta.h:42`) | `entt::meta` runtime reflection | Contract #4 asks for **one** reflection layer. BlueJay's own layer is the source and registers flecs `meta` types from it for the editor and JSON. `entt::meta` is not used |
| Serialization | JSON for entities and whole worlds (`ecs_entity_to_json`, `ecs_world_to_json` in `addons/json.h`) | Snapshots restore identical IDs only into an empty registry, and data must be restored "in exactly the order it was serialized" ([EnTT wiki](https://github.com/skypjack/entt/wiki/Entity-Component-System)) | Saves go through BlueJay reflection and `PersistentId`, never a library snapshot. flecs JSON is fine for debug dumps and the editor |
| Tooling | REST and explorer addons (`addons/rest.h`, `addons/stats.h`) | Natvis files for the debugger (`entt/natvis`) | The flecs explorer is a free engine inspector in development builds, off in shipping and server builds |

## Which system lives where

Each component type lives in exactly one world, as the Roadmap's 14 Nov inference says. The table assigns each system a home and gives the reason.

| System | Home | Why |
| --- | --- | --- |
| Transforms and hierarchy | flecs | `ChildOf` plus parent-before-child traversal. Stable shape, iterated every frame |
| Scene, prefabs, level loading | flecs | `IsA` prefabs with overrides. JSON scenes per the Roadmap's S1 row |
| Render extraction (renderer step 2) | flecs | Bulk iteration over mesh, material and transform tables, spread across threads |
| Lights, cameras, particles, decals | flecs | Engine-owned presentation data. Headless builds skip these systems |
| Physics bodies and character controller | flecs | Writes `Transform`. Prediction (netcode N3) runs the same controller on client and server, so it belongs to the engine, not one game |
| Animation runtime (ozz, ACL) | flecs | Engine data. Zone servers evaluate root motion and hitboxes only |
| Audio emitters | flecs | Engine data. Never on servers |
| Spatial index and interest cells | flecs | Observers on `Transform` keep the grid current. Netcode N4 and gameplay range queries both use it |
| Replication and network IDs | flecs (module) | `NetId` and replication state are engine data. It reads replicated fields from both worlds through reflection (see Netcode) |
| Editor inspector | flecs | `meta` plus the explorer, fed by BlueJay reflection |
| Stats, health, resources | EnTT | Game rules. Changes often, read by abilities and UI |
| Abilities, cooldowns, casts | EnTT | Short-lived components added and removed every few ticks |
| Buffs, debuffs, status tags (`Stunned`, `InCombat`) | EnTT | The clearest case for sparse sets: frequent add and remove would move flecs entities between tables |
| AI state and blackboards | EnTT | Behavior state changes shape per decision. Navmesh queries stay engine services |
| Inventory, equipment, quests | EnTT | Game data keyed by `PersistentId`. Equipment visuals are sent to flecs at the sync point |
| Game events and commands | EnTT | Queued per contract #15. The engine never reads game types directly |

Two rows are judgment calls. The character controller could live in the game, but prediction needs identical movement code on client and server across every BlueJay game, so the engine owns it and each game only sets its parameters. Health could be engine data because replication sends it, but its rules (damage, regeneration, death) are game logic, and replication reads it through reflection wherever it lives.

## The bridge between the worlds

An entity that exists in both worlds, such as a character, has one `PersistentId` and one engine-side `GameLink` component that holds its EnTT entity. The game side holds the matching flecs entity in its own `EngineLink`. Only the Entity API creates and destroys linked entities, so both halves are created and destroyed together at the sync point and neither is left dangling.

One sync point runs each fixed tick, in a fixed order:

1. Apply input commands (`ApplyCommands(tick)`), which write intents into EnTT.
2. Game systems run in EnTT: abilities, buffs, AI. Their outputs (movement parameters, animation requests, equipment visuals) go into a typed outbound queue.
3. **Sync in:** the engine drains that queue into flecs.
4. Engine systems run in flecs: character controller, physics, animation, transform propagation, spatial index.
5. **Sync out:** values the game needs (position, grounded, hit results) are copied to EnTT, for linked entities that moved only.
6. Events flush, then replication builds snapshots from both worlds.

Game code never joins across worlds inside a loop. When gameplay needs "everything within 10 m", it asks the engine's spatial query service and gets `PersistentId`s or game entities back. This keeps library types out of each other's code, which the Roadmap's seam rule asks for in both directions.

## Netcode in the hybrid

Replication reads fields marked `Replicated` through BlueJay's reflection, so it does not care which world holds them. `Transform`, movement mode and animation state come from flecs, and health, buffs and target come from EnTT. Snapshots are built after step 6 above, when both worlds agree for the tick.

Neither library tracks dirty fields for free. flecs change detection is per table, and EnTT's `on_update` misses direct writes. Replication therefore compares quantized values against the acked baseline (netcode plan, section 5). Push-model change tracking comes later, through writes that go via the Entity API and set a dirty bit.

## Risks

- **Two APIs to learn and debug.** Every bug can be in either world or in the bridge. Mitigation: a debug overlay that shows both halves of a linked entity side by side.
- **Lifecycle bugs at the bridge.** A half-destroyed entity breaks both worlds. Mitigation: only the Entity API creates and destroys linked entities, at the sync point, with an assert that no orphan halves exist after the sync.
- **Copy cost at the sync point.** Copying every character twice per tick scales with crowd size. Mitigation: sync only entities that changed, and profile it in the worst crowd scene before the MMO's numbers are set.
- **flecs threading and the engine job API.** Whether flecs's task threads can run on the engine's jobs is unverified. If they can't, flecs runs single-threaded and the engine parallelizes around it.

## Proposed decisions

**Roadmap line** under the Entity and object model's 14 Nov decision: *Proposed 13 Dec 2026* — Confirmed by Kuma: a hybrid, with flecs in the engine and EnTT in the games. Systems are assigned as in `ECS Hybrid Comparison.md`, each component type lives in one world, linked entities share one `PersistentId`, and the worlds sync once per fixed tick in the documented order.

**Notion rows**, not written:

| ID | Register | Change |
| --- | --- | --- |
| Q-26 | Questions | Status → Superseded. Note: replaced by the Roadmap's 14 Nov hybrid decision, confirmed by Kuma on 13 Dec 2026 (flecs engine-side, EnTT game-side) |
| F-071 | Findings | The flecs and EnTT hybrid needs a bridge: one `PersistentId` per linked entity, create and destroy only through the Entity API, one sync point per tick. Sev Med, Effort M, Status Open |
| R-21 | Risks | Bridge copy cost or lifecycle bugs make the hybrid slower or buggier than one library would be. Early warning: the sync point over 0.5 ms in the worst crowd scene, or an orphaned half-entity in testing. Likelihood Med, Impact Med |
