# SyncWatch — Architecture Sheet

Lightweight watch party: **shared timeline and control**, not shared media bytes. Each client plays locally via **YouTube IFrame Player API** and **Plex Web API**; the system only synchronizes **state and intent**.

---

## 1. Goals

| Goal | Description |
|------|-------------|
| Real-time sync | Play, pause, seek, and scrub feel aligned across participants (target: sub-second under normal conditions). |
| No app-hosted streaming | No proxying or re-hosting video; compliance and bandwidth stay with YouTube/Plex and the user’s Plex server. |
| Dual backends | Same room abstraction supports **YouTube** (public embed) and **Plex** (authenticated user + their server). |
| Lightweight ops | Small moving parts: one real-time service + static client; optional small DB for rooms persistence. |

---

## 2. Non-goals

- Transcoding, relaying, or recording streams.
- Guaranteeing frame-perfect sync (network and API latency vary).
- Managing YouTube ads policy beyond what the iframe exposes (ads may desync briefly; design tolerates drift correction).

---

## 3. System context

```mermaid
flowchart LR
  subgraph Clients
    C1[Web client A]
    C2[Web client B]
  end
  subgraph Third_party
    YT[YouTube iframe / API]
    PX[Plex Web / API]
  end
  subgraph SyncWatch
    RT[Realtime sync service]
    DB[(Optional: rooms / audit)]
  end
  C1 <-->|WebSocket| RT
  C2 <-->|WebSocket| RT
  RT --- DB
  C1 <--> YT
  C2 <--> YT
  C1 <--> PX
  C2 <--> PX
```

**Data flow:** Control events and authoritative timeline snapshots move **client ↔ sync service**. Video pixels never traverse SyncWatch.

---

## 4. Logical components

### 4.1 Web client (SPA)

| Submodule | Responsibility |
|-----------|----------------|
| **Room UI** | Invite link, participant list, source picker (YouTube vs Plex), permissions (host / guest). |
| **Player adapters** | Common interface: `load`, `play`, `pause`, `seek`, `getCurrentTime`, `getDuration`, `getPlaybackState`, `onStateChange`. Two implementations: **YouTubeAdapter** (IFrame API), **PlexAdapter** (Plex Web or REST where applicable + local player surface). |
| **Sync engine** | Maps server messages to adapter calls; applies **drift correction**; debounces rapid seeks; avoids feedback loops when applying remote updates. |
| **Auth / secrets** | YouTube: no server secret for embed. Plex: **tokens and server URLs stay client-side or in user-controlled storage**; never log raw tokens on the server if avoidable. |

### 4.2 Realtime sync service

| Concern | Approach |
|----------|----------|
| Transport | **WebSocket** (or WebSocket + fallback long-poll only if required). |
| Room model | Ephemeral channel keyed by `roomId`; optional persistence for “reopen room”. |
| Authority | **Single host** (or rotating host): only host commands change canonical timeline; guests can request seek (optional). |
| Canonical state | Small **RoomPlaybackState**: `sourceType`, `sourceRef` (video id / Plex rating key + server id), `epoch` (monotonic generation), `isPlaying`, `anchorWallTime`, `anchorMediaTime` (or `mediaTime` + `serverIssuedAt`). |

**Why anchor time:** Wall clock + media offset allows late joiners to compute position without replaying full seek history.

### 4.3 Optional persistence

- **Rooms metadata**: title, created_at, host_id (opaque), TTL for inactive rooms.
- **No** storage of Plex credentials on the server unless you add explicit “cloud accounts” later.

### 4.4 Static hosting / CDN

- Serve the SPA and versioned assets; WebSocket connects to the sync service origin or a dedicated API subdomain.

---

## 5. Source-specific design

### 5.1 YouTube (IFrame Player API)

| Topic | Design note |
|-------|-------------|
| Identity | `videoId`; optional `startSeconds` on load. |
| Events | `onStateChange`, `onError`; map YT states to internal `playing / paused / buffering / ended`. |
| Sync | Prefer **periodic drift check** (e.g. every 2–5s): compare local `getCurrentTime()` to computed canonical time; if \> threshold, gentle `seekTo` or rate nudge if you ever support HTML5 rate (YT API is limited). |
| Constraints | Unstarted player, autoplay rules, embed restrictions on some videos — surface errors in UI. |

### 5.2 Plex (Web / API)

| Topic | Design note |
|-------|-------------|
| Identity | **Server** + **ratingKey** (or equivalent media identifier Plex exposes to the client you drive). |
| Playback surface | Typically **Plex Web** embedded or controlled session; REST/WebSocket APIs depend on product version — adapter isolates this. |
| Auth | User’s Plex token (OAuth or copied token during MVP); **each viewer must have access** to the same media on their Plex (same server, shared libraries, or duplicate copies with same offsets — clarify product rule: usually **same server + same item**). |
| Sync | Same anchor model; buffering and transcode start delay may be larger — use **larger seek thresholds** and “syncing…” UI. |

**Product decision to document:** Is Plex mode “same Plex server URL + same library item for all,” or “each user’s own library with matched content”? The adapter and room metadata must encode which.

---

## 6. Message protocol (conceptual)

All messages are JSON over WebSocket. Version a `schemaVersion` field.

| Message | Direction | Purpose |
|---------|-----------|---------|
| `join` | C → S | `roomId`, `role`, client capabilities. |
| `stateSnapshot` | S → C | Full `RoomPlaybackState` on join/reconnect. |
| `hostIntent` | C → S | play / pause / seek / changeSource (host only). |
| `stateUpdate` | S → C | Broadcast new canonical state + `epoch`. |
| `timePing` | C ↔ S | Optional: RTT sampling for better join alignment. |
| `error` | S → C | Permission, unknown room, protocol mismatch. |

**Idempotency:** `epoch` or `version` increments on every host-driven change so clients ignore stale updates.

---

## 7. Synchronization strategy

1. **Host intent wins** — Guests never fight the host’s pause/seek.
2. **Soft sync** — Periodic comparison to canonical `mediaTime(now)`; correct only if drift exceeds **adaptive threshold** (YouTube smaller, Plex larger).
3. **Hard seek** — On explicit seek or source change, jump immediately, then hold buffering state until local `playing` or timeout.
4. **Reconnection** — On resume, client sends `join` with `lastSeenEpoch`; server responds with `stateSnapshot`.

---

## 8. Security & privacy

| Area | Guidance |
|------|----------|
| Transport | TLS for HTTPS and WSS everywhere. |
| Room access | Unlisted `roomId` (crypto-random) + optional password; rate-limit `join`. |
| Plex tokens | Treat as passwords; memory-only or secure storage; scope Plex app minimally. |
| Abuse | No open relay; message size limits; idle room eviction. |

---

## 9. Observability

- Structured logs on server: room lifecycle, join/leave counts, **no** PII in query strings.
- Client: optional debug overlay (offset ms, epoch, adapter state) behind flag.

---

## 10. Deployment topology (reference)

```mermaid
flowchart TB
  CDN[Static SPA]
  WS[WebSocket service]
  subgraph Single_region_MVP
    CDN --> Users
    Users --> WS
  end
```

Future: horizontal scale of WS via **sticky sessions** or **room-based sharding** with a pub/sub backbone (Redis, NATS) — only when single-node limits hit.

---

## 11. Key risks & mitigations

| Risk | Mitigation |
|------|------------|
| API latency / buffering desync | Adaptive thresholds; clear “buffering” UX; host-triggered “sync now”. |
| YouTube embed blocked | Error mapping + fallback message. |
| Plex permission mismatch | Pre-flight “can you play this item?” check before going live. |
| Clock skew | Server-issued timestamps in canonical state; clients compute offset. |

---

## 12. Implementation ordering (suggested)

1. Room + WebSocket + `stateSnapshot` / `hostIntent` with a **stub adapter** (fake player).
2. YouTube adapter + drift loop.
3. Plex adapter behind feature flag + documented assumptions.
4. Persistence and polish (password rooms, reconnection).

---

## 13. Open decisions (fill before build)

- [ ] Plex: same shared server vs per-user library matching.
- [ ] Guest seek: allowed, queued, or disabled.
- [ ] Max participants per room (soft cap for broadcast fan-out).
- [ ] Anonymous rooms vs accounts.

This sheet is the baseline for API specs, adapter interfaces, and infra diagrams as the project matures.
