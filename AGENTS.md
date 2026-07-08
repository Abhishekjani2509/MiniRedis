# MiniRedis engineering workflow

Read the architecture, protocol, low-level design and design-decisions documents in docs/ before implementation.
When available locally, also read instructions.md and MiniRedis_Complete_Technical_Design.pdf in full. These private briefs are deliberately ignored and are not required to build a clone.
Use the existing workspace. Keep storage independent of Redis; Redis is a test reference only.
Build and test in Linux using the development Docker target. Keep changes in coherent milestone order.
Record design decisions and executed checks in STATUS.md. Never invent test or benchmark results.
Keep Git changes scoped to this repository. Preserve the existing remote visibility.
