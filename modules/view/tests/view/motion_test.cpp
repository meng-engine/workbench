// A participant's pointer over a window: on its way with a line behind it, and at rest the drawing omui makes by itself.
import std;
import mlibs.text.harfbuzz;
import workbench.view;
import omui.host.headless;
import mlibs.hash;
import mlibs.testing;
import meng.agent;
import mcpplibs.mtest;

using namespace mlibs::testing;
using namespace mcpplibs::mtest;
using namespace omui;

namespace {

mlibs::text::FontCollection& fonts() {
    static mlibs::text::FontCollection f = [] {
        mlibs::text::FontCollection c{mlibs::text::harfbuzz::shaper()};
        (void)c.add_defaults();
        return c;
    }();
    return f;
}

std::uint64_t hash_of(const mrender::raster::Surface& pixels) {
    Hash hash;
    for (int y = 0; y < pixels.height(); ++y) hash.bytes(std::as_bytes(std::span(pixels.row(y), static_cast<std::size_t>(pixels.width()))));
    return hash.value();
}

}  // namespace

static UTest cases{"workbench.view.motion", [] {
    workbench::show_acts();
    "the agent's pointer comes to First, then goes on its way to Second, a line behind it (D-435); once it has rested, the drawing of one that never moved"_test = [] {
        const auto scene = [](Headless& h) {
            h.mount("main", stack({.id = "page", .width = 420.0f, .height = 220.0f},
                                  {column({.id = "body", .padding = 24, .gap = 60},
                                          {button({.id = "first", .text = "First"}), button({.id = "second", .text = "Second"})}),
                                   agent_presence({.id = "presence", .trail = 0})}));
            h.settle();
        };
        const auto by_agent = [](Headless& h, std::string_view path) {
            Invocation call;
            call.actor = {"agent", "guide", {}};
            expect(eq(h.tree().act(path, "activate", call).exit_code().value_or(-1), std::int64_t{0}));
        };
        const auto has = [](Headless& h, std::string_view part) {
            const auto vectors = h.svg();
            return vectors && vectors->svg.contains(std::format(R"(data-part="{}")", part));
        };
        Headless moving(HeadlessOptions{.size = {420, 220}, .fonts = &fonts(), .parallel_raster = false});
        Headless still(HeadlessOptions{.size = {420, 220}, .fonts = &fonts(), .parallel_raster = false});
        still.runtime().set_motion_level(MotionLevel::off);
        scene(moving), scene(still);
        const std::uint64_t empty = hash_of(moving.pixels());

        // It comes in where it is, and becomes the corners round the whole of First once it has rested.
        by_agent(moving, "main/body/first"), by_agent(still, "main/body/first");
        moving.advance(seconds(0.05)), still.settle();
        const std::uint64_t coming = hash_of(moving.pixels()), at_first = hash_of(still.pixels());
        expect(coming != empty && coming != at_first) << "part-way in: neither nothing nor the drawing at rest";
        (void)moving.save_png(scratch_dir("agent-presence") / "entering.png");
        expect(!has(moving, "trail")) << "it has gone nowhere yet";
        // (Both past the few seconds their words stand.)
        still.advance(seconds(5));
        moving.advance(seconds(5));
        expect(hash_of(moving.pixels()) == hash_of(still.pixels())) << "rested: exactly the drawing without motion";

        by_agent(moving, "main/body/second"), by_agent(still, "main/body/second");
        still.settle();
        const std::uint64_t at_second = hash_of(still.pixels());
        std::set<std::uint64_t> way;
        bool line = false;
        for (int frame = 0; frame < 20; ++frame) moving.step(), way.insert(hash_of(moving.pixels())), line = line || has(moving, "trail");
        expect(way.size() > 15 && !way.contains(at_second) && line) << std::format("{} pictures of its way, a line behind it", way.size());
        (void)moving.save_png(scratch_dir("agent-presence") / "going.png");
        still.advance(seconds(5));
        moving.advance(seconds(5));
        expect(hash_of(moving.pixels()) == hash_of(still.pixels())) << "rested at Second, nothing left moving";
        expect(!has(moving, "trail"));
        const std::uint64_t rest = hash_of(moving.pixels());
        moving.advance(seconds(2));
        expect(hash_of(moving.pixels()) == rest);
    };

    "what one is about to do is under way until they do the next thing (D-470): the ring round their pointer breathes, how long it has been; then for a moment what they did; one note a participant"_test = [] {
        Headless h(HeadlessOptions{.size = {420, 220}, .fonts = &fonts()});
        h.mount("main", stack({.id = "page", .width = 420.0f, .height = 220.0f},
                              {column({.id = "body", .padding = 60, .gap = 18}, {button({.id = "save", .text = "Save", .variant = ButtonVariant::primary})}),
                               agent_presence({.id = "presence"})}));
        h.settle();
        Runtime& rt = h.runtime();
        const std::uint64_t empty = hash_of(h.pixels());
        rt.note({.actor = "agent:designer", .text = "A warmer Save", .node = "main/body/save", .under_way = true});
        const auto looks = [&](double later) {
            (void)h.step({}, rt.now() + seconds(later));
            return hash_of(h.pixels());
        };
        const std::uint64_t first = looks(1), then = looks(0.4);
        expect(first != empty && then != first) << "it breathes while the work goes on";
        expect(h.runtime().next_timer().has_value()) << "and wakes the window for it, not every refresh";
        const std::uint64_t counted = looks(6);
        expect(counted != then) << "after a while, for how long";
        // Its step, said through what carried it: the same participant's one note, not a second.
        rt.note({.actor = "agent:designer;via=service:development", .text = "Save is warmer", .node = "main/body/save"});
        expect(eq(rt.agent_notes().size(), std::size_t{1}));
        const std::uint64_t did = looks(0.5), rested = looks(10), later = looks(5);
        expect(did != counted && rested != did) << "what they did, for a moment";
        expect(rested != empty && later == rested) << "then they are there, at rest, and nothing moves";
        rt.note({.actor = "agent:designer"});
        h.settle();
        expect(rt.agent_notes().empty() && hash_of(h.pixels()) == empty) << "withdrawn, whoever carried it";
    };
}};
