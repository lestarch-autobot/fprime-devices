Bound: 3 rounds (source: campaign prompt, default). SSDD review iteration 2 (ldc-project devel @ 52d6573). Reviewer run inline in the campaign session: the campaign prompt forbids child sessions, so the reviewer is not distinct from the author. Local only.

# Design review, iteration 2, round 1 (inline)

Scope: SDD design text; no FPP model exists. Changed: reference-camera wording, external references, register table source. Also checked against the CameraManager SDD (`campaign/CamMgr` @ 6c9a15b), now available.

## Findings

| Key | Tag | Reviewer | Finding | Closure |
|---|---|---|---|---|
| DS-I2-1 | could fix | architecture-review | Table 1 named 109 features; the register table now holds every exposed feature | count removed; the table is the source |
| DS-I2-2 | could fix | architecture-review | CameraManager checks model name, versions, manifest SHA-1 and maximum lengths; Table 4 holds all of them; the serial is not checked | none needed |
| DS-I2-3 | could fix | architecture-review | CameraManager's `SocketTransport` uses the record format of this SDD (DATA, RESET, HELLO; 1 MiB stream record) | none needed; P1 closed |

Totals: must fix: 0 could fix: 3 open disagreements: 0

Loop closed in round 1.
