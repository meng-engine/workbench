// workbench:files — the files of the plugins in a directory as sources: a project's own plugins among the project's
// (one of its domains, the subject `plugin`), or an interface's whole set (`PluginDesign`).
//
//   sources    every text of the plugins found inside the directory, at its path in it (`notes/notes.app.xdef.ts`), but
//              those another domain has (`held`). Put in by writing the files and reloading the plugins they are of; what
//              does not load, or is not shown (`shows`), is put back and refused. A plugin that runs gets no effect it did
//              not have: that is a person's to agree to
//   structure  the files in their folders
export module workbench:files;

import std;
import openas;
import meng.agent;
import :host;

export namespace workbench {

struct FilesOptions {
    std::filesystem::path    directory;  // the plugins inside it
    std::function<bool(std::string_view path)> held = {};    // whether a file, by its path in its plugin, is another domain's
    bool bytes = false;                  // a file that is no text (a picture) is a source too
    // The directory is a set of its own: a plugin the texts bring runs at once, one they leave out whole is taken away. (Else
    // a person enables the one, and removes the other.)
    bool whole = false;
    // Whether what shows a plugin can: why a view of it would not be, as it lies there now. None: whatever loads.
    std::function<std::expected<void, std::string>(const PluginEntry& plugin)> shows = {};
};


class PluginFiles final : public meng::agent::Carded<meng::agent::DesignSubject> {
public:
    // `host` outlives it.
    PluginFiles(PluginHost& host, FilesOptions options);
    ~PluginFiles() override;
    PluginFiles(const PluginFiles&) = delete;
    PluginFiles& operator=(const PluginFiles&) = delete;

    // Whose the changes put in from now on are: who edits a plugin is its author (`PluginHost::edited`). `elsewhere`: they
    // come from another machine — a participant who joined, the authority this project follows (then nobody here is named).
    // A plugin that runs here and is changed so stops, and waits for the person here to enable it: agreeing to it was
    // agreeing to it as they, or who works beside them, made it.
    void by(const std::optional<openas::Actor>& actor, bool elsewhere = false);

    [[nodiscard]] std::uint64_t state_hash() const override;
    void operate(std::string_view operation, const meng::agent::Request& request, meng::agent::Answer& answer) override;
    [[nodiscard]] meng::agent::Facets facets() const noexcept override;
    [[nodiscard]] meng::agent::Sources* sources() noexcept override;
    [[nodiscard]] std::expected<std::vector<meng::agent::DesignNode>, std::string> children(std::string_view address) override;
    [[nodiscard]] std::vector<meng::agent::NodeKind> kinds() const override;
    [[nodiscard]] std::expected<std::vector<meng::agent::DesignProperty>, std::string> properties(std::string_view address) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace workbench

// What is one for both ways to edit a plugin's files.
namespace workbench::plugin_files {

using Texts = std::map<std::string, std::string>;

// What kind of source a file is, by its name: "manifest", "catalog", "cases", "view", "code", "file"; and all of them.
[[nodiscard]] std::string kind_of(std::string_view path);
[[nodiscard]] std::vector<meng::agent::NodeKind> kinds(std::string_view written_by, std::string_view remove);
// A path a plugin's file may have: inside its directory, none of its parts climbing out, hidden, built or fetched — whatever
// `read` would not show.
[[nodiscard]] bool inside(std::string_view path);
// Every file under `root` but what is hidden, built (`target`) or fetched (`node_modules`), by its path inside it.
[[nodiscard]] Texts read(const std::filesystem::path& root);
// The files under `root` written as `wanted` says, of those there are `now` (one it lacks taken out): the paths changed. Error:
// the first that could not be, with those before it done.
std::expected<std::vector<std::string>, std::string> write(const std::filesystem::path& root, const Texts& wanted, const Texts& now);

// Who changes a plugin's files, and what shows it (FilesOptions::shows).
struct Putting {
    std::optional<openas::Actor> by;                 // its author from now on; none: nobody who is named
    bool                         elsewhere = false;  // they come from another machine (PluginFiles::by)
    std::function<std::expected<void, std::string>(const PluginEntry& plugin)> shows = {};
};
// A plugin as it was before it was changed.
struct Was {
    std::string                  name;
    std::filesystem::path        directory;
    Texts                        files, changed;     // before; and what was put in their place
    std::optional<openas::Actor> editor;
};
struct Put {
    std::vector<std::string> written;
    Was                      was;
};
// One plugin's files, of which there are `before`, written as `wanted` says, and the plugin reloaded as its editor's. Error, and
// everything is as it was: it cannot be written, does not load so, would not be shown, has another name, or runs and would be
// more than a person here let run — with an effect it had not, or as a program of its own.
std::expected<Put, std::string> put(PluginHost& host, const PluginEntry& plugin, const Texts& wanted, Texts before, const Putting& how);
void put_back(PluginHost& host, const Was& was);
// What is directly inside `address` of files by their paths, folders after files. None: nothing is there.
[[nodiscard]] std::optional<std::vector<meng::agent::DesignNode>> children(const Texts& texts, std::string_view address);
// A file's `text`, written by `write`; what is no text by its size (`bytes`). None: it is a folder (no properties), or nothing is there.
[[nodiscard]] std::optional<std::vector<meng::agent::DesignProperty>> properties(const Texts& texts, std::string_view address, std::string write);

}  // namespace workbench::plugin_files
