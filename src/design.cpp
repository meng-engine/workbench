// workbench:design (design.cppm): plugins' files as a design's sources, edited and kept in a history.
module workbench;

import std;
import openas;
import meng.agent;
import meng.agent.control;
import mlibs.hash;
import mlibs.json;
import mlibs.log;
import mcpplibs.os;

namespace workbench {

namespace {

using meng::agent::json_text;

// The operations of the history, by the catalog's names.
constexpr std::array<std::pair<std::string_view, std::string_view>, 9> history_operations{{{"plugin.history", "history"},
                                                                                           {"plugin.history.commit", "commit"},
                                                                                           {"plugin.history.branch", "branch"},
                                                                                           {"plugin.history.switch", "switch"},
                                                                                           {"plugin.history.revert", "revert"},
                                                                                           {"plugin.history.diff", "diff"},
                                                                                           {"plugin.history.merge", "merge"},
                                                                                           {"plugin.history.tag", "tag"},
                                                                                           {"plugin.history.offer", "offer"}}};

}  // namespace

struct PluginDesign::Impl {
    // One plugin's files as a design's sources: read from its directory, put in by writing them and reloading it.
    struct One final : meng::agent::Sources {
        Impl* impl = nullptr;
        std::map<std::string, std::string> texts() override { return impl->read(); }
        std::expected<std::string, std::string> apply(const std::map<std::string, std::string>& texts, Reason) override { return impl->put(texts); }
        std::string state() override { return std::format("{:016x}", impl->code()); }
    };

    // A version: the files, and what is kept beside them.
    struct Version final : meng::agent::Sources {
        Impl* impl = nullptr;
        std::map<std::string, std::string> texts() override {
            auto out = impl->files().texts();
            if (const auto& beside = impl->options.beside) {
                auto now = beside->read();
                if (!now)
                    if (const auto last = impl->history->texts_of("HEAD"); last && last->contains(beside->path)) now = last->at(beside->path);
                if (now) out.insert_or_assign(beside->path, std::move(*now));
            }
            return out;
        }
        std::expected<std::string, std::string> apply(const std::map<std::string, std::string>& texts, Reason reason) override {
            const auto& beside = impl->options.beside;
            if (!beside) return impl->files().apply(texts, reason);
            auto files = texts;
            const auto kept = files.extract(beside->path);
            auto done = impl->files().apply(files, reason);
            if (done && kept && reason != Reason::edit)
                if (const auto put = beside->put(kept.mapped()); !put) mlibs::log::log(mlibs::log::Level::warning, "workbench.plugin", put.error(), std::source_location::current());
            return done;
        }
        std::string state() override { return impl->files().state(); }
    };

    PluginHost* host = nullptr;
    std::string name;  // the one it is of; "": every one in `directory_of_all`
    std::filesystem::path directory_of_all;
    DesignOptions options;
    One one;
    Version version;
    std::unique_ptr<PluginFiles> all;
    std::unique_ptr<meng::agent::History> history;
    std::unique_ptr<meng::agent::HistoryOperations> operations;
    bool elsewhere = false;  // who asks now joined from another machine

    [[nodiscard]] meng::agent::Sources& files() { return all ? *all->sources() : one; }
    [[nodiscard]] std::filesystem::path directory() const {
        if (all) return directory_of_all;
        const PluginEntry* entry = host->find(name);
        return entry ? entry->directory : std::filesystem::path();
    }
    [[nodiscard]] std::uint64_t code() const {
        if (all) return all->state_hash();
        const PluginEntry* entry = host->find(name);
        return entry ? entry->code : 0;
    }
    // The plugins it is of, each with its folder in the paths ("" where it is the one).
    [[nodiscard]] std::vector<std::pair<std::string, const PluginEntry*>> plugins() const {
        std::vector<std::pair<std::string, const PluginEntry*>> out;
        if (!all) {
            if (const PluginEntry* entry = host->find(name)) out.emplace_back("", entry);
            return out;
        }
        for (const PluginEntry* each : host->plugins()) {
            if (each->builtin || each->directory.empty()) continue;
            std::string within = mcpplibs::os::fs::generic_utf8(each->directory.lexically_normal().lexically_relative(directory_of_all));
            if (plugin_files::inside(within)) out.emplace_back(std::move(within), each);
        }
        std::ranges::sort(out);
        return out;
    }
    // The plugin a path is of.
    [[nodiscard]] const PluginEntry* of(std::string_view path) const {
        for (const auto& [within, plugin] : plugins())
            if (within.empty() || (path.starts_with(within) && (path.size() == within.size() || path[within.size()] == '/'))) return plugin;
        return nullptr;
    }
    std::map<std::string, std::string> read() const { return plugin_files::read(directory()); }
    // The files written as `texts` says (one it lacks taken out), then the plugin reloaded; when it does not load,
    // the files put back as they were and the plugin reloaded so, and why.
    std::expected<std::string, std::string> put(const std::map<std::string, std::string>& texts) {
        for (const auto& [path, text] : texts)
            if (!plugin_files::inside(path)) return std::unexpected(std::format("`{}` is no path inside the plugin's directory: a file's path, its parts not hidden", path));
        const std::map<std::string, std::string> before = read();
        // A script this user agreed to run is agreed to as edited here: its author's edits in this workbench keep the
        // agreement (D-455); a service's program is agreed to again.
        const PluginEntry* const entry = host->find(name);
        // … but not as somebody who joined from elsewhere edits it: it stops, and the person here enables it again.
        const bool keeps = !elsewhere && entry && entry->manifest.tier == Tier::script && host->agreed(name);
        if (elsewhere && entry && entry->state != PluginState::found)
            if (auto stopped = host->disable(name); !stopped) return std::unexpected(stopped.error());
        const std::vector<std::string> changed = plugin_files::write(directory(), texts, before);
        if (changed.empty()) return std::string(R"({"changed":[]})");
        auto loaded = host->reload(name);
        if (const PluginEntry* const now = host->find(name); loaded && options.shows && now && now->state != PluginState::found) loaded = options.shows(*now);
        if (!loaded) {
            (void)plugin_files::write(directory(), before, read());
            (void)host->reload(name);
            return std::unexpected(std::format("`{}` does not load so: {} (its files are as they were)", name, loaded.error()));
        }
        if (keeps)
            if (const auto kept = host->agree(name); !kept) mlibs::log::log(mlibs::log::Level::warning, "workbench.plugin", kept.error(), std::source_location::current());
        std::string said;
        for (const std::string& path : changed) said += std::format("{}{}", said.empty() ? "" : ",", json_text(path));
        return std::format(R"({{"changed":[{}],"reloaded":{}}})", said, json_text(name));
    }
    // Whose what is put in from now on is, and afterwards.
    void by(const meng::agent::Request& request) {
        elsewhere = request.joined;
        if (all) all->by(request.actor, request.joined);
    }
    void begins() {
        history = std::make_unique<meng::agent::History>(options.history);
        operations = std::make_unique<meng::agent::HistoryOperations>(
            *history, version, meng::agent::HistoryNames{.list = "plugin.history", .commit = "plugin.history.commit", .edit = "plugin.edit", .merge = "plugin.history.merge", .switch_to = "plugin.history.switch"});
    }
    // Kept as a commit of who made it.
    std::expected<void, std::string> commits(std::string message, const openas::Actor& actor) {
        if (!options.commits) return {};
        const auto kept = history->commit(version.texts(), std::move(message), openas::format(actor), files().state());
        if (!kept) return std::unexpected(kept.error());
        return {};
    }
    // What stands now is a version too, where something is kept beside the files: so going elsewhere loses nothing.
    std::expected<void, std::string> stands() {
        const auto now = version.texts();
        const auto last = history->texts_of("HEAD");
        if (last && *last == now) return {};
        const auto kept = history->commit(now, "as it stood", openas::format(openas::Actor{openas::Kind::program, std::string(host->product()), {}}), files().state());
        if (!kept) return std::unexpected(kept.error());
        return {};
    }
    // By the history, who last changed each plugin, where that was an agent: its author still (not what its manifest's file
    // says). What a program did there, following what is shipped, is nobody's writing.
    void authors() {
        std::set<std::string> known;
        const auto log = history->log(history->head_branch(), all ? 200 : 1);
        for (std::size_t index = 0; index < log.size(); ++index) {
            const auto actor = openas::parse(log[index].actor);
            if (actor && actor->kind == openas::Kind::program) continue;
            for (const auto& [within, plugin] : plugins()) {
                if (known.contains(plugin->manifest.name)) continue;
                const auto changed = [&] {
                    if (within.empty() || index + 1 == log.size()) return true;
                    const std::string prefix = within + "/";
                    const auto of_it = [&](const meng::agent::Commit& commit) {
                        std::vector<std::pair<std::string, std::string>> out;
                        for (auto file = commit.files.lower_bound(prefix); file != commit.files.end() && file->first.starts_with(prefix); ++file) out.push_back(*file);
                        return out;
                    };
                    return of_it(log[index]) != of_it(log[index + 1]);
                }();
                if (!changed) continue;
                known.insert(plugin->manifest.name);
                if (actor && actor->kind != openas::Kind::person) host->edited(plugin->manifest.name, *actor);
            }
        }
    }
};

PluginDesign::PluginDesign(PluginHost& host, std::string name, DesignOptions options) : impl_(std::make_unique<Impl>()) {
    impl_->host = &host;
    impl_->name = std::move(name);
    impl_->options = std::move(options);
    impl_->one.impl = impl_->version.impl = impl_.get();
    if (impl_->options.history.empty()) impl_->options.history = impl_->directory() / std::format(".{}", host.product()) / "history";
    impl_->begins();
    impl_->authors();
}

PluginDesign::PluginDesign(PluginHost& host, const std::filesystem::path& directory, DesignOptions options) : impl_(std::make_unique<Impl>()) {
    impl_->host = &host;
    impl_->version.impl = impl_.get();
    impl_->directory_of_all = directory.lexically_normal();
    impl_->options = std::move(options);
    if (impl_->options.history.empty()) impl_->options.history = impl_->directory_of_all / std::format(".{}", host.product()) / "history";
    impl_->all = std::make_unique<PluginFiles>(host, FilesOptions{.directory = impl_->directory_of_all, .held = {}, .bytes = true, .whole = true, .shows = impl_->options.shows});
    impl_->begins();
    impl_->authors();
}

std::expected<std::string, std::string> PluginDesign::follows(const std::filesystem::path& shipped) {
    constexpr std::string_view branch = "shipped";
    Impl& impl = *impl_;
    const auto comes = plugin_files::read(shipped);
    const openas::Actor program{openas::Kind::program, std::string(impl.host->product()), {}};
    const std::string   by = openas::format(program);
    if (impl.history->branches().empty()) {
        // The first time: the set begins as it is shipped.
        if (impl.all) impl.all->by(std::nullopt);
        if (auto put = impl.files().apply(comes, meng::agent::Sources::Reason::switch_to); !put) return put;
        if (const auto kept = impl.history->commit(comes, "as shipped", by, impl.files().state()); !kept) return std::unexpected(kept.error());
        if (const auto made = impl.history->branch(branch); !made) return std::unexpected(made.error());
        return std::string("as shipped");
    }
    const auto were = impl.history->texts_of(branch);
    if (were && *were == comes) return std::string();
    if (const auto kept = impl.history->commit_on(branch, comes, "as shipped", by, ""); !kept) return std::unexpected(kept.error());
    if (impl.all) impl.all->by(std::nullopt);
    const auto asks = mlibs::json::Document::parse(std::format(R"({{"from":"{}"}})", branch), "follows");
    if (!asks) return std::unexpected(asks.error().text());
    auto merged = impl.operations->run("merge", asks->root(), by);
    impl.authors();
    return merged;
}

PluginDesign::~PluginDesign() = default;

const std::string& PluginDesign::plugin() const noexcept { return impl_->name; }
const std::filesystem::path& PluginDesign::history_directory() const noexcept { return impl_->options.history; }

std::span<const meng::agent::control::CatalogEntry> PluginDesign::operations() const noexcept { return plugin_catalog::catalog; }
meng::agent::control::Guide PluginDesign::guide() const noexcept {
    // Of one plugin none is added.
    static const auto of_one = plugin_catalog::guide.tasks | std::views::filter([](const auto& task) { return task.name != "add-a-plugin"; }) | std::ranges::to<std::vector>();
    auto guide = plugin_catalog::guide;
    if (!impl_->all) guide.tasks = of_one;
    return guide;
}
std::string_view PluginDesign::listing() const noexcept { return plugin_catalog::listing; }
std::uint64_t PluginDesign::state_hash() const { return impl_->code(); }

meng::agent::Facets PluginDesign::facets() const noexcept {
    return {.sources = true, .operations = true, .structure = true, .properties = true, .preview = false, .time = false};
}
meng::agent::Sources* PluginDesign::sources() noexcept { return &impl_->files(); }

std::optional<meng::agent::Design::Place> PluginDesign::place_of(const meng::agent::Request& request) const {
    if (request.op == "plugin.enable" || request.op == "plugin.disable") {
        const std::string name = request["name"].text().value_or("");
        for (const auto& [within, plugin] : impl_->plugins())
            if (plugin->manifest.name == name) return Place{.address = within, .property = {}};
        return Place{};
    }
    if (request.op != "plugin.edit") return Place{};
    if (!request["files"].is_object()) return Place{.address = request["path"].text().value_or(""), .property = "text"};
    // Several files: the folder that holds them all.
    std::optional<std::string> common;
    for (const auto& [path, value] : request["files"].members()) {
        if (!common) {
            common = path;
            continue;
        }
        std::size_t same = 0;
        for (std::size_t at = 0; at <= common->size() && at <= path.size(); ++at) {
            const bool ends_here = at == common->size(), ends_there = at == path.size();
            if ((ends_here || (*common)[at] == '/') && (ends_there || path[at] == '/')) same = at;
            if (ends_here || ends_there || (*common)[at] != path[at]) break;
        }
        common->resize(same);
    }
    return Place{.address = common.value_or(""), .property = "text"};
}

std::expected<std::vector<meng::agent::DesignNode>, std::string> PluginDesign::children(std::string_view address) {
    if (auto found = plugin_files::children(impl_->files().texts(), address)) return std::move(*found);
    return std::unexpected(std::format("`{}` is no file or folder here: ask plugin.sources", address));
}

std::vector<meng::agent::NodeKind> PluginDesign::kinds() const { return plugin_files::kinds("plugin.edit", R"({"op":"plugin.edit","path":{"$address":{}},"text":null})"); }

std::expected<std::vector<meng::agent::DesignProperty>, std::string> PluginDesign::properties(std::string_view address) {
    auto found = plugin_files::properties(impl_->files().texts(), address, std::format(R"({{"op":"plugin.edit","path":{},"text":{{"$value":{{}}}}}})", json_text(address)));
    if (found) return std::move(*found);
    return std::unexpected(std::format("`{}` is no file here: ask plugin.sources", address));
}

void PluginDesign::operate(std::string_view operation, const meng::agent::Request& request, meng::agent::Answer& answer) {
    Impl& impl = *impl_;
    impl.by(request);
    const auto plugins = impl.plugins();
    if (plugins.empty() && !impl.all) return answer.fail(openas::error_code::not_found, std::format("no plugin `{}` is here", impl.name));
    if (operation == "plugin.sources") {
        const auto texts = impl.files().texts();
        std::string out;
        for (const auto& [within, plugin] : plugins) {
            const std::string prefix = within.empty() ? std::string() : within + "/";
            std::string files, effects;
            for (const auto& [path, text] : texts)
                if (path.starts_with(prefix)) files += std::format("{}{{\"path\":{},\"kind\":{},\"bytes\":{}}}", files.empty() ? "" : ",", json_text(path), json_text(plugin_files::kind_of(path)), text.size());
            for (const std::string& effect : plugin->manifest.effects) effects += std::format("{}{}", effects.empty() ? "" : ",", json_text(effect));
            out += std::format(R"({}{{"plugin":{},"summary":{},"state":{},"why":{},"author":{},"effects":[{}],"sources":[{}]}})", out.empty() ? "" : ",", json_text(plugin->manifest.name),
                               json_text(plugin->manifest.summary), json_text(state_name(plugin->state)), json_text(plugin->why), json_text(plugin->author()), effects, files);
        }
        answer.data(std::format(R"({{"directory":{},"plugins":[{}]}})", json_text(mcpplibs::os::fs::generic_utf8(impl.directory())), out));
        return answer.result();
    }
    if (operation == "plugin.enable" || operation == "plugin.disable") {
        const std::string name = request["name"].text().value_or("");
        const auto found = std::ranges::find_if(plugins, [&](const auto& one) { return one.second->manifest.name == name; });
        if (found == plugins.end())
            return answer.fail(openas::error_code::not_found, std::format("no plugin `{}` is here", name), openas::exit_code::failed, std::format("[{}]", meng::agent::way_out("those there are", R"({"op":"plugin.sources"})")));
        const bool on = operation == "plugin.enable", was = found->second->state != PluginState::found;
        std::string undo;
        if (on != was) {
            auto done = on ? impl.host->enable(name) : impl.host->disable(name);
            if (done && on) done = impl.host->activate(name);
            if (done && on && impl.options.shows)
                if (done = impl.options.shows(*impl.host->find(name)); !done) (void)impl.host->disable(name);
            if (!done) return answer.fail(openas::error_code::failed, done.error());
            undo = std::format(R"({{"op":"plugin.{}","name":{}}})", on ? "disable" : "enable", json_text(name));
            answer.changed(found->first, "enabled", "set", on ? "true" : "false");
            answer.undo(undo);
        }
        answer.data(std::format(R"({{"plugin":{},"state":{}{}}})", json_text(name), json_text(state_name(impl.host->find(name)->state)), undo.empty() ? std::string() : std::format(R"(,"undo":{})", undo)));
        return answer.result();
    }
    if (operation == "plugin.edit") {
        // One file (`path`, and `text` or one stretch of it, `find` and `put`) or several at once (`files`: path → text, a
        // stretch, or null taking one out): what has to change together — a catalog and the code that defines it — put in by
        // one reload, one change, one undo.
        auto texts = impl.files().texts();
        std::vector<std::pair<std::string, std::optional<std::string>>> wanted;
        const auto take = [&](const std::string& path, std::expected<std::optional<std::string>, std::string> read) {
            if (!read) answer.fail(openas::error_code::invalid_argument, std::format("`{}`: {}", path, read.error()));
            else wanted.emplace_back(path, std::move(*read));
            return read.has_value();
        };
        const auto want = [&](const std::string& path, const mlibs::json::Node& value) {
            const auto now = texts.find(path);
            return take(path, meng::agent::read_source_edit(value, now == texts.end() ? nullptr : &now->second));
        };
        if (request["files"].is_object()) {
            for (const auto& [path, value] : request["files"].members())
                if (!want(path, value)) return;
        } else if (request["find"] || request["put"]) {
            const std::string path = request["path"].text().value_or("");
            const auto find = request["find"].text(), put = request["put"].text();
            const auto now = texts.find(path);
            if (!find || !put || now == texts.end())
                return answer.fail(openas::error_code::invalid_argument, "`find` and `put`, both texts, change one stretch of the file at `path`, which is there",
                                   openas::exit_code::failed, std::format("[{}]", meng::agent::way_out("its files", R"({"op":"plugin.sources"})")));
            auto made = meng::agent::with_stretch(now->second, *find, *put);
            if (!take(path, made ? std::expected<std::optional<std::string>, std::string>(std::move(*made)) : std::unexpected(made.error()))) return;
        } else if (!want(request["path"].text().value_or(""), request["text"])) {
            return;
        }
        if (wanted.empty())
            return answer.fail(openas::error_code::invalid_argument, "`plugin.edit` names a file (`path`, `text`) or several (`files`)", openas::exit_code::failed,
                               std::format("[{}]", meng::agent::way_out("its files", R"({"op":"plugin.sources"})")));
        for (const auto& [path, text] : wanted)
            if (!plugin_files::inside(path))
                return answer.fail(openas::error_code::invalid_argument, std::format("`{}` is no path inside the plugin's directory", path), openas::exit_code::failed,
                                   std::format("[{}]", meng::agent::way_out("its files", R"({"op":"plugin.sources"})")));
        const auto before = texts;
        std::string befores;
        for (const auto& [path, text] : wanted) {
            const auto found = texts.find(path);
            befores += std::format("{}{}:{}", befores.empty() ? "" : ",", json_text(path), found == texts.end() ? std::string("null") : meng::agent::source_json(found->second));
            if (text) texts[path] = *text;
            else if (found != texts.end()) texts.erase(found);
        }
        const std::string first = wanted.front().first;
        auto put = impl.files().apply(texts, meng::agent::Sources::Reason::edit);
        if (!put)
            return answer.fail(openas::error_code::failed, put.error(), openas::exit_code::failed,
                               std::format("[{}]", before.contains(first) ? meng::agent::way_out("the file as it is, to edit again", std::format(R"({{"op":"props","subject":"plugin","at":{}}})", json_text(first)))
                                                                          : meng::agent::way_out("how a new one comes, all its files in one edit", R"({"op":"describe","subject":"plugin","task":"add-a-plugin"})")));
        // Who edits it is its author from now on (the session's actor, never what a file says).
        for (const auto& [path, text] : wanted)
            if (const PluginEntry* const of = impl.of(path)) impl.host->edited(of->manifest.name, request.actor);
        const auto said = request["why"].text().value_or("");
        if (const auto kept = impl.commits(said.empty() ? std::format("{} edited", first) : std::string(said), request.actor); !kept) return answer.fail(openas::error_code::failed, kept.error());
        const std::string undo = std::format(R"({{"op":"plugin.edit","files":{{{}}}}})", befores);
        std::string paths;
        for (const auto& [path, text] : wanted) {
            answer.changed(path, "text", text ? "set" : "remove", text ? meng::agent::source_json(*text) : std::string("null"));
            paths += std::format("{}{}", paths.empty() ? "" : ",", json_text(path));
        }
        answer.undo(undo);
        answer.data(std::format(R"({{"paths":[{}],"lines":{},"author":{},"put":{},"undo":{}}})", paths, meng::agent::changed_lines_json(before, texts),
                                json_text(openas::format(request.actor)), *put, undo));
        return answer.result();
    }
    const auto named = std::ranges::find(history_operations, operation, &std::pair<std::string_view, std::string_view>::first);
    if (named == history_operations.end()) return answer.fail(openas::error_code::not_found, std::format("`{}` is no operation of `plugin`", operation));
    const std::string actor = openas::format(request.actor);
    std::string back;
    if (impl.options.beside && std::ranges::contains(std::array<std::string_view, 3>{"switch", "revert", "merge"}, named->second)) {
        if (const auto kept = impl.stands(); !kept) return answer.fail(openas::error_code::failed, kept.error());
        const auto head = impl.history->resolve("HEAD");
        back = named->second == "switch" ? std::format(R"({{"op":"plugin.history.switch","to":{}}})", json_text(impl.history->head_branch())) : std::format(R"({{"op":"plugin.history.revert","to":{}}})", json_text(head.value_or("")));
    }
    auto done = impl.operations->run(named->second, request.document->root(), actor);
    if (!done) {
        impl.operations->refuse(answer, done.error(), R"({"op":"plugin.history"})");
        return;
    }
    // A switch, a revert or a merge puts other files in: who did it is the author of what runs now.
    if (!impl.operations->undo.empty()) {
        for (const auto& [within, plugin] : impl.plugins())
            if (!impl.all) impl.host->edited(plugin->manifest.name, request.actor);
        answer.changed("", "", "set");
        answer.undo(back.empty() ? impl.operations->undo : back);
    }
    answer.data(*done);
    answer.result();
}

}  // namespace workbench
