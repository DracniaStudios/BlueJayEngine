# BlueJay netcode plan: an authoritative zone server

Plan · 12 December 2026, compared with the Roadmap 13 December 2026 · Status: **Proposed**, nothing here is decided until Kuma approves the ADR lines at the end. Eight places where this plan and the Roadmap disagree are listed under [Conflicts with the Roadmap](#conflicts-with-the-roadmap), each waiting on Kuma's answer.

BlueJay's netcode is one authoritative, headless server per zone. Clients send input commands and action requests, never results. The server runs the same fixed-tick simulation as the client and sends each client quantized, delta-encoded snapshots of only the entities near it. The local player is predicted and reconciled, remote entities are interpolated about 100 ms in the past, and the persistent database stores characters but never runs the tick.

GameNetworkingSockets (GNS, vendored at v1.6.1) is the transport. BlueJay writes everything above it: replication, interest management, prediction, interpolation, lag compensation, RPCs and the session layer. GNS's own README says it does not do "Higher level serialization of entities, delta encoding of changed state variables, etc" or compression ([GNS README](https://github.com/ValveSoftware/GameNetworkingSockets#readme)).

Nothing here can be written in sockets yet, and most of it should not be. Q-03 and trigger T-12 defer online work until an offline title ships, and the build has no entity model, reflection or tick counter. The work that is cheap and blocks everything else is contract work on the fixed tick and IDs, milestone N0 below (12–20 hours). The rest is a queue of about 165–290 hours, gated on Kuma's answer to conflict C1 (proposed question Q-37).

## Where things stand

These facts were checked against `main` at `eff9a83` on 12 Dec 2026 and rechecked at `d54bb8a` (after PR #5) on 13 Dec 2026.

| Area | State | Source |
| --- | --- | --- |
| Networking code | Empty folders only: `Source/Runtime/Networking/{Client,Server}/.gitkeep` | repo |
| Compiled modules | `BLUEJAY_MODULES` is `Core` only | `CMakeLists.txt:42` |
| Headless | `BLUEJAY_HEADLESS` exists and defines `BLUEJAY_HEADLESS=1`. Kuma confirmed on 13 Dec 2026 that it means the server build | `CMakeLists.txt:24,142` |
| Fixed tick | `FixedTimestep` has an accumulator and `Alpha()`, but no tick counter, and it drops any backlog past 5 steps. `AppConfig::fixedUpdateRate` defaults to 60 | `Core/Clock.h:29-56`, `Application/Application.h:27` |
| GNS build | Needs Protobuf, which is not vendored. `BLUEJAY_ENABLE_NETWORKING=AUTO` skips GNS with only a status message when Protobuf is missing | `ThirdParty/CMakeLists.txt:25,272-308` |
| Entity model | None. Q-26 says EnTT behind the Entity API until BlueJay's own ECS exists. The Roadmap's 14 Nov decision says flecs in the engine, EnTT in games | Notion Q-26; Roadmap "Entity storage" |
| Reflection | None. Contract #4 says field flags (`Replicated`, `Persist`) should drive replication | Roadmap contracts |

The registers already say a few things about online work. Q-21 defaults co-op to a player-hosted authority, with SpacetimeDB kept for persistent or server-owned state. F-051 defers the SpacetimeDB decision to T-12, and F-049 notes it has no standalone C++ client. The Roadmap lists "A persistent database used as the tick server" as a pitfall, so this plan keeps the database off the tick whatever it turns out to be.

The 2026-12-09 codebase review's candidate 4 (a frame-loop module with an injectable clock) is the same seam N0 needs. The renderer guide's step 2 also plans a `uint32` fixed-tick counter in `Application.cpp` and a `Game::ApplyCommands(tick)` hook. N0 reuses that counter and hook instead of adding a second one, so N0 shrinks if step 2 lands first.

## The contracts netcode depends on

Netcode is where most of the Roadmap's 18 contracts stop being cheap. The table lists what the netcode needs from each one, so the contract can be locked before a packet format depends on it.

| # | Contract | What netcode needs from it | Proposed for BlueJay |
| --- | --- | --- | --- |
| 1 | Coordinates, units, up axis | Quantizer bounds and which axis is "up" | SI meters (Jolt works best in SI units, 0.1–10 m dynamic objects). The up axis is still undecided, so this plan says "horizontal" and "vertical" instead of naming one |
| 2 | Fixed-tick seam | Tick numbers in every command and snapshot | A `uint32` tick counter is canonical sim time. Packets carry the low 16 bits and widen against the receiver's last known tick |
| 3 | Handles vs stable IDs | Packets never carry EnTT/flecs entity values or pointers | Three ID types: `NetId`, `PersistentId`, `PlayerId` (see below) |
| 4 | Reflection with field flags | Which fields replicate, to whom, with what quantizer | `Replicated` plus an audience (`Everyone`, `OwnerOnly`, `Party`) and a quantizer tag per field. Until reflection exists, hand-written serializers for 3–4 components |
| 5 | String, asset and type IDs | Message type IDs, content IDs (buffs, items, animations) | Wire IDs are fixed-width hashes or registry indices, versioned with the protocol |
| 9 | RNG streams | Loot, crits and procs | Server-only authoritative RNG. The client never rolls anything that matters |
| 10 | Determinism promise | Whether lockstep or rollback is possible | Decided 14 Nov as "same-binary at most". This plan needs no bit-exact determinism: the server corrects the client |
| 15 | Event ordering and flush | When RPCs and events run inside a tick | Received commands apply at the start of the tick they name. Outgoing events flush once, after simulation |
| 16 | Player identity and authority | Who owns a character, who writes stats | An opaque `PlayerId` from login. All progression is server-written |

**The three IDs.** A `NetId` is 32 bits, assigned by the zone server, and means "this entity in this zone right now": 24 bits of index and 8 of generation, so a reused slot is never confused with the old entity. A `PersistentId` is 64 bits and names things that survive a logout (characters, items, placed objects), and it lives in the database and in saves. A `PlayerId` is the account, tagged with its platform, as contract #16 asks. A character crossing zones keeps its `PersistentId` and gets a new `NetId`.

## Systems

### 1. Transport (bought: GNS)

GNS gives BlueJay connections, reliable and unreliable messages, lanes, encryption and simulated bad networks. The engine wraps it behind its own `NetTransport` interface so gameplay never sees GNS types, the same rule contract #11 applies to graphics. The table below is read from the vendored headers in `Source/ThirdParty/gamenetworkingsockets/include/steam/`.

| GNS fact | Header | What BlueJay does with it |
| --- | --- | --- |
| Unreliable messages can exceed one MTU, but "if any piece of the message is lost, the entire message will be dropped" | `steamnetworkingtypes.h:957-959` | Keep each snapshot message at or under `k_ESteamNetworkingConfig_MTU_DataSize`, the read-only "Maximum message size you can send that will not fragment" (`:1277-1279`). A large snapshot splits into several self-contained messages |
| Reliable messages go up to `k_cbMaxSteamNetworkingSocketsMessageSizeSend` = 512 KB, with fragmentation done for you | `:846`, `:1015-1024` | Reliable lanes carry events, inventory and the initial zone state |
| Lanes: "The *only* strong guarantee is that *reliable* messages on the *same lane* will be delivered in the order they are sent" | `isteamnetworkingsockets.h:470-486` | Each ordered stream gets its own lane, and nothing relies on order across lanes |
| Nagle is on by default; the header suggests `NoNagle` on "the last message sent ... in the server simulation tick" | `steamnetworkingtypes.h:970-985` | The server sends one batch per client per tick and sets `NoNagle` on its last message |
| Send rate defaults to 256K bytes/sec, and min and max "should always be set to the same value" | `:1235-1242` | The per-client budget is a CVar set through both values |
| Fake loss, lag and jitter are config values (`FakePacketLoss_Send`, `FakePacketLag_Send`, `FakePacketJitter_Send_Avg/Max`) | `:1422-1454` | The network-condition test matrix runs on these, with `tc netem` on Linux as a second check |
| `k_ESteamNetworkingConfig_Unencrypted` and `IP_AllowWithoutAuth` exist | `:1265`, `:1290` (unencrypted is "Not allowed (the default)") | Dev builds only. Shipping builds refuse both (Roadmap pitfall: "Unencrypted transport left on outside development") |

The encryption is AES-GCM-256 per packet with Curve25519 key exchange ([GNS README](https://github.com/ValveSoftware/GameNetworkingSockets#readme)). Steam Datagram Relay is not available to the open-source build ([Steamworks SDR](https://partner.steamgames.com/doc/features/multiplayer/steamdatagramrelay)), which does not matter for dedicated zone servers on public IPs.

**Lanes, proposed:**

| Lane | Direction | Reliability | Carries |
| --- | --- | --- | --- |
| 0 Control | both | reliable | Handshake, protocol version, auth ticket, time sync, zone handoff |
| 1 Gameplay | both | reliable | Action requests, server events (damage, death, loot), chat |
| 2 Owner state | server → client | reliable | Inventory, quest log, currency: the owning client only |
| 3 State | both | unreliable | Snapshots (server → client), input commands (client → server) |

Build blocker: GNS needs Protobuf, and the `AUTO` setting hides a missing one. N1 makes networking builds fail loudly, using `BLUEJAY_ENABLE_NETWORKING=ON` in a dedicated preset.

### 2. Session and zone layer

A player logs in to a login service, which checks the account and returns a short-lived signed ticket and a zone address. The client connects to that zone server over GNS and presents the ticket on lane 0. The zone server checks the signature and expiry and loads the character by `PersistentId`, and only then spawns it. The login service is plain HTTPS, not part of the game protocol.

A zone server is one headless BlueJay process (`BLUEJAY_HEADLESS=1`) that owns one region of the world. Moving to another zone is a handoff. The old server saves the character, sends the client a handoff ticket on lane 0 and despawns it, and the client connects to the new server. Seamless borders, where two servers share an edge, are cut from this plan (see Cuts).

The Roadmap's S5 rows set what a zone server runs and what it skips. It runs physics for its own zone only, and of animation it evaluates only root motion and hitboxes. It opens no audio device, window or renderer, which is what `BLUEJAY_HEADLESS` already strips. Server work goes through the engine job API like every other subsystem (the 14 Nov "foundational jobs" decision).

Persistence is asynchronous and never inside a tick. The zone server writes a character at logout, at a handoff, every few minutes, and at once for anything that moves value between players (trades, mail). The database choice stays open until T-12, as F-051 says: SpacetimeDB is a candidate, with its known limits (BSL 1.1 allows "no more than one SpacetimeDB instance in production", no standalone C++ client per F-049). The Roadmap adds that SpacetimeDB's standalone mode has no SSL ([docs](https://spacetimedb.com/docs)). Until then, a file-backed store behind a `CharacterStore` interface is enough to test handoff.

**Hosting.** A zone server runs under a service manager, as the Roadmap's S3 row asks: readiness notification, restart on failure and a watchdog (`Type=notify`, `Restart=on-failure`, `WatchdogSec` in [systemd.service](https://www.freedesktop.org/software/systemd/man/latest/systemd.service.html)). Its UDP port is published explicitly, because Docker warns that "Publishing container ports is insecure by default" ([Docker](https://docs.docker.com/engine/network/port-publishing/)). Server crashes write core dumps, per the Roadmap's crash-reporting S5 row. This is milestone N8.

### 3. Tick and time sync

The server and every client simulate on the same fixed tick and count ticks with a `uint32`. The tick rate is a per-title setting. The Roadmap calls 60 Hz typical and the code defaults to 60, while this plan first proposed **30 Hz** for an MMO zone server, half the work of 60 Hz. That is conflict C5 below. Source runs a 15 ms timestep ([Valve, via SMN mirror](https://gist.github.com/CoolOppo/fe0586836de3fb2f90f9)), but a shooter needs that and tab-style MMO combat probably doesn't. Snapshot send rate is separate from the tick rate (see Interest management).

The client runs its own tick slightly ahead of the server, so that each input arrives just before the server needs it. It estimates the server's tick from the last snapshot's tick plus half the RTT (GNS reports `m_nPing` in `SteamNetConnectionRealTimeStatus_t`) plus a small safety buffer. The server reports, in each snapshot, how many ticks of commands it had buffered for that client. The client then speeds its tick up or slows it down by a few percent instead of jumping, which Unity's netcode also does with "small changes to the time progress" ([Unity time sync](https://docs.unity3d.com/Packages/com.unity.netcode@1.5/manual/time-synchronization.html)).

`FixedTimestep` needs two changes first. It needs the tick counter, and dropping backlog past 5 steps must be visible, because on a server that silently slows the zone. Once the counter exists, every log line also records the tick, as the 14 Nov logging decision asks. Logging each drop is enough for now, and EVE's time dilation is the grown-up version of the same idea ([EVE](https://www.eveonline.com/article/time-dilation-hows-that-going)).

### 4. Input commands (client → server)

The client never says "I am at X". It sends what the player pressed, stamped with the tick it applies to. Each unreliable packet repeats the last 3–4 commands, so one lost packet costs nothing, and the server ignores ticks it already ran.

| Field | Type on the wire | Notes |
| --- | --- | --- |
| `tick` | 16 bits, widened by the server | The tick this command is for |
| `moveAxes` | 2 × int8 | Movement input, −127..127 |
| `buttons` | 16-bit mask | Jump, sprint, walk, auto-run and similar held states |
| `viewYaw`, `viewPitch` | 16 bits each | Camera direction, needed for facing and aim |

Ability use, looting, trading and chat are not inputs: they are action requests on lane 1 (see RPCs). This keeps the input command small and fixed-size, and it matches the Roadmap's S1 shape `InputCmd{seq, tick, buttons, axes, view}`. Gameplay already reads actions rather than devices (contract #13), so the input command is built from the action layer, not from raw keys.

The server validates every command. Axes are clamped, the movement result must be possible for that character at that speed, and a client that sends too many commands per second is throttled. This is the anti-cheat that matters most: the server owns every value (Roadmap, "Server-owned value").

### 5. Replication: snapshots and deltas

Each tick the server decides what each client should see and sends it a snapshot on lane 3. A snapshot holds the server tick, the last command tick it applied for this client, the buffer report, and for each relevant entity its `NetId` and the fields that changed. Spawns and despawns ride in the same snapshot, so an entity's first state and its existence arrive together.

Deltas are encoded against the newest snapshot the client has acknowledged, as in Fiedler's snapshot compression: the client acks "the most recent snapshot I have received is snapshot n", and the server moves its baseline forward ([Fiedler, Snapshot Compression](https://gafferongames.com/post/snapshot_compression/)). Each entity carries one bit for "unchanged", then a mask of changed fields. The server keeps a ring of the last 32 snapshots per client. If the acked one has fallen out of the ring, it sends that client full state again.

Fields are quantized before they are compared, so tiny float noise never counts as a change. Contract #4 says reflection flags drive replication, and the Roadmap's P9 needs P4 (reflection) first. This plan first proposed hand-written `Serialize(BitStream&, T&)` functions for three or four components until reflection exists, which is conflict C2. Either way, the `Replicated` flag and quantizer tag are the end state, and contract #4's field IDs keep the wire format stable.

Push-model change tracking comes later. Riot's switch to it gave a "100x to 10000x performance improvement" in many cases ([Riot](https://technology.riotgames.com/node/112)), but it needs the ECS's change signals first. Version 1 compares quantized values against the baseline, which is simple and correct.

### 6. Interest management

An MMO zone server cannot send every entity to every client. The zone is divided into a grid of interest cells (proposed: 32 m). Each client sees the entities in the cells within its view radius. An entity enters a client's set at the enter radius and leaves only past a larger leave radius, so entities on the edge do not flicker in and out.

Leaving interest is not dying. In Unity's netcode, an entity that becomes irrelevant arrives on the client as a destroy ([Unity](https://docs.unity3d.com/Packages/com.unity.netcode@1.6/manual/optimizations.html)), and the Roadmap lists "Death FX driven by destroy messages" as a pitfall. BlueJay's despawn message therefore carries a reason (`OutOfInterest`, `Destroyed`, `Logout`), and death is its own event on lane 1.

Not every visible entity needs updates every tick. Each entity in a client's set has a priority that grows each tick it is not sent, scaled by distance band and importance, and the server fills the client's per-tick byte budget from the top. This is Fiedler's priority accumulator ([State Synchronization](https://gafferongames.com/post/state_synchronization/)). Proposed bands at a 30 Hz tick:

| Band | Who | Target rate |
| --- | --- | --- |
| Self | The client's own character | Every tick (30 Hz) |
| Near | Party, current target, within 20 m | 15 Hz |
| Mid | 20–60 m | 5–10 Hz |
| Far | 60 m to view radius | 2 Hz, position and yaw only |

Fortnite's numbers show where per-connection relevancy breaks: at "100 players and about 50,000 replicated actors" it "will bottleneck the server's CPU" ([Replication Graph](https://dev.epicgames.com/documentation/en-us/unreal-engine/replication-graph-in-unreal-engine)). The cell grid is BlueJay's version of the replication graph's spatial node, and it is the shape the Roadmap says to lock early.

### 7. Client prediction and reconciliation

The local player moves the moment a key is pressed. The client runs the same movement code as the server on its own input and keeps every command the server has not yet confirmed. When a snapshot arrives, the client resets its character to the server's state at that snapshot's acked tick, replays the unconfirmed commands, and compares. Gambetta describes the loop ([Client-Side Prediction and Server Reconciliation](https://www.gabrielgambetta.com/client-side-prediction-server-reconciliation.html)).

Only the character controller is predicted. Damage, deaths, loot and resource spending are not: outcomes that cannot be taken back wait for the server, as the Roadmap summarizes Gambetta. An ability press can start its animation or cast bar at once, and a rejected request cancels it. One-shot effects such as sounds and particles play only on a command's first run, never on a replay, as Bernier warns ([Valve](https://developer.valvesoftware.com/wiki/Latency_Compensating_Methods_in_Client/Server_In-game_Protocol_Design_and_Optimization)).

A small error is not snapped. The client moves the character to the corrected position at once, but the visual mesh keeps an offset that decays over about 100 ms. A large error (a teleport, a knockback the client didn't predict) snaps. The threshold is a CVar, tuned under the loss matrix.

Prediction only works if client and server run the same movement code on the same tick. It does not need bit-exact determinism, because the server corrects the client every snapshot. That fits the 14 Nov decision of "same-binary at most".

### 8. Entity interpolation

Remote entities are drawn in the past, blended between the two snapshots around the render time. Gambetta's article shows them one update interval behind ([Entity Interpolation](https://www.gabrielgambetta.com/entity-interpolation.html)), and Source's default is 100 ms ([Valve](https://gist.github.com/CoolOppo/fe0586836de3fb2f90f9)). This plan sets the delay to two snapshot intervals of the entity's band, so one lost snapshot still leaves something to blend toward. Near entities at 15 Hz are then about 133 ms behind instead of 100, which is conflict C7.

If the buffer runs dry, the client extrapolates for at most one interval and then holds the entity still. Events from the server (a hit, a death) carry a tick and are played when the interpolated view reaches that tick. Otherwise the damage number appears before the sword lands.

Interpolation is presentation. It runs on the client only and is compiled out of headless servers. The fixed-tick `Alpha()` already exists for the local player's own interpolation.

### 9. Lag compensation

Lag compensation lets the server judge a hit against what the attacker saw. Valve's formula is "Command Execution Time = Current Server Time - Packet Latency - Client View Interpolation" ([Valve SMN mirror](https://gist.github.com/CoolOppo/fe0586836de3fb2f90f9)). The server keeps one second of position and hitbox history per entity and rewinds to that time for the check.

The Roadmap's S2 row includes lag compensation for hitscan, but most MMO combat doesn't need it (conflict C6). A targeted ability is checked against range and line of sight with a small tolerance for latency, which is cheaper and harder to abuse. Rewind is only for skillshots and projectiles, and it is capped (proposed 200 ms) so a high-latency attacker cannot hit someone who has long since left cover. N6 waits until a game has a skillshot.

### 10. RPCs and events

Client → server requests are typed messages on lane 1: `UseAbility{abilityId, targetNetId, tick}`, `Loot`, `Trade`, `Chat`. The server treats each one as a request. It checks range, cooldown, resources, line of sight, rate limits and ownership, then accepts it or sends a rejection with a reason code.

Server → client events are also typed and carry a tick: damage, heals, deaths, buff applied, loot dropped, chat. Message type IDs are stable numbers registered in one table and versioned with the protocol, never C++ type names, because `type_name` differs between MSVC and GCC/Clang (contract #5). Events raised while handling a message go to the next flush, as contract #15 says.

Text that players see goes over the wire as `loc` keys plus arguments, never as finished strings. The Roadmap's S5 localization row says "key+args over the wire".

## What goes over the wire

All sizes assume SI meters and a 30 Hz tick. "Delta" means sent only when changed since the acked baseline. The up axis is contract #1's to decide, so the table says horizontal and vertical.

| Data | Audience | Lane | Wire format (proposed) | When sent |
| --- | --- | --- | --- | --- |
| `NetId` | everyone in interest | 3 | 32 bits on spawn. In updates, a delta from the previous `NetId` in the same snapshot (sorted), usually under 8 bits | Every entity entry |
| Archetype / content ID | everyone | 3 | 16–32 bits, from the content registry | Spawn only |
| Position | everyone | 3 | Interest cell (2 × int16) on spawn and on cell change. Offset in the cell: horizontal 2 × 14 bits over 32 m (≈2 mm), vertical 18 bits over 1,024 m (≈4 mm) | Delta, by band |
| Rotation, characters | everyone | 3 | Yaw only, 12 bits (≈0.09°) | Delta, by band |
| Rotation, physics objects | everyone | 3 | Smallest-three quaternion, 2 + 3 × 9 = 29 bits ([Fiedler](https://gafferongames.com/post/snapshot_compression/)) | Delta, by band |
| Velocity | Near band | 3 | 3 × 11 bits over ±32 m/s | Delta. Lets interpolation curve instead of zig-zag |
| Movement mode | everyone | 3 | 3–4 bits (ground, air, swim, mounted, dead) | Delta |
| Animation state | everyone | 3 | Locomotion state ID (8 bits) plus action montage ID (16 bits) and its start tick | Delta. The client works out blends, IK and cosmetic effects itself |
| Health, mana, other pools | everyone (health); self and party (others) | 3 | Exact integers: current and max as uint16 or uint32. Others see health as a 7-bit percentage | Delta |
| Buffs and debuffs | everyone (visible ones); self (all) | 3 | Per buff: buff content ID (16 bits), stacks (8 bits), end tick (16 bits, relative) | On change only |
| Target | everyone | 3 | Target `NetId` | On change |
| Equipment visuals | everyone | 1 | Item content IDs per visible slot | On change, reliable |
| Name, guild, faction | everyone | 1 | Strings once per session, then `PersistentId`-keyed cache | Spawn |
| Inventory, currency, quests, cooldowns | owner only | 2 | Full on login, then per-slot changes | On change, reliable |
| Last applied command tick, buffer report | owner only | 3 | 16 + 8 bits | Every snapshot |
| Combat events, deaths, loot, chat | relevant clients | 1 | Typed messages with a tick and `loc` keys | When they happen |

**World size.** The wire format above doesn't care how big the world is, but the simulation does. Jolt's floats are accurate "within roughly 5 km from the origin", and an all-double build "has been measured to run more than 2x slower" ([Jolt Architecture](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md)). The Roadmap's S5 rows ask for large-world coordinates when a world outgrows floats. Keeping every zone within 5 km of its own origin avoids that, which is conflict C8.

**Never sent:** meshes, textures, sounds or animation clips (only content IDs both sides already have), anything the client can compute (cosmetic particles, IK, blend weights, footsteps), entity-library IDs or pointers (contract #3), RNG state, and anything the client is not allowed to know (other players' inventories, hidden enemies, loot tables).

**Bandwidth estimate [P].** A Near-band character that moves and turns costs about 70–90 bits per update after deltas: the `NetId` delta, the field mask, the position delta, yaw and occasional animation changes. At 15 Hz that is about 150 bytes a second per entity, so 100 nearby characters cost about 15 KB/s, plus Mid and Far bands and events. That is well inside GNS's 256 KB/s default send rate, but it is an estimate to be replaced by N7's measurements.

## Milestones, as a queue

Kuma's calendar has no BlueJay block yet, so this is a queue sized in hours, not a schedule. Lane A (the Unreal game) wins every collision with its fixed dates. The hours are estimates [P] for one developer who knows C++ but is new to netcode, with no slack for the build problems the 2026-12-09 review found.

| # | Milestone | Needs first | Done when | Hours |
| --- | --- | --- | --- | --- |
| N0 | **Tick and ID contracts.** Tick counter (shared with renderer step 2's `fixedTicks`) and visible backlog drops in `FixedTimestep`, moved into `namespace BlueJay`. The tick on every log line. `InputCmd` built from actions and fed through `ApplyCommands(tick)`, recorded and replayed. `NetId`, `PersistentId`, `PlayerId` types. ADR for this plan | Nothing (can start now) | A test in `Source/Tests` replays recorded `InputCmd`s to the same state, headless. The ADR is merged | 10–20 (less if step 2 lands first) |
| N1 | **Transport bring-up.** Protobuf dependency, a `networking` preset that fails without it, `NetTransport` over GNS, a headless echo server and client, fake lag and loss settings as CVars | N0, C1 answered | Client and server connect, exchange reliable and unreliable messages across lanes, and log ping and loss under 150 ms and 5% fake loss | 10–16 |
| N2 | **Replication v1.** `BitStream`, quantizers, serializers for Transform, Health, Movement mode and Animation state (hand-written or reflected, per C2), spawn and despawn with reasons, full snapshots, then deltas with acks | N1, an Entity API seam (flecs or EnTT, per C4), reflection if C2 says so | 8 headless bot clients see the same entity state as the server, and bandwidth per entity is logged | 30–50 |
| N3 | **Prediction, reconciliation, interpolation, time sync** | N2, a character controller | At 150 ms RTT and 5% loss the local player feels immediate, corrections are smooth, and remote players move without visible stutter | 30–50 |
| N4 | **Interest management.** Cell grid, enter and leave radii, distance bands, priority accumulator, per-client byte budget | N2 | 200 server-side entities with 8 clients stay under the byte budget, and leaving interest never plays death effects | 20–35 |
| N5 | **RPCs and session.** Typed requests and events, validation, login ticket stub, zone handoff, file-backed `CharacterStore` | N2 | A character logs in, casts, loots and moves to a second zone process with its state intact | 30–60 |
| N6 | **Lag compensation** for skillshots | N3, a game that has a skillshot | A skillshot that hits on the attacker's screen at 150 ms RTT hits on the server, and rewind never exceeds the cap | 10–20 |
| N7 | **Network-condition matrix and bots** | N3, N4 | The Roadmap's S2 gate passes: clients stay consistent at 100–150 ms RTT with 2–5% loss, and bandwidth is measured | 15–25 |
| N8 | **Hosting operations.** systemd unit with readiness notify, restart on failure and watchdog. Explicit UDP port publishing. Core dumps | N1 | The Roadmap's S3 gate passes: the server survives crash-restart and watchdog tests | 8–15 |
| | **Total** (plus 5–10 h if C3 picks a listen host) | | | **163–291** |

At 4 hours a week that is about 40–70 weeks after N0, so the full plan lands somewhere in late 2027 or 2028 if no other engine work competes. It cannot start before the Entity API seam, the character controller and the platform seam from the review exist, and those are not in this plan's hours. These gates need the re-baseline the project instructions ask for, and this plan only commits to N0.

**Cuts, made to fit the hours:**

- No peer-to-peer, ICE or relay. Zone servers are dedicated, on public addresses. A listen host, if C3 keeps it, works only over LAN or a direct address.
- No seamless zone borders or multiple processes per zone. One process owns one zone, and players cross by handoff.
- No push-model change tracking until the ECS has change signals.
- No compression beyond quantization and deltas.
- No database choice before T-12. A file-backed store stands in.
- No lag compensation until a game has a skillshot (N6 is optional).
- No client anti-cheat. Server authority and validation are the only defense in this plan.

## Conflicts with the Roadmap

Compared on 13 Dec 2026 against `Documentation/Game Engine Roadmap.md` (unchanged since `eff9a83`). Each row gives the Roadmap's position, this plan's, and a recommendation. **Every row is waiting on Kuma's answer**, and the plan text above names the conflict wherever it applies.

| # | Topic | Roadmap says | This plan said | Recommendation |
| --- | --- | --- | --- | --- |
| C1 | When netcode starts | P9 Online needs P3, P4 (reflection, resource GUIDs) and P6 (stable IDs, Entity API). The 14 Nov "piece by piece" decision builds the engine from what a game needs. Q-03 and T-12 defer online work | N1–N7 queued as soon as Q-37 allows, before P4 and P6 exist | **A:** only N0 now. N1 onward waits for P4, P6 and a game that needs online (follows the Roadmap). **B:** N1–N2 now as engine research, ahead of the bring-up order |
| C2 | Serializers before reflection | Contract #4: reflection flags drive saves, replication and the inspector | Hand-written serializers for 3–4 components until reflection lands | **A** if C1 is A: wait for reflection and generate them. **B:** hand-written now, replaced later (throwaway work, about 5–8 h) |
| C3 | Host model | S2: "One server model ... The listen host is that server plus a local client". Q-21 defaults co-op to player hosting | Dedicated zone servers only; listen hosting cut | **A:** one server model that runs as a dedicated zone or as a listen host over LAN or a direct address (+5–10 h, keeps co-op games possible). **B:** dedicated only |
| C4 | Which ECS | 14 Nov decision: flecs (archetype) in the engine, EnTT in games | EnTT behind the Entity API, per Notion Q-26 (answered 8 Oct 2026, before the 14 Nov decision) | **A:** follow the newer Roadmap decision (flecs in the engine) and mark Q-26 Superseded. **B:** keep Q-26 (EnTT) and record a new Roadmap line. Netcode only touches the Entity API either way |
| C5 | Tick rate | Loop S1: 60 Hz typical. Code default `fixedUpdateRate = 60`. Source uses a 15 ms step | 30 Hz zone tick | **A:** per-title setting with a 60 Hz default. The MMO title picks its own rate when its combat is designed (Q-38). **B:** fix 30 Hz for zone servers now |
| C6 | Lag compensation | S2 package includes "Lag compensation for hitscan" | Optional (N6) until a game has a skillshot | **A:** optional until a hitscan or skillshot exists. **B:** required as part of the S2 package |
| C7 | Interpolation delay | "Remote entities interpolated ~100 ms behind" | Two snapshot intervals per band (Near ≈ 133 ms at 15 Hz) | **A:** two intervals per band, so far entities update less often without stutter. **B:** a fixed 100 ms for everyone, which needs Near at 20 Hz or more |
| C8 | World size | Math and Scene S5: large-world coordinates (double or fixed-point with local float frames) once worlds exceed float precision | Not addressed | **A:** every zone stays within 5 km of its own origin, so floats and Jolt's default build are enough. **B:** large-world coordinates from the start (Jolt measured all-double at "more than 2x slower") |

Rows that only differ in timing are not conflicts. The Roadmap puts tick sync, spatial relevancy, packet compression and multi-process simulation at S4–S5, and this plan pulls some earlier because BlueJay's goal is an MMO. Its guidance agrees: "Designing replication around per-connection relevancy sets from the start keeps the whole path open."

The plan also gained details the Roadmap asks for and it had left out: server-side scope (physics per zone, root motion and hitboxes only, no audio), the tick on every log line, SpacetimeDB's missing SSL in standalone mode, and hosting operations (N8).

## Proposed decisions (not written anywhere yet)

**Roadmap or ADR lines,** each to be added under the Networking section on approval:

1. *Proposed 12 Dec 2026* — Authority: one authoritative headless server process per zone. Clients send input commands and action requests only. The persistent store saves characters asynchronously and never runs the tick.
2. *Proposed 12 Dec 2026* — Transport: GameNetworkingSockets v1.6.1 behind an engine `NetTransport` interface, with four lanes (control, gameplay, owner state, state). Encryption and authentication are always on outside development builds.
3. *Proposed 12 Dec 2026* — IDs: a 32-bit zone-scoped `NetId` (24-bit index, 8-bit generation), a 64-bit `PersistentId` and an opaque platform-tagged `PlayerId`. No ECS entity value crosses the wire (contract #3).
4. *Proposed 12 Dec 2026* — Time: a `uint32` tick counter is canonical simulation time. The tick rate is a per-title setting (60 Hz default; the MMO zone rate is C5), snapshot rates are set per interest band, and clients slew their tick instead of jumping.
5. *Proposed 12 Dec 2026* — Positions on the wire are an interest-cell index plus a quantized offset in the cell, in SI meters. Character rotation is yaw only.
6. *Proposed 12 Dec 2026* — No lockstep or rollback. Prediction covers the local character controller only, and server correction replaces bit-exact determinism (consistent with contract #10's 14 Nov decision).

**Notion register rows to add,** after the current highest IDs (F-067, R-19, A-30, Q-36, T-41):

| ID | Register | Text | Links |
| --- | --- | --- | --- |
| F-068 | Findings | `FixedTimestep` has no tick counter and silently drops any backlog past 5 steps, so nothing can stamp commands or snapshots with a tick, and a server would slow without saying so. It is also outside `namespace BlueJay`. Sev Med, Effort S, Status Open | Contract #2, review 2026-12-09 candidate 4, N0 |
| F-069 | Findings | GNS needs Protobuf, which isn't vendored, and `BLUEJAY_ENABLE_NETWORKING=AUTO` skips networking with only a status line. A networked build can silently have no transport. Sev Med, Effort S, Status Open | N1 |
| F-070 | Findings | BlueJay's goal is an MMORPG engine, but Q-03 and T-12 defer all online work until an offline title ships, and Q-21's default is player-hosted co-op. Netcode contracts (tick, IDs, positions) are cheap now and costly later. Sev High, Effort S, Status Open | Q-03, Q-21, T-12, Q-37 |
| R-20 | Risks | Netcode (about 160–280 h) competes with the renderer and ECS for Lane C's few hours, and is the first thing cut, so the contracts it depends on get locked by accident instead of on purpose. Likelihood High, Impact High | Early warning: a packet or save format ships before N0's ADR |
| A-31 | Assumptions | BlueJay's first online game uses targeted (tab-style) combat, so a 30 Hz tick and range-plus-tolerance checks are enough, and rewind lag compensation is optional. If wrong: 60 Hz tick and N6 become required, roughly doubling server CPU and adding 10–20 h | Validate when the first online title's combat is designed |
| Q-37 | Questions | May BlueJay's netcode work (N1 onward) start before T-12 fires and before the Roadmap's P4 and P6, overriding Q-03 for the engine while the games stay offline-first? Default used: only N0 starts now (conflict C1) | F-070 |
| Q-38 | Questions | Zone tick rate and combat model: 30 Hz with targeted combat, or 60 Hz with skillshots? Default used: 30 Hz | A-31, ADR line 4 |
| T-42 | Revisit triggers | A replicated component, network message or save format is about to merge → N0's ADR and contracts #1–#4 must be approved first | F-070, R-20 |

## Open questions

- **Up axis.** Contract #1 is still open. The quantizer bounds in the wire table don't depend on which axis is up, but the code will.
- **Movement physics.** Prediction assumes a kinematic character controller, not a Jolt rigid body. The Roadmap lists "Who owns the character controller" as an internal conflict.
- **Server platform.** Headless servers on Linux need the `linux-debug` preset to build all of Core with `BLUEJAY_HEADLESS=ON`. That has not been tried.

## Sources

Primary sources read for this plan, 12 Dec 2026:

- GameNetworkingSockets v1.6.1 vendored headers: `Source/ThirdParty/gamenetworkingsockets/include/steam/steamnetworkingtypes.h` and `isteamnetworkingsockets.h` (line numbers in the transport table), and its [README](https://github.com/ValveSoftware/GameNetworkingSockets#readme).
- Glenn Fiedler, [Snapshot Compression](https://gafferongames.com/post/snapshot_compression/) and [State Synchronization](https://gafferongames.com/post/state_synchronization/).
- Gabriel Gambetta, [Client-Side Prediction and Server Reconciliation](https://www.gabrielgambetta.com/client-side-prediction-server-reconciliation.html) and [Entity Interpolation](https://www.gabrielgambetta.com/entity-interpolation.html).
- Yahn Bernier, [Latency Compensating Methods](https://developer.valvesoftware.com/wiki/Latency_Compensating_Methods_in_Client/Server_In-game_Protocol_Design_and_Optimization), and Valve's Source multiplayer networking page ([mirror](https://gist.github.com/CoolOppo/fe0586836de3fb2f90f9)).
- Taken from the Roadmap's own citations, not re-read: Unity netcode (time sync, relevancy), Unreal Replication Graph, Riot push-model, EVE time dilation, SpacetimeDB license, Steamworks SDR.
- Project records: `Documentation/Game Engine Roadmap.md` (contracts, Networking and hosting, Game loop and time), the Notion BlueJay Engine Review registers (Q-03, Q-21, Q-26, F-049, F-051, T-12), and the 2026-12-09 codebase review.
