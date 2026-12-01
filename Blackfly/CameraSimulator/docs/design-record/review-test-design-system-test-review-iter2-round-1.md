Bound: 3 rounds (source: campaign prompt, default). SSDD review iteration 2 (ldc-project devel @ 52d6573). Reviewer run inline in the campaign session: the campaign prompt forbids child sessions, so the reviewer is not distinct from the author. Local only.

# Test-design review, iteration 2, round 1 (inline, Mode A)

Changed: `## Tests` now holds this module's own integration tests WireComparison and ImageContent (former system tests of the hardware comparison), with procedure and pass rule.

## Findings

| Key | Tag | Finding | Closure |
|---|---|---|---|
| TD-I2-1 | must fix | ImageContent compared the stamp with the product's image index and capture time; those are CameraManager's count and arrival time, not what the stamp shows | pass rule compares with the product's `blockId` and `cameraTimestamp` fields |
| TD-I2-2 | must fix | WireComparison passes with a simulator that sends no frame | pass rule needs a `FRAME` log line and none after the stop acknowledgement |
| TD-I2-3 | could fix | the tests need a deployment with CameraManager instances; none is named | P15 |
| TD-I2-4 | could fix | restart after a kill has no integration test now | unit test ProcessStaleSocket covers it |

Totals: must fix: 2 could fix: 2 open disagreements: 0
