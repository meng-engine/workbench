// How others' work is shown (tables.cppm). The motions of acts are the theme's with tables laid over them, and the
// presence layer is turned to the person's settings. Only what differs from what was last laid is set: with no table and
// the settings as they start, nothing of the window is touched.
module workbench.view;

import std;
import mcpplibs.os;
import omui.lang.ts;
import omui.ui.base;
import workbench;

namespace workbench {

namespace {

// A table of acts and where it is from.
struct Table {
    std::string from, json;
};

}  // namespace

void ActsTables::into(omui::Runtime* runtime, std::filesystem::path project) {
    runtime_ = runtime;
    project_ = std::move(project);
    tables_.clear(), shown_ = "full", pace_ = 1, node_ = {};
    over_.clear(), over_travel_.reset();
    if (!runtime_) return;
    name_ = runtime_->theme().name;
    under_ = laid_ = runtime_->theme().acts;
    under_travel_ = laid_travel_ = runtime_->theme().travel;
}

bool ActsTables::lay(const PluginHost& plugins, const Wanted& wanted) {
    if (!runtime_) return false;
    const auto before = std::tuple(shown_, pace_, left_out_);
    lay_tables(plugins, wanted.acts);
    turn_layer(wanted);
    return std::tie(shown_, pace_, left_out_) != before;
}

std::optional<bool> ActsTables::off() const {
    const omui::NodeId layer = runtime_ ? runtime_->find(omui::agent_presence_slot) : omui::NodeId{};
    if (runtime_ && runtime_->valid(layer)) return runtime_->get(layer, "shown").as_string() == "off";
    return std::nullopt;
}

void ActsTables::lay_tables(const PluginHost& plugins, std::string_view own) {
    std::vector<Table> tables;
    std::vector<std::string> unread;
    for (const PluginEntry* entry : plugins.plugins())
        if (entry->state == PluginState::active && !entry->manifest.acts.empty()) tables.push_back({std::format("plugin `{}`", entry->manifest.name), entry->manifest.acts});

    std::vector<std::filesystem::path> files;
    std::error_code error;
    if (!project_.empty())
        for (const auto& entry : std::filesystem::directory_iterator(project_ / "data", error)) {
            const std::string name = mcpplibs::os::fs::utf8(entry.path().filename());
            if (name.ends_with(".acts.xdef.ts") || name.ends_with(".acts.xdef.json")) files.push_back(entry.path());
        }
    std::ranges::sort(files);
    for (const std::filesystem::path& file : files) {
        const std::string name = std::format("data/{}", mcpplibs::os::fs::utf8(file.filename()));
        const auto source = mcpplibs::os::fs::read(file);
        if (!source) {
            unread.push_back(std::format("{}: cannot be read", name));
            continue;
        }
        auto [found, fresh] = read_.try_emplace(name);
        Read& read = found->second;
        if (fresh || read.source != std::string_view(*source)) read = {std::string(*source), omui::lang::ts::data_text(file)};
        if (!read.json) {
            unread.push_back(std::format("{}: {}", name, read.json.error()));
            continue;
        }
        const auto document = omui::parse_json(*read.json);
        const omui::Value* format = document ? document->get("$format") : nullptr;
        const omui::Value* acts = document ? document->get("acts") : nullptr;
        if (!format || format->as_string() != "acts@1" || !acts) unread.push_back(std::format("{}: no acts@1 document (`export default defineActs({{ … }})`)", name));
        else tables.push_back({name, acts->json()});
    }

    if (!own.empty() && own != "{}") tables.push_back({"participants.acts", std::string(own)});

    std::string text;
    for (const Table& table : tables) text += std::format("{}\n{}\n", table.from, table.json);
    for (const std::string& line : unread) text += std::format("{}\n", line);

    omui::Theme theme = runtime_->theme();
    const bool differs = theme.acts != laid_ || theme.travel != laid_travel_;
    // A theme put in place of the one laid on (a change of looks): the tables go over its motions.
    const bool replaced = theme.name != name_ || (differs && theme.acts == under_ && theme.travel == under_travel_);
    if (text == tables_ && !replaced) return;
    tables_ = std::move(text);
    if (replaced) {
        name_ = theme.name, under_ = theme.acts, under_travel_ = theme.travel;
        over_.clear(), over_travel_.reset();
    } else if (differs) {
        // What another has put over what was laid (a film its own table) stays over the tables.
        for (const auto& [key, motion] : theme.acts)
            if (const auto was = laid_.find(key); was == laid_.end() || was->second != motion) over_.insert_or_assign(key, motion);
        if (theme.travel != laid_travel_) over_travel_ = theme.travel;
    }
    theme.acts = under_, theme.travel = under_travel_;
    left_out_ = std::move(unread);
    for (const Table& table : tables) {
        const auto value = omui::parse_json(table.json);
        if (!value) {
            left_out_.push_back(std::format("{}: {}", table.from, value.error().text()));
            continue;
        }
        if (const auto put = omui::put_acts(theme, *value); !put)
            for (const omui::ActsProblem& problem : put.error()) left_out_.push_back(std::format("{}: {}: {}", table.from, problem.pointer, problem.message));
    }
    for (const auto& [key, motion] : over_) theme.acts.insert_or_assign(key, motion);
    if (over_travel_) theme.travel = *over_travel_;
    laid_ = theme.acts, laid_travel_ = theme.travel;
    if (theme.acts != runtime_->theme().acts || theme.travel != runtime_->theme().travel) runtime_->set_theme(std::move(theme));
}

void ActsTables::turn_layer(const Wanted& wanted) {
    const omui::NodeId node = runtime_->find(omui::agent_presence_slot);
    if (!runtime_->valid(node)) return;
    if (node != node_) node_ = node, shown_ = "full", pace_ = 1;  // a layer newly there is as its defaults are
    // Only a setting changed is put on the layer: who films the window turns it themselves.
    if (wanted.shown != shown_) runtime_->set(node, "shown", omui::Value(wanted.shown)), shown_ = wanted.shown;
    if (wanted.pace != pace_) runtime_->set(node, "pace", omui::Value(wanted.pace)), pace_ = wanted.pace;
}

}  // namespace workbench
