// Participants' acts drawn as they are seen at a moment (motion.cppm).
module workbench.view;

import std;
import omui.core;
import omui.view;
import omui.ui.base;
import meng.agent;
import mrender.vector;

namespace workbench {

using namespace omui::marks;

namespace {

class Motion final : public PresenceMotion {
public:
    void tell(const AgentPresence& layer, const meng::agent::Act& act, const meng::agent::Act* undone, double now, std::span<const Rect> foreseen) override;
    void paint(const AgentPresence& layer, PaintContext& ctx, std::span<const AgentPresenceState> everyone, std::vector<Rect>& taken, double& again) override;

private:
    // One of them as drawn over time: their acts, where their name stands from the pointer, the frames drawn last and those
    // that have gone since.
    struct Shown {
        ActsShown                    acts;
        // Its name: shaped once, its place from the pointer, found as the pointer comes to be still and kept until it goes.
        parts::Label                 label;
        hanim::Travel                name;
        bool                         named = false;
        std::optional<std::pair<double, bool>> still;  // since when, and whether left to the corners
        hanim::Vec2                  stands;
        std::vector<ParticipantMark> frames, leaving;
        double                       left = 0;
        std::optional<std::pair<Rect, double>> cornered;  // the corners round the thing they are at or go to, since when
        // Of an act's words: where they stand, from where the pointer stood, found once; and their text, its colours apart.
        struct Words {
            std::uint64_t               act = 0;
            Point                       stands;
            std::string                 of;
            struct Part {
                std::optional<Color> colour;
                parts::Label         label;
                float                width = 0;
            };
            std::vector<Part>           parts;
            Size                        size;
        };
        std::vector<Words>           words;
        std::vector<std::pair<std::string, parts::Icon>> icons;  // those its pieces draw, by name
    };
    struct Frame {
        const AgentPresence& layer;
        PaintContext&        ctx;
        std::vector<Rect>&   taken;
        double&              again;
        double               time;
    };
    void paint_one(const Frame& frame, const AgentPresenceState& now, Shown& shown, const ActsSeen& seen);
    void paint_piece(const Frame& frame, const AgentPresenceState& now, Shown& shown, const PieceSeen& piece);
    void paint_words(const Frame& frame, const AgentPresenceState& now, Shown& shown, const PieceSeen& piece);

    parts::Label                 tag_;
    std::map<std::string, Shown> shown_;  // by participant
};

// The line behind a pointer: as wide as what is left of it at each place, clearer towards its end.
void paint_trail(mrender::DisplayList& out, std::span<const hanim::TrailPoint> behind, Color ink, float width, float opacity) {
    std::array<Point, 64> along;
    std::array<double, 64> halves;
    const std::size_t count = std::min(behind.size(), along.size());
    for (std::size_t index = 0; index < count; ++index) along[index] = point_of(behind[index].at), halves[index] = width / 2 * behind[index].left;
    mrender::Path line;
    mlibs::geom::ribbon(std::span<const Point>(along).first(count), std::span<const double>(halves).first(count), line);
    if (line.empty()) return;
    const std::array<mrender::GradientStop, 2> stops{{{0, ink.with_alpha(ink.a * 0.75f * opacity)}, {1, ink.with_alpha(0)}}};
    mrender::Paint paint;
    paint.kind = mrender::Paint::Kind::gradient;
    paint.gradient = {.start = along[0], .end = along[count - 1], .stops = stops};
    out.fill_path(line, mrender::FillRule::nonzero, paint);
}


// Whether a place is within the layer. What stands beside one that is not goes to the layer's edge, and comes along with it.
bool in_view(const PaintContext& ctx, Point at) { return at.x >= 0 && at.y >= 0 && at.x <= ctx.size.width && at.y <= ctx.size.height; }

}  // namespace

void show_acts() {
    omui::provide_presence_motion([]() -> std::unique_ptr<PresenceMotion> { return std::make_unique<Motion>(); });
}

void Motion::tell(const AgentPresence& layer, const meng::agent::Act& act, const meng::agent::Act* undone, double now, std::span<const Rect> foreseen) {
    shown_[act.actor].acts.tell(act, undone, now, layer.place(), foreseen);
}

void Motion::paint(const AgentPresence& layer, PaintContext& ctx, std::span<const AgentPresenceState> all, std::vector<Rect>& taken, double& again) {
    Services& services = layer.window();
    const double now = services.now().count();
    const ActsLevel level = layer.level();
    const Frame frame{layer, ctx, taken, again, now};
    tag_.set_style("caption");
    tag_.set_max_lines(1);
    // What each one's acts come to at this moment: how it is seen, never what is. The book has where they point.
    const MarkPlace where = layer.place();
    const meng::agent::Presence* const book = services.presence();
    // The three that acted last in full, the others their pointers alone: more than that no one follows.
    constexpr std::size_t followed = 3;
    std::vector<std::pair<double, const AgentPresenceState*>> latest;
    for (const AgentPresenceState& one : all) latest.emplace_back(-shown_[one.actor].acts.told(), &one);
    std::ranges::stable_sort(latest, {}, [](const auto& one) { return one.first; });
    bool moving = false;
    std::vector<const ActsSeen*> seen(all.size());
    for (std::size_t index = 0; index < all.size(); ++index) {
        const AgentPresenceState& one = all[index];
        const std::size_t rank = static_cast<std::size_t>(std::ranges::find(latest, &one, [](const auto& each) { return each.second; }) - latest.begin());
        Shown& shown = shown_[one.actor];
        const meng::agent::Participant* known = book ? book->of(one.actor) : nullptr;
        std::optional<meng::agent::Pointed> pointed = known ? known->pointer : std::nullopt;
        double since = known ? std::min(known->pointed, now) : now;
        if (pointed && !where(pointed->target, nullptr)) pointed.reset(), since = now;  // not shown here now
        // Acting by calls alone, or said by a note to be at a node: there.
        if (!pointed && (!known || !known->pointer) && one.now && !one.now->bounds.empty()) pointed = meng::agent::Pointed{.target = {"ui", one.now->path}, .place = {}, .time = {}, .doing = {}}, since = one.now->at;
        shown.acts.point(pointed, since);
        seen[index] = &shown.acts.at(now, {.theme = &ctx.theme, .participant = one.actor, .role = one.role, .level = rank < followed ? level : std::max(level, ActsLevel::pointer), .pace = layer.props.pace}, where);
        moving = moving || seen[index]->moving;
        again = std::min({again, seen[index]->next, seen[index]->goes_on ? now + services.ambient_frame().count() : again});
    }
    for (std::size_t index = 0; index < all.size(); ++index) {
        Shown& shown = shown_[all[index].actor];
        paint_one(frame, all[index], shown, *seen[index]);
        moving = moving || !shown.leaving.empty() || now < shown.name.arrives().count();
        const float stay = ctx.theme.mark("pointer", all[index].actor).stay;
        if (seen[index]->pointer && stay > 0) {
            const double due = seen[index]->since + stay;
            if (now < due) again = std::min(again, due);
            else moving = moving || now < due + 0.25;
        }
    }
    // Those gone are forgotten.
    std::erase_if(shown_, [&](const auto& one) { return std::ranges::none_of(all, [&](const AgentPresenceState& each) { return each.actor == one.first; }) && one.second.acts.idle(now); });
    if (moving) services.moving(layer.layer()), services.invalidate_paint(layer.layer());
}

// One at work, at this moment of their acts: the frames of what they hold and have selected, the pieces of what they are
// doing, the line behind their pointer, the pointer and their name.
void Motion::paint_one(const Frame& frame, const AgentPresenceState& now, Shown& shown, const ActsSeen& seen) {
    auto& [layer, ctx, taken, again, time] = frame;
    Services& services = layer.window();
    const Theme& th = ctx.theme;
    const Rect self = services.bounds(layer.layer());
    const std::size_t others = taken.size();
    const MarkStyle &style = th.mark("pointer", now.actor), &label = th.mark("label", now.actor);
    const Color ink = mark_ink(th, style, now.hue);

    std::vector<ParticipantMark> drawn = layer.uncovered(now, th);
    for (ParticipantMark& one : drawn) one.box.x -= self.x, one.box.y -= self.y;
    const auto book_pointer = std::ranges::find(drawn, MarkKind::pointer, &ParticipantMark::kind);
    const std::optional<ParticipantMark> pointed = book_pointer == drawn.end() ? std::nullopt : std::optional(*book_pointer);
    std::erase_if(drawn, [](const ParticipantMark& one) { return one.kind == MarkKind::pointer; });

    // Frames: each drawn as its act draws it, then whole; one no longer there fades where it was.
    name_one(drawn, [&](const ParticipantMark&) { return !seen.pointer; });
    const auto same = [](const ParticipantMark& a, const ParticipantMark& b) { return a.kind == b.kind && a.subject == b.subject && a.address == b.address && a.property == b.property; };
    constexpr double fades = 0.16;
    if (!shown.leaving.empty() && time - shown.left >= fades) shown.leaving.clear();
    for (const ParticipantMark& was : shown.frames)
        if (std::ranges::none_of(drawn, [&](const ParticipantMark& one) { return same(one, was); })) {
            if (shown.leaving.empty()) shown.left = time;
            shown.leaving.push_back(was);
        }
    std::erase_if(shown.leaving, [&](const ParticipantMark& was) { return std::ranges::any_of(drawn, [&](const ParticipantMark& one) { return same(one, was); }); });
    for (ParticipantMark& gone : shown.leaving) gone.named = false, paint_mark(ctx, gone, tag_, nullptr, {}, {.pose = {}, .opacity = 1 - (time - shown.left) / fades});
    for (const ParticipantMark& one : drawn) {
        const meng::agent::ActKind made_by = one.kind == MarkKind::selection ? meng::agent::ActKind::select : one.kind == MarkKind::claim ? meng::agent::ActKind::hold : meng::agent::ActKind::type;
        paint_mark(ctx, one, tag_, &taken, one.named ? layer.words() : std::span<const Rect>(),
                   one.kind == MarkKind::focus ? hanim::RecipePose{} : shown.acts.frame(made_by, {one.subject, one.address}, time));
    }
    shown.frames = std::move(drawn);

    for (const PieceSeen& piece : seen.pieces)
        if (piece.piece->draw != "words") paint_piece(frame, now, shown, piece);

    if (seen.pointer && !style.hidden) {
        const Point at = *seen.pointer;
        const TravelStyle& travel = th.travel;
        const float there = seen.there;
        if (!seen.trail.empty())
            ctx.part({.role = "trail", .id = now.actor, .kind = mrender::PartKind::content}, [&] {
                if (travel.trail == "shadow" || travel.trail == "both")
                    for (std::size_t index = seen.trail.size() * 3 / 4; index > 0; index -= std::min<std::size_t>(index, seen.trail.size() / 4))
                        paint_figure(ctx, style, ink, point_of(seen.trail[index].at), seen.hand, there * 0.4f * static_cast<float>(seen.trail[index].left), 0);
                if (travel.trail == "line" || travel.trail == "both") paint_trail(ctx.list, seen.trail, ink, travel.width, there);
            });
        // At rest it becomes a dot at a place, and leaves a whole thing to the corners round it. One at work is not at rest.
        const std::optional<Work> working = work_of(now, time);
        const float gone = style.stay > 0 && !working ? static_cast<float>(std::clamp((time - seen.since - style.stay) / 0.2, 0.0, 1.0)) : 0.0f;
        const bool whole = pointed && (pointed->box.width > 0 || pointed->box.height > 0) && seen.at && seen.at->at == pointed->address && seen.at->subject == pointed->subject;
        const Rect figure{at.x - style.figure.hot.x, at.y - style.figure.hot.y, style.figure.box.width, style.figure.box.height};
        // Corners round the whole thing it is at; of one it is on its way to, before the pointer is there: a request is
        // seen at its place at once (F2), and the eye knows where to look.
        std::optional<Rect> cornered;
        if (seen.under_way && seen.act && !seen.act->targets.empty()) cornered = layer.place()(seen.act->targets.front(), nullptr);
        else if (whole && seen.pieces.empty() && !pointed->framed) cornered = pointed->box;
        if (cornered && (cornered->width > 0 || cornered->height > 0)) {
            const Rect corners = corners_of(*cornered);
            if (!shown.cornered || shown.cornered->first != corners) shown.cornered = {corners, time};
            const double drawn_in = std::clamp(0.4 + (time - shown.cornered->second) / 0.15, 0.0, 1.0);
            ctx.part({.role = "pointer", .id = std::format("{}|corners", now.actor), .allocation = corners, .kind = mrender::PartKind::box},
                     [&] { parts::agent_corners(ctx.list, corners, faded(ink, drawn_in * there), arm_of(*cornered), style.width); });
        } else {
            shown.cornered.reset();
        }
        if (working && !seen.under_way) {
            ctx.part({.role = "pointer", .id = std::format("{}|work", now.actor), .allocation = {at.x - 14, at.y - 14, 28, 28}}, [&] { paint_work(ctx.list, ink, at, time - working->since, there); });
            again = std::min(again, time + services.ambient_frame(30).count());
        }
        if (!whole || gone < 1)
            ctx.part({.role = "pointer", .id = now.actor, .allocation = figure},
                     [&] { paint_figure(ctx, style, ink, at, seen.hand, whole ? there * (1 - gone) : there, whole ? 0.0f : gone); });

        // Its name goes beside it; where it stands is looked for once it is still, and it goes there without a jump.
        if (!label.hidden && (whole || gone < 1)) {
            ParticipantMark said{.kind = MarkKind::pointer, .participant = now.actor, .role = {}, .hue = now.hue, .box = {}, .address = {}, .subject = {}, .property = {}, .subtree = false,
                                 .doing = doing_words(now, time, again), .rested = 0};
            const Size size = name_size(ctx, shown.label, pointing_words(said));
            const hanim::Vec2 beside_it{style.figure.box.width - style.figure.hot.x - 2.0, style.figure.box.height - style.figure.hot.y + 1.0};
            const bool rested = whole && gone >= 1;
            if (seen.under_way || !in_view(ctx, at)) {
                shown.still.reset(), shown.stands = beside_it;
            } else if (const std::pair still{seen.since, rested}; shown.still != still) {
                // Where it went along with the pointer, unless that covers more than another side; rested, beside the whole thing.
                const Rect along = within(ctx, at.x + static_cast<float>(beside_it.x), at.y + static_cast<float>(beside_it.y), size);
                // What it is at lower than a few names are tall — a bar, a row — would go under one: the name keeps off it.
                const std::span<const Rect> words = layer.words();
                std::vector<Rect> avoid(words.begin(), words.end());
                if (whole && pointed->box.height < 3 * size.height) avoid.push_back(pointed->box);
                const Rect pill = beside(ctx, rested ? corners_of(pointed->box) : figure, size, &taken, avoid, rested ? nullptr : &along);
                shown.still = still, shown.stands = {pill.x - at.x, pill.y - at.y};
            }
            const hanim::Vec2 stands = shown.stands;
            if (!shown.named) shown.name = hanim::Travel::standing(stands), shown.named = true;
            else if (std::abs(stands.x - shown.name.to().x) > 0.5 || std::abs(stands.y - shown.name.to().y) > 0.5)
                shown.name = shown.name.onward(seconds(time), stands, {.bend = 0, .least = seconds(0.14), .most = seconds(0.2)});
            const Point from = point_of(shown.name.at(seconds(time)));
            const Rect pill{std::clamp(at.x + from.x, 0.0f, std::max(0.0f, ctx.size.width - size.width)), std::clamp(at.y + from.y, 0.0f, std::max(0.0f, ctx.size.height - size.height)), size.width, size.height};
            // (The place it goes to is the one others keep off.)
            const Point settles = point_of(shown.name.to());
            taken.push_back(within(ctx, at.x + settles.x, at.y + settles.y, size));
            paint_name(ctx, shown.label, std::format("{}|pointer", now.actor), label, ink, pill, whole ? there : there * (1 - gone));
        }
    } else {
        shown.named = false;
    }
    std::erase_if(shown.words, [&](const Shown::Words& one) { return std::ranges::none_of(seen.pieces, [&](const PieceSeen& piece) { return piece.act == one.act && piece.piece->draw == "words"; }); });
    for (const PieceSeen& piece : seen.pieces)
        if (piece.piece->draw == "words" && !piece.words.empty()) paint_words(frame, now, shown, piece);
    layer.paint_card(ctx, now, taken, others, time, again);
}

// What an act came to in words, by where it was done: a colour named is shown, not spelt.
void Motion::paint_words(const Frame& frame, const AgentPresenceState& now, Shown& shown, const PieceSeen& seen) {
    auto& [layer, ctx, taken, again, time] = frame;
    const Theme& th = ctx.theme;
    const ActPiece& piece = *seen.piece;
    const Color own = mark_ink(th, th.mark("pointer", now.actor), now.hue);
    const Color ink = faded(piece.color.empty() ? own : th.color(piece.color, own), seen.look.opacity), on = faded(th.color("text"), seen.look.opacity);
    constexpr float swatch = 12, edge = 7, apart = 5;
    auto found = std::ranges::find(shown.words, seen.act, &Shown::Words::act);
    if (found == shown.words.end() || found->of != seen.words) {
        if (found == shown.words.end()) found = shown.words.insert(shown.words.end(), Shown::Words{});
        found->act = seen.act, found->of = std::string(seen.words), found->parts.clear(), found->size = {2 * edge, 0};
        const auto text = [&](std::string_view part) {
            while (part.starts_with(' ')) part.remove_prefix(1);
            while (part.ends_with(' ')) part.remove_suffix(1);
            if (part.empty()) return;
            auto& made = found->parts.emplace_back();
            made.label.set_style("caption");
            made.label.set_max_lines(1);
            made.label.set_text(std::string(part));
            const Size size = made.label.measure(ctx.services, th.color("text"), 280);
            made.width = size.width, found->size.height = std::max(found->size.height, size.height + 6);
        };
        std::string_view rest = found->of;
        while (!rest.empty()) {
            // `#rrggbb`, or with its alpha.
            std::size_t at = rest.find('#'), length = 0;
            for (; at != std::string_view::npos; at = rest.find('#', at + 1)) {
                length = 1;
                while (at + length < rest.size() && std::isxdigit(static_cast<unsigned char>(rest[at + length]))) ++length;
                if (length == 7 || length == 9) break;
            }
            if (at == std::string_view::npos) {
                text(rest);
                break;
            }
            text(rest.substr(0, at));
            found->parts.push_back({.colour = th.color(rest.substr(at, 7)), .label = {}, .width = swatch});
            rest.remove_prefix(at + length);
        }
        for (const auto& part : found->parts) found->size.width += part.width;
        if (!found->parts.empty()) found->size.width += apart * static_cast<float>(found->parts.size() - 1);
        found->size.height = std::max(found->size.height, swatch + 8);
        // Under the pointer's name, or where it covers least: found once, so that it stays as the name settles.
        const Point stood{seen.box.x, seen.box.y};
        const MarkFigure& figure = th.mark("pointer", now.actor).figure;
        found->stands = {figure.box.width - figure.hot.x - 2, figure.box.height - figure.hot.y + 24};
        if (in_view(ctx, stood)) {
            const Rect under = within(ctx, stood.x + found->stands.x, stood.y + found->stands.y, found->size);
            const Rect pill = beside(ctx, {stood.x - 2, stood.y - 2, 16, 20}, found->size, &taken, layer.words(), &under);
            found->stands = {pill.x - stood.x, pill.y - stood.y};
        }
    }
    const Rect pill = within(ctx, seen.box.x + found->stands.x, seen.box.y + found->stands.y, found->size);
    taken.push_back(pill);
    ctx.part({.role = "act", .id = std::format("{}|{}|{}", now.actor, seen.act, seen.index), .allocation = pill, .kind = mrender::PartKind::box}, [&] {
        with_pose(ctx.list, seen.look.pose, pill.center(), [&] {
            if (const auto shadow = th.shadows.find("sm"); shadow != th.shadows.end()) paint_shadow(ctx.list, pill, th.radii(6), shadow->second, static_cast<float>(seen.look.opacity));
            ctx.list.fill_round_rect(pill, th.radii(6), mrender::Paint::solid(faded(th.color("surface"), seen.look.opacity)));
            ctx.list.stroke_round_rect(pill, th.radii(6), 1, mrender::Paint::solid(faded(ink, 0.6)));
            float x = pill.x + edge;
            for (auto& part : found->parts) {
                if (part.colour) {
                    const Rect patch{x, pill.y + (pill.height - swatch) / 2, swatch, swatch};
                    ctx.list.fill_round_rect(patch, CornerRadii::all(3), mrender::Paint::solid(faded(*part.colour, seen.look.opacity)));
                    ctx.list.stroke_round_rect(patch, CornerRadii::all(3), 1, mrender::Paint::solid(faded(on, 0.25)));
                } else {
                    part.label.paint(ctx, {x, pill.y + 3}, on);
                }
                x += part.width + apart;
            }
        });
    });
}

// A piece of an act's motion as its recipe has it now.
void Motion::paint_piece(const Frame& on, const AgentPresenceState& now, Shown& shown, const PieceSeen& seen) {
    auto& [layer, ctx, taken, again, time] = on;
    using enum meng::agent::ActKind;
    const Theme& th = ctx.theme;
    const ActPiece& piece = *seen.piece;
    const MarkStyle& style = th.mark(seen.kind == hold ? "claim" : seen.kind == type ? "focus" : "selection", now.actor);
    // What is chosen or held keeps its frame: that one is drawn by the act, not a second.
    if (piece.draw == "frame" && (seen.kind == select || seen.kind == hold)) return;
    const Color own = mark_ink(th, th.mark("pointer", now.actor), now.hue);
    const Color ink = faded(piece.color.empty() ? own : th.color(piece.color, own), seen.look.opacity);
    if (ink.a <= 0) return;
    auto& out = ctx.list;
    const float width = piece.width > 0 ? piece.width : std::max(style.width, 2.0f);
    const Rect& box = seen.box;
    const Rect frame{box.x - 2, box.y - 2, box.width + 4, box.height + 4};
    const auto drawn = [&](const Rect& allocation, auto&& draw) {
        ctx.part({.role = "act", .id = std::format("{}|{}|{}", now.actor, seen.act, seen.index), .allocation = allocation, .kind = mrender::PartKind::box}, draw);
    };
    const mrender::StrokeStyle line{.width = width, .cap = mrender::LineCap::round, .join = mrender::LineJoin::round, .trim_start = static_cast<float>(seen.look.from), .trim_end = static_cast<float>(seen.look.to)};
    if (const std::string_view name = act_icon(piece.draw); !name.empty()) {
        // Over the pointer, away from its name: a disc of their ink, the icon in it.
        constexpr float radius = 9, side = 12;
        const Point tip{box.x, box.y};
        const float beside = tip.x + 15 + radius <= ctx.size.width ? 15.0f : -15.0f;
        const Point centre{tip.x + beside, std::max(radius, tip.y - 9)};
        const Rect disc{centre.x - radius, centre.y - radius, 2 * radius, 2 * radius};
        taken.push_back(disc);
        auto found = std::ranges::find(shown.icons, name, [](const auto& one) { return std::string_view(one.first); });
        if (found == shown.icons.end()) found = shown.icons.emplace(shown.icons.end(), std::string(name), parts::Icon{});
        if (!found->second.set(th, name)) return;
        drawn(disc, [&] {
            with_pose(out, seen.look.pose, centre, [&] {
                out.fill_round_rect(disc, CornerRadii::all(radius), mrender::Paint::solid(ink));
                found->second.paint(ctx, {centre.x - side / 2, centre.y - side / 2, side, side}, faded(th.color("on_accent", Color::white()), seen.look.opacity));
            });
        });
        return;
    }
    if (piece.draw == "ring") {
        // Round the place pointed at; one that turns shows its turning by a gap.
        const bool turns = seen.kind == run;
        const Rect round{box.x - 11, box.y - 11, 22, 22};
        drawn(round, [&] {
            with_pose(out, seen.look.pose, {box.x, box.y}, [&] {
                mrender::Path ring;
                ring.add_circle({box.x, box.y}, 11);
                mrender::StrokeStyle around = line;
                if (turns) around.trim_end = 0.72f;
                out.stroke_path(ring, around, mrender::Paint::solid(ink));
            });
        });
        return;
    }
    if (box.width <= 0 && box.height <= 0) return;  // a point: nothing of it to frame
    if (piece.draw == "frame") return drawn(frame, [&] { paint_frame(out, th, style, ink, frame, {.pose = seen.look.pose, .opacity = 1, .from = seen.look.from, .to = seen.look.to}, width); });
    if (piece.draw == "handles")
        return drawn(frame, [&] {
            with_pose(out, seen.look.pose, frame.center(), [&] {
                constexpr float side = 6;
                for (const Point at : {Point{frame.x, frame.y}, Point{frame.right(), frame.y}, Point{frame.x, frame.bottom()}, Point{frame.right(), frame.bottom()}}) {
                    const Rect handle{at.x - side / 2, at.y - side / 2, side, side};
                    out.fill_round_rect(handle, CornerRadii::all(1), mrender::Paint::solid(faded(th.color("surface"), seen.look.opacity)));
                    out.stroke_round_rect(handle, CornerRadii::all(1), 1.5f, mrender::Paint::solid(ink));
                }
            });
        });
    if (piece.draw == "corners")
        return drawn(corners_of(box), [&] { with_pose(out, seen.look.pose, box.center(), [&] { parts::agent_corners(out, corners_of(box), ink, arm_of(box), width); }); });
    if (piece.draw == "wash" || piece.draw == "ghost") {
        return drawn(box, [&] {
            with_pose(out, seen.look.pose, box.center(), [&] {
                out.fill_round_rect(box, th.radii(style.radius), mrender::Paint::solid(faded(ink, 0.14)));
                if (piece.draw == "ghost") out.stroke_round_rect(box, th.radii(style.radius), width, mrender::Paint::solid(ink));
            });
        });
    }
    std::optional<mrender::Path> shape;
    if (piece.draw == "underline") {
        shape.emplace();
        shape->move_to({box.x, box.bottom() + 3}).line_to({box.right(), box.bottom() + 3});
    } else if (auto own_shape = parts::shape_of(piece.draw)) {
        shape = own_shape->transformed({box.width, 0, 0, box.height, box.x, box.y});
    }
    if (shape) drawn(box, [&] { with_pose(out, seen.look.pose, box.center(), [&] { out.stroke_path(*shape, line, mrender::Paint::solid(ink)); }); });
}

}  // namespace workbench
