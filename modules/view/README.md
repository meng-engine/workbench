# workbench.view

What people and agents do in an interface, seen as they do it: the pointer goes from act to act, and each thing answers at its place.

![each kind of act at eight moments](media/participant-acts.webp)

```cpp
import workbench.view;

workbench::show_acts();                      // this program's windows, before the first is opened
workbench::ActsTables tables;
tables.into(&runtime, project);
tables.lay(plugins, {.shown = "full"});      // again as a plugin or a setting changes
```

| Module part | What it holds |
|---|---|
| `:motion` | What omui's presence layer is given (`omui::PresenceMotion`): the pointers, their lines, the pieces of each act's motion, the words of what changed |
| `:acts_shown` | What is seen of one participant's acts at a moment: a function of the acts told, the theme's table and the time |
| `:tables` | The motions as data (`acts@1`): a plugin's, a project's and a person's, laid over the theme's in that order |

- **Nothing waits for it.** What was done is done; the more acts wait, the faster they are shown, each within a second.
- **It touches nothing.** With every motion or with none, the tree, the answers and every pixel under the layer are the same at every frame ([acts_layer_test](tests/view/acts_layer_test.cpp)).
- **Without it** a program still marks where everyone is: that is omui's.
- **Agent surface**: it shows what agents do and answers nothing; the layer is omui's `omui.presence`, its state in the semantic tree.
