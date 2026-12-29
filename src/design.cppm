// workbench:design — plugins as a designed subject: the subject `plugin`, whose sources are the files of one plugin, or of
// every plugin in a directory (an interface made of them) — manifests, catalogs, code, views, cases — and whose catalog
// (plugin.ops.xdef.ts) edits them while they run and keeps their history.
//
//   sources    every file but what is hidden (where its history is kept): put in by writing the files and reloading the
//              plugins they are of, their state kept (the state is the plugin's own subject's source,
//              `<plugin>.state.json`, apart from these); texts that do not load, or would not be shown, are put back and
//              refused, nothing changed
//   structure  each file a node at its path (`ui/notes.view.xdef.ts` inside `ui`), its kind the file's
//   properties a file's `text`, written by `plugin.edit` — the request an agent sends and an editor's field sends
//   places     a request reaches the files it writes: `bar/ui/bar.view.xdef.ts`, or the folder that holds them all; what
//              puts another state of everything in reaches everything (openas §5.6)
//   history    the kernel's (meng.agent:history): commit, branch, switch, revert, diff, merge, tag
//
// Who edits a plugin through this subject becomes its author (PluginHost::edited): it runs within that agent's level,
// whatever its manifest's `author` says.
export module workbench:design;

import std;
import meng.agent;
import meng.agent.control;
import :files;
import :host;

export namespace workbench {

// A text kept in each commit beside the plugins' files, though it is none of them: how an interface stands, with what it is made
// of. Read as it is now; put back by what goes to another version (a switch, a revert), never by an edit or its undo, nor by a
// merge, which is of what was made.
struct Beside {
    std::string                                                       path;  // among the files' in a commit: no plugin's
    std::function<std::optional<std::string>()>                       read;  // none: not known yet, and it is as it was last kept
    std::function<std::expected<void, std::string>(std::string_view)> put;
};

struct DesignOptions {
    std::filesystem::path history;  // where its history is kept (none: `.<product>/history` in its directory)
    // Whether what shows a plugin can (FilesOptions::shows).
    std::function<std::expected<void, std::string>(const PluginEntry& plugin)> shows = {};
    // Each change put in is a commit of who made it, said by its `why`: a set that is used as it is designed.
    bool commits = false;
    std::optional<Beside> beside = {};
};

class PluginDesign final : public meng::agent::DesignSubject {
public:
    // The plugin `name` that `host` holds (found in a directory). `host` outlives it. A history whose last commit an agent
    // made makes that agent its author.
    PluginDesign(PluginHost& host, std::string name, DesignOptions options = {});
    // Every plugin in a directory, one design: a set of its own (FilesOptions::whole). Who last changed each, by the history,
    // is its author.
    PluginDesign(PluginHost& host, const std::filesystem::path& directory, DesignOptions options);
    ~PluginDesign() override;
    PluginDesign(const PluginDesign&) = delete;
    PluginDesign& operator=(const PluginDesign&) = delete;

    [[nodiscard]] std::string_view name() const noexcept override { return "plugin"; }
    [[nodiscard]] std::string_view interface_name() const noexcept override { return "workbench.plugin.design@1"; }
    [[nodiscard]] meng::agent::Capabilities capabilities() const noexcept override { return {.observation = true, .control = true}; }
    [[nodiscard]] std::span<const meng::agent::control::CatalogEntry> operations() const noexcept override;
    [[nodiscard]] meng::agent::control::Guide guide() const noexcept override;
    [[nodiscard]] std::string_view listing() const noexcept override;
    [[nodiscard]] std::uint64_t state_hash() const override;
    void operate(std::string_view operation, const meng::agent::Request& request, meng::agent::Answer& answer) override;

    [[nodiscard]] meng::agent::Facets facets() const noexcept override;
    [[nodiscard]] meng::agent::Sources* sources() noexcept override;
    [[nodiscard]] std::optional<Place> place_of(const meng::agent::Request& request) const override;
    [[nodiscard]] std::expected<std::vector<meng::agent::DesignNode>, std::string> children(std::string_view address) override;
    [[nodiscard]] std::vector<meng::agent::NodeKind> kinds() const override;
    [[nodiscard]] std::expected<std::vector<meng::agent::DesignProperty>, std::string> properties(std::string_view address) override;

    // What this program ships, as the branch `shipped`: a set not changed here follows it, one that was has it merged in,
    // each change here kept. What was put in ("" nothing). Error: both changed the same lines, `shipped` moved and the set as
    // it was; a merge of that branch by hand says where.
    std::expected<std::string, std::string> follows(const std::filesystem::path& shipped);

    // The plugin it designs ("" of a set), and its history's directory.
    [[nodiscard]] const std::string& plugin() const noexcept;
    [[nodiscard]] const std::filesystem::path& history_directory() const noexcept;

    struct Impl;

private:
    std::unique_ptr<Impl> impl_;
};

}  // namespace workbench
