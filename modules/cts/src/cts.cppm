// workbench.cts — the plugin suite (D-521): a plugin found in its directory, held headless in a host as one program has
// it, and what it must do to be a plugin of that program as conformance cases (mlibs.cts) — passed, failed, or
// unsupported from what the plugin itself says it has not. The same cases for every program whose interface is made of
// plugins; `Room` says which.
//
//     import workbench.cts;
//     workbench::cts::declare({.directory = "plugins/notes"});            // mtest's cases: notes/plugin.manifest, …
//     const auto tally = workbench::cts::check({.directory = "plugins/notes"});  // the same cases, counted here
//     std::println("{}", workbench::cts::report(tally, "plugins/notes"));        // a JSON record a case, then the totals
//
// A domain plugin's design is also run through meng.agent.cts's design suite, the node, property and value it writes
// from the plugin's cases (`cases@1`'s `design`).
export module workbench.cts;

import std;
export import mlibs.cts;
export import workbench;
import meng.agent;
import meng.agent.control;

export namespace workbench::cts {

// The contract the cases check, and its version.
inline constexpr std::string_view contract = "workbench.plugin@1";

// A built-in plugin a checked plugin may require (its manifest's `requires`), as the tool that has it gives it: its
// manifest, and how it is made over a project's directory. The cases hold it beside the plugin that requires it, over
// that plugin's fixtures — a copy of its `fixtures/` directory made for each case, the project its examples are
// asked in (a designer's examples edit its domain's documents).
struct Provided {
    Manifest manifest;
    std::function<std::unique_ptr<Plugin>(const std::filesystem::path& project)> make;
};

// The program the plugin is checked for: the options of its host (its name, the interfaces it gives, how it reads a
// manifest), and what it serves beside its plugins. As it is: a workbench that gives `workbench@1` and nothing besides.
struct Beside {
    virtual ~Beside() = default;
    [[nodiscard]] virtual std::vector<meng::agent::Subject*> subjects() = 0;
};
// What the program gives a view it places (its bar, a place of its desktop): signals and lists by name, and its own
// items for the view's slots.
struct Given {
    std::vector<std::string> signals{bar_given.begin(), bar_given.end()}, models{bar_models.begin(), bar_models.end()}, places{bar_places.begin(), bar_places.end()};
};
struct Room {
    std::function<HostOptions()> options;
    std::function<std::unique_ptr<Beside>(PluginHost& host, std::shared_ptr<meng::agent::control::Levels> levels)> beside;
    // Of a program plugins are written in: a plugin's files as a design, which the design suite is run on. None: not run.
    std::function<std::unique_ptr<meng::agent::DesignSubject>(PluginHost& host, std::string name)> files;
    Given given;  // as it is: what a workbench's window gives its bar
};

struct PluginProbe {
    // The plugin's own directory: its manifest (`<name>.plugin.xdef.ts`) inside it, and the files it names.
    std::filesystem::path directory;
    // What it may require. A requirement none of these meets is not held: the plugin is refused, saying which.
    std::vector<Provided> provided;
    Room room;
};

// What a plugin has, as the cases need it: `code` (a script's or a service's), `service`, `writes`, `face`, `state`, `author`, `cases`, `domain`, `placed`.
[[nodiscard]] std::vector<std::string> capabilities(const PluginProbe& probe);

// Every case against the plugin: mtest's conformance cases `<plugin>/plugin.<case>` (and `<plugin>/design.<case>` for
// a domain). `who.subject` names it (its manifest's name when none is given).
void declare(const PluginProbe& probe, mlibs::cts::Against who = {}, std::source_location at = std::source_location::current());

// The same cases run here and counted (a tool's, not mtest's).
[[nodiscard]] mlibs::cts::Tally check(const PluginProbe& probe);
// A tally as records: one JSON object a line a case ({"case","status","level","failures","missing","evidence"}), then
// {"plugin","directory","passed","failed","unsupported"}.
[[nodiscard]] std::string report(const mlibs::cts::Tally& tally, const std::filesystem::path& directory);

// Whether a report says that nothing failed. A call past its budget of time counts where a time means something, a release
// build on a machine nothing else uses (OMUI_BENCH=1), and not in a test's build beside other work.
[[nodiscard]] bool passed(std::string_view report);

// The ids of the cases a plugin may be run through, in the suite's order (the design suite's not among them).
[[nodiscard]] std::vector<std::string> case_ids();

}  // namespace workbench::cts
