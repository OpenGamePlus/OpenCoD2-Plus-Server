# Architecture decision records

One file per decision, `NNNN-title.md`, MADR-lite. An accepted ADR is not
edited: a later ADR supersedes it, and only its Status line changes
(`Superseded by NNNN`). ADRs 0001–0005 record decisions taken before this
folder existed, with the date the decision was made.

| ADR | Decision | Status |
|---|---|---|
| [0001](0001-game-version-at-build-time.md) | Game version chosen at build time | Accepted |
| [0002](0002-vendored-libraries.md) | Libraries vendored and compiled into the binary | Accepted |
| [0003](0003-zk-libcod-names.md) | zk_libcod port keeps its names; what is left out | Accepted |
| [0004](0004-upstream-and-references.md) | Pull from upstream, never copy incompatible code | Accepted |
| [0005](0005-readme-and-changes.md) | READMEs summarize, `docs/CHANGES.md` details | Superseded by 0007 |
| [0006](0006-ai-documentation-layer.md) | Documentation as a continuity system | Accepted |
| [0007](0007-readme-front-page.md) | README front page | Accepted |
| [0008](0008-unsafe-builtins-behind-a-dvar.md) | Unsafe libcod builtins behind a startup dvar | Accepted |
| [0009](0009-linux-64-bit-build.md) | Linux 64-bit build next to the 32-bit one | Superseded by 0010 |
| [0010](0010-64-bit-default-on-linux.md) | 64-bit is the default Linux build | Accepted; its x87 math superseded by 0017 |
| [0011](0011-plus-protocol.md) | A negotiated Plus protocol on the plus branch | Superseded by 0012 |
| [0012](0012-plus-leaves-1-3-out.md) | Plus leaves 1.3 clients out and raises the tick rate | Accepted; its branch superseded by 0015 |
| [0013](0013-arm64-linux-build.md) | Experimental arm64 Linux build | Accepted; its rounding notes superseded by 0017 |
| [0014](0014-name-1-3-plus.md) | The player-facing name is "1.3 Plus" | Accepted |
| [0015](0015-plus-as-a-build-variant.md) | CoD2 1.3 Plus is a build variant, not a branch | Accepted |
| [0016](0016-name-opencod2-plus-server.md) | The project is named OpenCoD2-Plus Server | Accepted |
| [0017](0017-sse2-math.md) | Float math on SSE2, not x87 | Accepted |
| [0018](0018-signed-challenges.md) | Signed challenges, and a stateless mode for floods | Accepted |
| [0019](0019-plus-id.md) | A player identity proven by a signature, not by hardware | Accepted |
| [0020](0020-64-bit-default-on-windows.md) | 64-bit is the default Windows build | Accepted |

## Template

```markdown
# NNNN. Title

- Status: Proposed | Accepted | Superseded by NNNN
- Date: YYYY-MM-DD

## Context

What forces the decision, in a few lines.

## Decision

What was decided.

## Consequences

What it makes easier, what it costs, what it rules out.
```
