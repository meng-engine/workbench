# workbench

The base of an interface people and agents share, made of plugins: which there are, what each may do, how each runs, and what becomes of it.

## Signature features

| Feature | Label | Evidence |
|---|---|---|
| **A plugin is an application**: what it says of itself, its files and its state are omui's (`app@1`), so the same one stands in a window of its own | preview | [host_test](tests/host_test.cpp), [omui.app](https://github.com/meng-engine/omui/tree/main/modules/app) |
| **A plugin does no more than it says, nor than its author may**: each operation decided within its manifest's effects and its author's level | preview | [host_test](tests/host_test.cpp), [scaffold_test](tests/scaffold_test.cpp) |
| **Three ways to run**: built in, a script in a context of its own, a program of its own that is bounded and started again | preview | [service_test](tests/service_test.cpp) |
| **Changed while it runs**: a whole set of plugins edited by an agent, each change kept with who made it and a way back; one that would not be shown changes nothing | preview | [design_test](tests/design_test.cpp) |

## Start

```cpp
import workbench;

workbench::PluginHost plugins({.product = "notes"});
plugins.discover("plugins");
plugins.enable("contrast");
for (auto* subject : plugins.subjects()) { /* served to agents and views alike */ }
```

```ts
import { defineApp } from "omui/define";
export default defineApp({ name: "contrast", version: "0.1.0", entry: "main.ts", catalogs: ["contrast.ops.xdef.ts"], effects: ["read"] });
```

## Layout

| Directory | What it holds |
|---|---|
| [src](src) | `workbench`: the host, programs, the design of plugins as they run, the first files of a plugin and its cases. It draws nothing |
| [modules/view](modules/view) | `workbench.view`: plugins' views at a program's places; what each participant does, seen as they do it |
| [modules/cts](modules/cts) | `workbench.cts`: what a plugin must do, as cases, for any program made of plugins |
| [docs](docs/README.md) | the design and the topics |
| [tools](tools) | `workbench-devtools`, this repository's checks |

## Status

Preview. Open tasks: [STATUS.md](STATUS.md). Limitations: [docs/status.md](docs/status.md).

## In the system

The core is above `omui.app` of [omui](https://github.com/meng-engine/omui), [magent](https://github.com/meng-engine/magent) and [mlibs](https://github.com/meng-engine/mlibs) and holds no toolkit, the view above omui; Meng Studio and a desktop use them. omui knows one application, workbench the many. Apache-2.0.
