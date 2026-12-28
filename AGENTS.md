# AGENTS.md — workbench

The rules of the whole system (layers, single owners, agent-native design, determinism, code style, tests, records) are the system's `AGENTS.md`, published in [meng-engine/.github](https://github.com/meng-engine/.github); they hold here in full. This file adds what holds in this repository only.

## What this repository is

- What an interface made of plugins needs, whichever interface it is: the package `workbench` at the root (`src/`) draws nothing and imports no toolkit.
- What belongs here: what is meaningless without plugins or without an agent that acts. Who acts, what was done and who may do it are magent's; what a mark looks like at rest is omui's; motion in general is hanim's; what is made with it is Meng Studio's.

## Rules of this repository

- **A plugin's place is declared, not found.** What a program offers a plugin is in the interface its manifest names; a plugin that names one the program has not is refused with the way out.
- **No plugin calls another.** They work together through operations and what they observe.
- **Nothing here names a program that uses it.** What differs by program is a value it gives (`HostOptions::product`, `HostOptions::read`).

## Checks

Run through the governor (90% of the machine at most): `workbench-devtools govern -- mcpp …`.

| What | Command |
|---|---|
| Lint (last line `lint: 0 problem(s)`) | `mcpp run workbench-devtools -p tools/devtools -- lint` |
| The package | `workbench-devtools govern -- mcpp test --workspace --profile ci` |
| CI | `workbench-devtools ci plan` (lanes in `.github/ci.lanes.xdef.json`) |
