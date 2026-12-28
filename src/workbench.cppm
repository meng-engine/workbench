// workbench — the base of an interface people and agents share, made of plugins: which there are, what each may do, how
// each runs, and what becomes of it. It draws nothing; the views of plugins and the picture of what is done are
// workbench.view's. Meng Studio is such an interface, and so is a desktop's. Its parts, each a partition:
//
//   :plugin    a plugin's manifest, `plugin@1`: role, tier, contributions, activation, requirements, effects
//   :declared  the kinds' define module (`workbench/define`) and declarations evaluated to snapshots
//   :reading   what the readers of snapshots share
//   :script    a script plugin's context: the language alone, and `request` through the plugin's session
//   :service   a plugin that is a program of its own: started, spoken to on its standard streams, bounded, started again
//   :host      the plugin host: found, enabled, activated by events, built in, scripted or a program of their own
//   :scaffold  a plugin's first files, and its cases, `cases@1`
export module workbench;

export import :plugin;
export import :declared;
export import :reading;
export import :script;
export import :service;
export import :host;
export import :scaffold;
