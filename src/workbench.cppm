// workbench — the base of an interface people and agents share, made of plugins: which there are, what each may do, how
// each runs, and what becomes of it. It draws nothing; the views of plugins and the picture of what is done are
// workbench.view's. Meng Studio is such an interface, and so is a desktop's. Its parts, each a partition:
//
//   :apps      a plugin is an application (omui.app, `app@1`): its manifest, its code, what it keeps
//   :service   a plugin that is a program of its own: started, spoken to on its standard streams, bounded, started again
//   :host      the plugin host: found, enabled, activated by events, built in, scripted or a program of their own
//   :files     the files of the plugins in a directory as sources
//   :design    plugins as a designed subject, edited while they run and kept in a history (`plugin.*`, :plugin_catalog)
//   :scaffold  a plugin's first files, and its cases, `cases@1`
export module workbench;

export import :apps;
export import :service;
export import :host;
export import :files;
export import :design;
export import :plugin_catalog;
export import :scaffold;
