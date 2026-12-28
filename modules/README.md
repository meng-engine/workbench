# workbench's modules

Each is a package of its own for what it takes that the core (`workbench`, without a toolkit) does not.

| Package | |
|---|---|
| [view](view) | `workbench.view`: what each participant does, seen as they do it; plugins' views at a program's places, by omui.app.view |
| [cts](cts) | `workbench.cts`: what a plugin must do to be one of a program's, as cases; it reads views with omui's view documents |
