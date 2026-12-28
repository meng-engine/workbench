# workbench

The base of an interface people and agents share, made of plugins: which there are, what each may do, how each runs, and what becomes of it.

## Signature features

| Feature | Label | Evidence |
|---|---|---|
| **One manifest for a person and an agent**: a plugin's operations are its catalog, its views show the same | preview | [plugin_test](tests/plugin_test.cpp) |
| **A plugin does no more than it says, nor than its author may**: each operation decided within its manifest's effects and its author's level | preview | [host_test](tests/host_test.cpp), [scaffold_test](tests/scaffold_test.cpp) |
| **Three ways to run**: built in, a script in a context of its own, a program of its own that is bounded and started again | preview | [service_test](tests/service_test.cpp) |
| **Changed while it runs**: reloaded with its state kept, or refused with nothing changed | preview | [scaffold_test](tests/scaffold_test.cpp) |

## Start

```cpp
import workbench;

workbench::PluginHost plugins({.product = "notes"});
plugins.discover("plugins");
plugins.enable("contrast");
for (auto* subject : plugins.subjects()) { /* served to agents and views alike */ }
```

```ts
import { definePlugin } from "workbench/define";
export default definePlugin({ name: "contrast", version: "0.1.0", role: "service", entry: "main.ts", catalogs: ["contrast.ops.xdef.ts"], effects: ["read"] });
```

## Layout

| Directory | What it holds |
|---|---|
| [src](src) | `workbench`: manifests, the host, scripts, programs, the first files of a plugin and its cases. It draws nothing |
| [modules/view](modules/view) | `workbench.view`: what each participant does, seen as they do it |
| [modules/cts](modules/cts) | `workbench.cts`: what a plugin must do, as cases, for any program made of plugins |
| [docs](docs/README.md) | the design and the topics |
| [tools](tools) | `workbench-devtools`, this repository's checks |

## Status

Preview. Open tasks: [STATUS.md](STATUS.md). Limitations: [docs/status.md](docs/status.md).

## In the system

The core is above [magent](https://github.com/meng-engine/magent) and [mlibs](https://github.com/meng-engine/mlibs) alone, the view above [omui](https://github.com/meng-engine/omui) too; Meng Studio and a desktop use them. omui and magent know neither. Apache-2.0.
