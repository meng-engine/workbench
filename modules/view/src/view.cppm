// workbench.view — a workbench drawn with omui (D-521, D-522): what each participant does is seen as it is done, by the
// theme's motions and the tables of plugins, a project and a person laid over them. omui marks where everyone is, standing
// still; this adds the way there and the answer of the thing. Nothing done waits for it, and what lies under it is the
// same to the pixel.
//
//     workbench::show_acts();                       // this program's windows, before the first is opened
//     workbench::ActsTables tables;
//     tables.into(&runtime, project);
//     tables.lay(plugins, {.shown = "full"});       // as a plugin or a setting changes
export module workbench.view;

export import omui.app.view;  // what stands at a program's places: `omui::app::Places`
export import omui.ui.base;
export import workbench;
export import :acts_shown;
export import :motion;
export import :tables;
