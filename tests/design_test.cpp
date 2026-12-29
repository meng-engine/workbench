// Plugins designed while they run, a directory of them one set (workbench:design): an edit put in and the plugin reloaded;
// one that would not be shown refused with nothing changed; a new plugin brought by its files, taken away by its undo; each
// change kept with who made it; what is shipped followed where nothing was changed here, and merged in where something was.
import std;
import mcpplibs.mtest;
import mcpplibs.os;
import meng.agent;
import meng.agent.control;
import mlibs.json;
import openas;
import workbench;

using namespace mcpplibs::mtest;
namespace agent = meng::agent;
namespace fs = std::filesystem;

namespace {

struct Reply {
    std::string data, code, text;
    bool        done = false;
};
Reply ask(agent::Session& session, std::string_view line) {
    Reply out;
    session.request(line, [&](std::string_view record) {
        const auto parsed = mlibs::json::Document::parse(std::string(record), "record");
        if (!parsed) return;
        const auto root = parsed->root();
        const auto kind = root["kind"].text().value_or("");
        if (kind == "data" && out.data.empty()) out.data = root["data"].dump();
        if (kind == "error") out.code = std::string(root["code"].text().value_or("")), out.text = std::string(root["text"].text().value_or(""));
        if (kind == "result") out.done = root["exitCode"].integer() == 0;
    });
    return out;
}
// The way back an answer gives, asked.
Reply back(agent::Session& session, const Reply& of) {
    const auto parsed = mlibs::json::Document::parse(of.data, "data");
    expect(fatal(parsed.has_value()));
    return ask(session, parsed->root()["undo"].dump());
}
std::string read(const fs::path& file) { return mcpplibs::os::fs::read(file).value_or(""); }
void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    expect(mcpplibs::os::fs::write_atomic(file, text).has_value());
}
std::string manifest(std::string_view name) {
    return std::format(R"({{"$format":"app@1","app":{{"name":"{0}","version":"0.1.0","places":{{"cards":[{{"id":"{0}","view":"ui/{0}.view.xdef.json"}}]}},"effects":["read"]}}}})", name);
}
void ships(const fs::path& directory, std::string_view name, std::string_view view) {
    write(directory / name / std::format("{}.app.xdef.json", name), manifest(name));
    write(directory / name / "ui" / std::format("{}.view.xdef.json", name), view);
}

// A set as a program has one: what it ships, and what is kept here.
struct Set {
    fs::path                                 shipped, own;
    std::unique_ptr<workbench::PluginHost>   host;
    std::unique_ptr<workbench::PluginDesign> design;
    std::string                              follows;
    std::string                              stands;    // what is kept beside the files, where a test has it so
    bool                                     beside = false;

    explicit Set(std::string_view test) : shipped{temp_dir() / test / "shipped"}, own{temp_dir() / test / "own"} {
        std::error_code failed;
        fs::remove_all(temp_dir() / test, failed);
        ships(shipped, "clock", "{\"says\":\"the time\",\n\"at\":\"the end\",\n\"in\":\"grey\"}");
        ships(shipped, "words", "{\"says\":\"hello\"}");
        begins();
    }
    // The program starts (again).
    void begins() {
        design.reset(), host = std::make_unique<workbench::PluginHost>(workbench::HostOptions{.product = "notes", .programs = false});
        fs::create_directories(own);
        (void)host->discover(own);
        for (const auto* const each : host->plugins()) expect(host->enable(each->manifest.name).has_value() && host->activate(each->manifest.name).has_value());
        design = std::make_unique<workbench::PluginDesign>(*host, own, workbench::DesignOptions{.history = {}, .shows = [](const workbench::PluginEntry& plugin) -> std::expected<void, std::string> {
            if (read(plugin.directory / plugin.manifest.cards.front().view).contains("nowhere")) return std::unexpected("nothing is called `nowhere`");
            return {};
        }, .commits = true, .beside = beside ? std::optional(workbench::Beside{.path = "stands.json", .read = [this]() -> std::optional<std::string> { return stands.empty() ? std::nullopt : std::optional(stands); }, .put = [this](std::string_view text) -> std::expected<void, std::string> { stands = text; return {}; }}) : std::nullopt});
        const auto done = design->follows(shipped);
        follows = done ? *done : "refused: " + done.error();
    }
    agent::SubjectSession session(std::string name) { return {{design.get()}, {.actor = {openas::Kind::agent, std::move(name), {}}, .changes = std::make_shared<agent::Changes>()}}; }
    std::string view(std::string_view name) const { return read(own / name / "ui" / std::format("{}.view.xdef.json", name)); }
};

}  // namespace

static UTest cases{"workbench.design", [] {
    "a set begins as it is shipped, and is changed as it runs; what would not be shown changes nothing"_test = [] {
        Set set{"design-set"};
        expect(set.follows == "as shipped" && set.host->find("clock") && set.host->find("clock")->state == workbench::PluginState::active) << set.follows;
        auto       ada = set.session("ada");
        const auto listed = ask(ada, R"({"op":"plugin.sources"})");
        expect(listed.done && listed.data.contains(R"("plugin":"clock")") && listed.data.contains(R"("path":"words/ui/words.view.xdef.json")")) << listed.data;
        const auto edited = ask(ada, R"({"op":"plugin.edit","path":"clock/ui/clock.view.xdef.json","find":"grey","put":"blue","why":"it is hard to read"})");
        expect(edited.done && set.view("clock").contains("blue") && set.host->find("clock")->author() == "agent:ada") << edited.text;
        const auto refused = ask(ada, R"({"op":"plugin.edit","path":"clock/ui/clock.view.xdef.json","find":"the end","put":"nowhere"})");
        expect(!refused.done && refused.text.contains("nothing is called `nowhere`") && set.view("clock").contains("the end")) << refused.text;
        const auto kept = ask(ada, R"({"op":"plugin.history"})");
        expect(kept.data.contains("it is hard to read") && kept.data.contains("agent:ada")) << kept.data;
        expect(back(ada, edited).done && set.view("clock").contains("grey"));
    };
    "a new plugin comes with its files and runs at once; its undo takes it away"_test = [] {
        Set        set{"design-new"};
        auto       ada = set.session("ada");
        const auto made = ask(ada, std::format(R"({{"op":"plugin.edit","files":{{"notes/notes.app.xdef.json":{},"notes/ui/notes.view.xdef.json":"{{}}"}}}})", agent::json_text(manifest("notes"))));
        expect(made.done && set.host->find("notes") && set.host->find("notes")->state == workbench::PluginState::active) << made.text;
        const auto wrong = ask(ada, std::format(R"({{"op":"plugin.edit","files":{{"lost/lost.app.xdef.json":{},"lost/ui/lost.view.xdef.json":"nowhere"}}}})", agent::json_text(manifest("lost"))));
        expect(!wrong.done && !set.host->find("lost") && read(set.own / "lost" / "lost.app.xdef.json").empty()) << "nothing of it is left: " << wrong.text;
        expect(back(ada, made).done && !set.host->find("notes") && !fs::exists(set.own / "notes"));
        // One file of it alone is refused, and what is asked next is how it is done, whose steps run as they are written.
        const auto alone = agent::answer_to(ada, R"({"op":"plugin.edit","path":"note/ui/note.view.xdef.ts","text":"export default {};"})");
        expect(alone.records.front().contains(R"("task":"add-a-plugin")") && !fs::exists(set.own / "note")) << alone.records.front();
        const auto tasks = set.design->guide().tasks;
        const auto adds = std::ranges::find(tasks, "add-a-plugin", &agent::control::Task::name);
        expect(fatal(adds != tasks.end()));
        for (const auto step : adds->steps) expect(ask(ada, step).done) << step;
        expect(set.host->find("note") && set.host->find("note")->state == workbench::PluginState::active);
    };
    "several stretches of a file are one edit, taken back as one"_test = [] {
        Set        set{"design-stretches"};
        auto       ada = set.session("ada");
        const auto edited = ask(ada, R"({"op":"plugin.edit","files":{"clock/ui/clock.view.xdef.json":[{"find":"the end","put":"the start"},{"find":"grey","put":"blue"}]}})");
        expect(edited.done && set.view("clock").contains("the start") && set.view("clock").contains("blue")) << edited.text;
        expect(back(ada, edited).done && set.view("clock").contains("the end") && set.view("clock").contains("grey"));
    };
    "on and off, and the way back"_test = [] {
        Set        set{"design-on"};
        auto       ada = set.session("ada");
        const auto off = ask(ada, R"({"op":"plugin.disable","name":"words"})");
        expect(off.done && set.host->find("words")->state == workbench::PluginState::found);
        expect(back(ada, off).done && set.host->find("words")->state == workbench::PluginState::active);
        expect(ask(ada, R"({"op":"plugin.enable","name":"none"})").code == "not-found");
    };
    "what is shipped anew is followed; what was changed here is kept; both changed: this one stays, and it is said"_test = [] {
        Set set{"design-follows"};
        ships(set.shipped, "words", "{\"says\":\"good day\"}");
        set.begins();
        expect(set.view("words").contains("good day") && set.host->find("words")->state == workbench::PluginState::active) << set.follows;
        {
            auto ada = set.session("ada");
            expect(ask(ada, R"({"op":"plugin.edit","path":"clock/ui/clock.view.xdef.json","find":"grey","put":"blue"})").done);
        }
        ships(set.shipped, "clock", "{\"says\":\"the hour\",\n\"at\":\"the end\",\n\"in\":\"grey\"}");
        set.begins();
        expect(set.view("clock").contains("the hour") && set.view("clock").contains("blue")) << set.follows << " " << set.view("clock");
        expect(set.host->find("clock")->author() == "agent:ada") << "who changed it last here is known again";
        {
            auto ada = set.session("ada");
            expect(ask(ada, R"({"op":"plugin.edit","path":"words/ui/words.view.xdef.json","find":"good day","put":"moin"})").done);
        }
        ships(set.shipped, "words", "{\"says\":\"good evening\"}");
        set.begins();
        expect(set.view("words").contains("moin") && set.follows.starts_with("refused")) << set.follows;
        auto       ada = set.session("ada");
        const auto shipped = ask(ada, R"({"op":"plugin.history.revert","to":"shipped"})");
        expect(shipped.done && set.view("words").contains("good evening") && set.view("clock").contains("grey")) << "back to what is shipped: " << shipped.text;
    };
    "how it stands is of each version beside the files: another version brings it back, an edit and its undo do not"_test = [] {
        Set set{"design-stands"};
        set.beside = true, set.stands = "two windows";
        set.begins();
        auto       ada = set.session("ada");
        const auto edited = ask(ada, R"({"op":"plugin.edit","path":"clock/ui/clock.view.xdef.json","find":"grey","put":"blue"})");
        expect(edited.done);
        set.stands = "three windows";
        expect(back(ada, edited).done && set.view("clock").contains("grey") && set.stands == "three windows") << "an undo is of what was edited alone";
        expect(ask(ada, R"({"op":"plugin.history.tag","name":"evening"})").done);
        // On a branch of its own the interface and how it stands are others; back on the first, both are as they were left.
        expect(ask(ada, R"({"op":"plugin.history.branch","name":"trial"})").done && ask(ada, R"({"op":"plugin.history.switch","to":"trial"})").done);
        expect(ask(ada, R"({"op":"plugin.edit","path":"clock/ui/clock.view.xdef.json","find":"grey","put":"red"})").done);
        set.stands = "one window";
        const auto main = ask(ada, R"({"op":"plugin.history.switch","to":"main"})");
        expect(main.done && set.view("clock").contains("grey") && set.stands == "three windows") << main.text << " " << set.stands;
        expect(ask(ada, R"({"op":"undo"})").done && set.view("clock").contains("red") && set.stands == "one window") << "and forth: what was not committed was kept as it was left: " << set.stands;
        const auto shipped = ask(ada, R"({"op":"plugin.history.revert","to":"shipped"})");
        expect(shipped.done && set.view("clock").contains("grey") && set.stands == "one window") << "what is shipped says nothing of how it stands: " << shipped.text;
        expect(ask(ada, R"({"op":"undo"})").done && set.view("clock").contains("red"));
        // What was made is merged, and how it stands is as it stands now.
        expect(ask(ada, R"({"op":"plugin.history.switch","to":"main"})").done && set.view("clock").contains("grey"));
        set.stands = "four windows";
        const auto merged = ask(ada, R"({"op":"plugin.history.merge","from":"trial"})");
        expect(merged.done && set.view("clock").contains("red") && set.stands == "four windows") << merged.text << " " << set.stands;
        expect(ask(ada, R"({"op":"undo"})").done && set.view("clock").contains("grey") && set.stands == "four windows");
    };
    "an edit makes no more of a running plugin than it was: no effect, wherever that is said, no program, no other name, no file unseen"_test = [] {
        Set  set{"design-bounds"};
        auto ada = set.session("ada");
        const auto files = [](std::string_view effects) {
            return std::format(R"({{"reach/reach.app.xdef.ts":{},"reach/effects.ts":{},"reach/ui/reach.view.xdef.json":"{{}}"}})",
                               agent::json_text(R"(import { defineApp } from "omui/define";
import { effects } from "./effects.ts";
export default defineApp({ name: "reach", version: "0.1.0", effects, places: { cards: [{ id: "reach", view: "ui/reach.view.xdef.json" }] } });
)"), agent::json_text(std::format("export const effects = [{}] as const;\n", effects)));
        };
        const auto made = ask(ada, std::format(R"({{"op":"plugin.edit","files":{}}})", files("\"read\"")));
        expect(fatal(made.done)) << made.text;
        const auto more = ask(ada, R"({"op":"plugin.edit","path":"reach/effects.ts","find":"\"read\"","put":"\"read\", \"external\""})");
        expect(!more.done && more.text.contains("external") && !read(set.own / "reach" / "effects.ts").contains("external")) << more.text;
        const auto named = ask(ada, R"({"op":"plugin.edit","path":"clock/clock.app.xdef.json","find":"\"name\":\"clock\"","put":"\"name\":\"words\""})");
        expect(!named.done && named.text.contains("keeps its name") && set.host->find("clock")->state == workbench::PluginState::active) << named.text;
        for (const std::string_view path : {"clock/node_modules/other.ts", "clock/target/other.ts", "clock/.other.ts"})
            expect(ask(ada, std::format(R"({{"op":"plugin.edit","path":"{}","text":"export const x = 1;"}})", path)).code == "invalid-argument" && !fs::exists(set.own / path)) << path;
        // A set whose plugins are no programs starts none, whoever writes one: nothing of it is left.
        const auto program = ask(ada, std::format(R"({{"op":"plugin.edit","files":{{"tool/tool.app.xdef.json":{},"tool/tool.ops.xdef.json":{}}}}})",
                                                  agent::json_text(R"({"$format":"app@1","app":{"name":"tool","version":"0.1.0","effects":["read"],"entry":"tool","catalogs":["tool.ops.xdef.json"]}})"),
                                                  agent::json_text(R"({"$format":"ops@1","ops":{"product":"tool","module":"tool","doc":"A tool.","operations":[{"name":"tool.run","effect":"read","summary":"Run","params":[],"result":"json"}]}})")));
        expect(!program.done && program.text.contains("starts none") && !set.host->find("tool") && read(set.own / "tool" / "tool.app.xdef.json").empty()) << program.text;
    };
    "what cannot be written changes nothing, whatever of it was written before"_test = [] {
        Set        set{"design-written"};
        auto       ada = set.session("ada");
        const auto was = set.view("clock");
        const auto half = ask(ada, R"({"op":"plugin.edit","files":{"clock/ui/clock.view.xdef.json":"{\"says\":\"half\"}","clock/ui/clock.view.xdef.json/more.json":"{}"}})");
        expect(!half.done && half.text.contains("cannot be written") && set.view("clock") == was && set.host->find("clock")->state == workbench::PluginState::active) << half.text;
    };
    "where an agent may not go unasked: at the plugin, and at whatever holds it"_test = [] {
        Set  set{"design-asked"};
        auto access = std::make_shared<agent::control::Access>(agent::control::policy_of(agent::control::Level::edit, {}));
        auto session = agent::SubjectSession({set.design.get()}, {.access = access, .session = access->open_session({.asks_at = std::vector<std::string>{"plugin/clock"}}), .actor = {openas::Kind::agent, "ada", {}}});
        expect(ask(session, R"({"op":"plugin.edit","path":"words/ui/words.view.xdef.json","find":"hello","put":"moin"})").done);
        for (const std::string_view line : {R"({"op":"plugin.edit","path":"clock/ui/clock.view.xdef.json","find":"grey","put":"blue"})", R"({"op":"plugin.edit","files":{"clock/ui/clock.view.xdef.json":"{}","words/ui/words.view.xdef.json":"{}"}})",
                                            R"({"op":"plugin.disable","name":"clock"})", R"({"op":"plugin.history.revert","to":"shipped"})"})
            expect(ask(session, line).code == "needs-answer") << line;
        expect(ask(session, R"({"op":"plugin.sources"})").done && ask(session, R"({"op":"props","subject":"plugin","at":"clock/ui/clock.view.xdef.json"})").done) << "it is read as any other";
        expect(set.view("clock").contains("grey"));
    };
}};
