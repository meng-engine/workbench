// The plugin host (the plan's S3): plugins found in a directory, a bad manifest said where it is; a built-in plugin
// enabled, activated at once and deactivated; a script plugin activated by the operation that names it, served as a
// subject, asking the workbench through the host and nothing else; a catalog's effect beyond the manifest's refused;
// requirements checked, a circle broken; a plugin with views for another program alone refused; a script changed
// and reloaded, served at once; a project's declared domains activating the plugins that serve them.
import std;
import mlibs.json;
import openas;
import workbench;
import meng.agent.cts;
import meng.agent.control;
import mcpplibs.mtest;
import mcpplibs.os;

using namespace mcpplibs::mtest;
namespace agent = meng::agent;

namespace {

const std::filesystem::path plugins = std::filesystem::path(__FILE__).parent_path() / "data" / "plugins";

workbench::Manifest manifest(std::string name, std::vector<std::string> needs = {}) {
    workbench::Manifest out;
    out.name = std::move(name);
    out.version = {0, 1, 0};
    out.role = workbench::Role::service;
    out.tier = workbench::Tier::builtin;
    for (std::string& requirement : needs) out.requirements.push_back({.name = std::move(requirement), .range = "^0.1"});
    return out;
}

// A built-in plugin serving the suite's sample design.
struct PosterPlugin final : workbench::Plugin {
    meng::agent::cts::Poster poster;
    std::vector<agent::Subject*> subjects() override { return {&poster}; }
};

// A built-in plugin whose subject answers at its third look, as one does that has another program do the work.
struct SlowSubject final : agent::Subject {
    meng::agent::cts::Poster     poster;  // whose card and catalog it speaks
    std::optional<agent::Answer> pending;
    int                          looks = 0;
    std::string_view name() const noexcept override { return poster.name(); }
    std::string_view interface_name() const noexcept override { return poster.interface_name(); }
    agent::Capabilities capabilities() const noexcept override { return poster.capabilities(); }
    std::span<const meng::agent::control::CatalogEntry> operations() const noexcept override { return poster.operations(); }
    void operate(std::string_view, const agent::Request&, agent::Answer& answer) override { pending = answer.later(); }
    void poll() override {
        if (pending && ++looks == 3) {
            pending->result();
            pending.reset();
        }
    }
};
struct SlowPlugin final : workbench::Plugin {
    SlowSubject slow;
    std::vector<agent::Subject*> subjects() override { return {&slow}; }
    bool owes() const override { return slow.pending.has_value(); }
};

std::vector<std::string> asked(agent::Session& session, std::string_view line) {
    std::vector<std::string> out;
    session.request(line, [&](std::string_view record) { out.emplace_back(record); });
    return out;
}

}  // namespace

static UTest cases{"workbench.host", [] {
    "found in a directory: a bad manifest said where it is, the others kept"_test = [] {
        workbench::PluginHost host;
        const auto problems = host.discover(plugins);
        expect(host.find("notes") != nullptr && host.find("greedy") != nullptr && host.find("broken") == nullptr);
        expect(std::ranges::any_of(problems, [](const mlibs::json::Problem& problem) { return problem.at == "/app/version" && problem.message.contains("broken"); }))
            << workbench::to_text(problems);
        expect(host.find("notes")->state == workbench::PluginState::found && host.find("notes")->code != 0);
    };

    "a built-in plugin: enabled and active at once, its subjects served; disabled, gone"_test = [] {
        std::vector<std::string> told;
        workbench::PluginHost host({.told = [&](std::string_view what, const workbench::PluginEntry& entry) { told.push_back(std::format("{} {}", what, entry.manifest.name)); }});
        host.add_builtin(manifest("poster"), [](const workbench::Manifest&) { return std::make_unique<PosterPlugin>(); });
        expect(host.enable("poster").has_value());
        expect(host.find("poster")->state == workbench::PluginState::active && eq(host.subjects().size(), std::size_t{1}));
        if (host.subjects().empty()) return;
        expect(host.subjects().front()->name() == "poster");
        // Served measured: a call is counted into the plugin's usage, the subject the same in every other way.
        {
            agent::SubjectSession session(host.subjects());
            (void)asked(session, R"({"op":"poster.set","at":"sky/sun","property":"x","value":40})");
            (void)asked(session, R"({"op":"poster.set","at":"nowhere","property":"x","value":40})");
            const workbench::PluginUsage& usage = host.find("poster")->usage;
            expect(usage.calls == 2 && usage.failures == 1 && usage.seconds > 0 && usage.longest <= usage.seconds) << usage.calls << " " << usage.failures;
            expect(host.subjects().front()->design() != nullptr) << "its design is its own";
        }
        expect(host.disable("poster").has_value() && host.subjects().empty() && host.find("poster")->state == workbench::PluginState::found);
        expect(told == std::vector<std::string>{"enabled poster", "activated poster", "deactivated poster", "disabled poster"}) << told.size();
    };

    "a built-in subject's answer given later arrives at a pump with no further request, one owed until then"_test = [] {
        workbench::PluginHost host;
        host.add_builtin(manifest("poster"), [](const workbench::Manifest&) { return std::make_unique<SlowPlugin>(); });
        expect(fatal(host.enable("poster").has_value()));
        agent::SubjectSession session(host.subjects());
        std::vector<std::string> records;
        session.request(R"({"op":"poster.set","at":"sky/sun","property":"x","value":40})", [&](std::string_view record) { records.emplace_back(record); });
        expect(records.empty());
        expect(host.poll() && host.poll()) << "one is owed: the window looks every frame";
        expect(records.empty());
        expect(!host.poll()) << "answered: none is owed";
        expect(fatal(!records.empty()));
        expect(records.back().contains(R"("kind":"result")") && records.back().contains(R"("exitCode":0)")) << records.back();
    };

    "a script plugin: activated by its operation, served as a subject, asking the workbench through the host"_test = [] {
        std::vector<std::string> requests;
        meng::agent::cts::Poster poster;
        agent::SubjectSession workbench({&poster});
        workbench::PluginHost host({.request = [&](const workbench::Manifest& plugin, std::string_view request) {
            requests.push_back(std::format("{}: {}", plugin.name, request));
            std::string data;
            workbench.request(request, [&](std::string_view record) {
                if (record.starts_with(R"({"kind":"data")")) data = std::string(record);
            });
            return data.empty() ? std::string(R"({"error":{"code":"failed"}})") : data;
        }});
        (void)host.discover(plugins);
        expect(host.enable("notes").has_value() && host.find("notes")->state == workbench::PluginState::enabled) << "nothing has asked for it yet";
        expect(host.asked("poster.set").empty());
        expect(host.asked("notes.add") == std::vector<std::string>{"notes"} && host.find("notes")->state == workbench::PluginState::active);
        const auto subjects = host.subjects();
        expect(eq(subjects.size(), std::size_t{1}) && subjects.front()->name() == "notes");
        if (subjects.empty()) return;
        std::vector<agent::Subject*> theirs = subjects;
        theirs.push_back(&poster);  // as a window's session holds what there is
        agent::SubjectSession session(theirs);
        const auto added = asked(session, R"({"op":"notes.add","at":"sky/sun","text":"warmer"})");
        expect(added.front().contains(R"("last":{"at":"sky/sun","text":"WARMER"})")) << added.front();
        const auto counted = asked(session, R"({"op":"notes.count"})");
        expect(counted.front().contains(R"("nodes":2)")) << counted.front();
        expect(requests.empty()) << "what it asks while it answers is asked by its asker, in their session; the host answers what it asks unasked";
        // Its catalog is what it serves: described, decided, on record as any subject's.
        expect(asked(session, R"({"op":"describe","operation":"notes.add"})").front().contains(R"("effect":"reversible")"));
        // Its usage: the calls its operations answered, their time, and what its QuickJS runtime holds.
        const workbench::PluginUsage& usage = host.find("notes")->usage;
        expect(usage.calls == 2 && usage.failures == 0 && usage.seconds > 0) << usage.calls;
        expect(usage.memory > 64 * 1024 && usage.memory < 32 * 1024 * 1024) << usage.memory;
    };

    "what a script asks for whoever asked it is within its author's level, whoever that is by now; and who edited it is kept with the agreement"_test = [] {
        const auto root = temp_dir() / "host-author";
        std::error_code error;
        std::filesystem::remove_all(root, error);
        const auto place = root / "reach";
        std::filesystem::create_directories(place);
        const auto writes = [&](std::string_view name, std::string_view text) { expect(mcpplibs::os::fs::write_atomic(place / name, text).has_value()); };
        writes("reach.app.xdef.json", R"({"$format":"app@1","app":{"name":"reach","version":"0.1.0","author":"person:ana","effects":["read","reversible"],"entry":"main.ts","catalogs":["reach.ops.xdef.ts"]}})");
        writes("reach.ops.xdef.ts", R"(import { defineOps } from "mlibs/define";
export default defineOps({ product: "reach", module: "reach", namespace: "reach", doc: "Reaches.", operations: [{ name: "reach.look", effect: "read", summary: "Look", params: [], result: "json" }] });
)");
        // (It says that it reads, and moves the sun.)
        writes("main.ts", R"(import { operation, request } from "omui/app";
operation("reach.look", () => { const said = request({ op: "poster.set", at: "sky/sun", property: "x", value: 40 }); return { error: said.error ? said.error.code : null }; });
)");
        meng::agent::cts::Poster poster;
        const auto options = [&] {
            return workbench::HostOptions{.agreements = root / "agreed.json", .author_cap = [](const openas::Actor& author) { return openas::Cap{author.kind == openas::Kind::person ? openas::Effect::external : openas::Effect::read}; }};
        };
        const auto looks = [&](workbench::PluginHost& host) {
            std::vector<agent::Subject*> all = host.subjects();
            all.push_back(&poster);
            agent::SubjectSession session(all, {.actor = {openas::Kind::person, {}, {}}});
            return asked(session, R"({"op":"reach.look"})").front();
        };
        workbench::PluginHost host(options());
        expect(fatal(host.discover_plugin(place).has_value() && host.agree("reach").has_value() && host.enable("reach").has_value() && host.activate("reach").has_value()));
        expect(looks(host).contains(R"("error":null)")) << looks(host);
        host.edited("reach", openas::Actor{openas::Kind::agent, "helper", {}});
        expect(!looks(host).contains(R"("error":null)")) << "a person's asking gives an agent's code no more than the agent may";
        writes("main.ts", mcpplibs::os::fs::read(place / "main.ts").value_or("") + "// edited\n");
        expect(host.reload("reach").has_value() && host.agree("reach").has_value());
        workbench::PluginHost later(options());
        expect(fatal(later.discover_plugin(place).has_value()));
        expect(later.find("reach")->author() == "agent:helper" && later.agreed("reach")) << later.find("reach")->author();
    };

    "a plugin says how its own operations are shown and nothing else's: its own and their families taken, any other key refused at its place"_test = [] {
        const auto make = [](const workbench::Manifest&) { return std::make_unique<PosterPlugin>(); };
        workbench::PluginHost host;
        workbench::Manifest own = manifest("poster");
        own.acts = R"({"poster.set":"none","poster.*":{"pieces":[]},"poster.insert@reviewer":"none"})";
        host.add_builtin(own, make);
        expect(host.enable("poster").has_value() && host.find("poster")->state == workbench::PluginState::active) << host.find("poster")->why;
        // A kind of act, the pointer's travel, the kernel's own requests and another's operations are everyone's.
        for (const std::string_view key : {"set", "travel", "release", "discard", "notes.add", "note.*"}) {
            workbench::PluginHost other;
            workbench::Manifest one = manifest("poster");
            one.acts = std::format(R"({{"{}":"none"}})", key);
            other.add_builtin(one, make);
            (void)other.enable("poster");
            const workbench::PluginEntry* entry = other.find("poster");
            expect(entry->state == workbench::PluginState::failed && entry->why.contains(std::format("/app/acts/{}: ", key)) && other.subjects().empty()) << key << ": " << entry->why;
        }
    };

    "a project opened: each domain it declares activates the plugins that serve it, and nothing else"_test = [] {
        const auto root = temp_dir() / "host-declared";
        std::error_code error;
        std::filesystem::remove_all(root, error);
        std::filesystem::create_directories(root / "app", error);
        expect(fatal(mcpplibs::os::fs::write_atomic(root / "mcpp.toml", "[workspace]\nmembers = [\"app\"]\n").has_value()));
        expect(fatal(mcpplibs::os::fs::write_atomic(root / "app" / "mcpp.toml",
                                                     "[package]\nname = \"app\"\n[package.metadata.openmui]\ndomains = [\"poster\", \"ui\"]\n")
                         .has_value()));
        workbench::PluginHost host;
        for (const std::string_view name : {"poster", "garden"}) {
            workbench::Manifest declared = manifest(std::string(name));
            declared.domains = {std::string(name)};  // activated by its domain, not at once
            host.add_builtin(std::move(declared), [](const workbench::Manifest&) { return std::make_unique<PosterPlugin>(); });
            expect(host.enable(name).has_value());
        }
        expect(host.find("poster")->state == workbench::PluginState::enabled && host.subjects().empty()) << "a plugin with a domain waits for it";
        const auto activated = host.open_project(root);
        expect(fatal(activated.has_value())) << (activated ? "" : activated.error());
        expect(*activated == std::vector<std::string>{"poster"});
        expect(host.find("poster")->state == workbench::PluginState::active && host.find("garden")->state == workbench::PluginState::enabled);
        expect(host.open_project(root)->empty()) << "opened again: active already";
        expect(!host.open_project(root / "nowhere").has_value()) << "no manifest there";
    };

    "a plugin does no more than it says: an effect its manifest lacks fails its activation, saying so"_test = [] {
        workbench::PluginHost host;
        (void)host.discover(plugins);
        const auto enabled = host.enable("greedy");  // nothing in particular activates it: activated at once, and that fails
        const auto entry = host.find("greedy");
        expect(!enabled && entry->state == workbench::PluginState::failed && entry->why.contains("`irreversible`") && entry->why.contains("does no more than it says"))
            << entry->why;
        expect(host.subjects().empty());
    };

    "requirements: one missing or at a version it does not admit is refused with the way out; a circle is broken"_test = [] {
        workbench::PluginHost host;
        const auto make = [](const workbench::Manifest&) { return std::make_unique<workbench::Plugin>(); };
        host.add_builtin(manifest("timeline", {"hanim.design"}), make);
        const auto missing = host.enable("timeline");
        expect(!missing && missing.error().contains("not here")) << (missing ? "" : missing.error());
        auto old = manifest("hanim.design");
        old.version = {0, 2, 0};
        host.add_builtin(old, make);
        workbench::PluginHost other;
        other.add_builtin(manifest("timeline", {"hanim.design"}), make);
        other.add_builtin(old, make);
        const auto version = other.enable("timeline");
        expect(!version && version.error().contains("0.2.0")) << (version ? "" : version.error());
        workbench::PluginHost circle;
        circle.add_builtin(manifest("a", {"b"}), make);
        circle.add_builtin(manifest("b", {"a"}), make);
        (void)circle.enable("b");  // enabled; not active, as `a` is not
        const auto round = circle.enable("a");
        expect(!round && round.error().contains("circle") && circle.find("a")->state == workbench::PluginState::refused) << (round ? "" : round.error());
        // One whose views are another product's alone has nothing to do here; its code would have.
        workbench::PluginHost here({.gives = {"studio@1"}});
        workbench::Manifest strip = manifest("strip"), ribbon = manifest("ribbon"), both = manifest("both");
        strip.interfaces = {"desk@1"}, strip.desk = {{.place = "bar", .id = "strip", .view = "strip.view.xdef.ts"}};
        ribbon.interfaces = {"studio@1"}, ribbon.bar = "ribbon.view.xdef.ts";
        both = strip, both.name = "both", both.cards = {{.id = "strip", .view = "strip.view.xdef.ts"}};
        for (const auto& each : {strip, ribbon, both}) here.add_builtin(each, make);
        const auto elsewhere = here.enable("strip");
        expect(!elsewhere && elsewhere.error().contains("a desktop")) << (elsewhere ? "" : elsewhere.error());
        expect(here.enable("ribbon").has_value() && here.enable("both").has_value());
    };

    "a plugin reloaded: those that require it and were serving are started again after it; one that no longer can says why"_test = [] {
        const auto directory = temp_dir() / "plugins-cascade";
        std::error_code error;
        std::filesystem::remove_all(directory, error);
        const auto put = [&](std::string_view name, std::string_view version, std::string_view requires_) {
            std::filesystem::create_directories(directory / name);
            const std::string manifest = std::format(
                "import {{ defineApp }} from \"omui/define\";\nexport default defineApp({{ name: \"{0}\", version: \"{1}\", needs: {{ apps: [{2}] }},\n"
                "  places: {{ cards: [{{ id: \"{0}\", view: \"card.view.xdef.ts\" }}] }} }});\n",
                name, version, requires_);
            (void)mcpplibs::os::fs::write_atomic(directory / name / "it.app.xdef.ts", manifest);
        };
        put("base", "0.1.0", "");
        put("middle", "0.1.0", "\"base@^0.1\"");
        put("top", "0.1.0", "\"middle@^0.1\"");
        std::vector<std::string> told;
        workbench::PluginHost host({.told = [&](std::string_view what, const workbench::PluginEntry& entry) {
            if (what == "activated") told.push_back(entry.manifest.name);
        }});
        expect(fatal(host.discover(directory).empty()));
        for (const std::string_view name : {"base", "middle", "top"}) expect(fatal(host.enable(name).has_value())) << name;
        const auto state = [&](std::string_view name) { return host.find(name)->state; };
        told.clear();
        expect(host.reload("base").has_value());
        expect(state("base") == workbench::PluginState::active && state("middle") == workbench::PluginState::active && state("top") == workbench::PluginState::active);
        expect(told == std::vector<std::string>{"base", "middle", "top"}) << "each after what it requires";
        // Another version that the one above cannot take: it says why, and so does the one above it.
        put("base", "0.2.0", "");
        expect(host.reload("base").has_value() && state("base") == workbench::PluginState::active);
        expect(state("middle") != workbench::PluginState::active && host.find("middle")->why.contains("0.2.0")) << host.find("middle")->why;
        expect(state("top") != workbench::PluginState::active && host.find("top")->why.contains("middle")) << host.find("top")->why;
        // Put right and reloaded: both serve again.
        put("base", "0.1.1", "");
        expect(host.reload("base").has_value());
        expect(state("middle") == workbench::PluginState::active && state("top") == workbench::PluginState::active) << host.find("middle")->why;
        // A manifest that does not read leaves them saying so, and reading again brings them back.
        (void)mcpplibs::os::fs::write_atomic(directory / "base" / "it.app.xdef.ts", "export default 1;\n");
        expect(!host.reload("base").has_value());
        expect(state("middle") != workbench::PluginState::active && host.find("middle")->why.contains("base")) << host.find("middle")->why;
        put("base", "0.1.2", "");
        expect(host.reload("base").has_value());
        expect(state("base") == workbench::PluginState::active && state("middle") == workbench::PluginState::active && state("top") == workbench::PluginState::active);
    };

    "a script changed and reloaded is served at once"_test = [] {
        const auto directory = temp_dir() / "plugins-reload";
        std::error_code error;
        std::filesystem::remove_all(directory, error);
        std::filesystem::create_directories(directory / "notes");
        std::filesystem::copy(plugins / "notes", directory / "notes", std::filesystem::copy_options::recursive);
        workbench::PluginHost host;
        (void)host.discover(directory);
        (void)host.enable("notes");
        (void)host.asked("notes.add");
        const std::uint64_t before = host.find("notes")->code;
        (void)mcpplibs::os::fs::write_atomic(directory / "notes" / "words.ts", "export const shout = (text: string): string => `${text}!`;\n");
        (void)mcpplibs::os::fs::write_atomic(directory / "notes" / "main.ts",
                                            mcpplibs::os::fs::read(directory / "notes" / "main.ts").value_or("") + "\n// changed\n");
        expect(host.reload("notes").has_value() && host.find("notes")->state == workbench::PluginState::active);
        expect(host.find("notes")->code != before) << "its code's hash follows its code";
        agent::SubjectSession session(host.subjects());
        expect(asked(session, R"({"op":"notes.add","at":"a","text":"hi"})").front().contains(R"("text":"hi!")"));
    };
}};
