// workbench.view:tables — how acts are shown, as data laid over the theme's own (D-435, D-437): a plugin's operations have
// the motions its manifest names, a project its own, a person theirs over all.
export module workbench.view:tables;

import std;
import omui.core;
import omui.view;
import workbench;

export namespace workbench {

// The tables laid over a window's theme, each active plugin's, the project's (`data/*.acts.xdef.ts`) and the person's, in
// that order, and its presence layer turned as the person wants it.
class ActsTables {
public:
    void into(omui::Runtime* runtime, std::filesystem::path project);
    // As the person has it: how much is shown, how fast, and their own table (acts@1's `acts`, as JSON; empty: none).
    struct Wanted {
        std::string shown = "full";
        double      pace = 1;
        std::string acts;
    };
    // True when what it shows changed.
    bool lay(const PluginHost& plugins, const Wanted& wanted);
    // Whether nothing of the others is drawn: the layer as it is, turned by the person's setting or by who films the
    // window; none where there is no layer.
    [[nodiscard]] std::optional<bool> off() const;
    [[nodiscard]] const std::vector<std::string>& left_out() const noexcept { return left_out_; }

private:
    void lay_tables(const PluginHost& plugins, std::string_view own);
    void turn_layer(const Wanted& wanted);

    omui::Runtime* runtime_ = nullptr;
    std::filesystem::path project_;
    // The motions under the tables (the theme's own, by its name), those another put over them since, and the ones
    // last set.
    std::string name_;
    std::map<std::string, omui::ActMotion, std::less<>> under_, over_, laid_;
    omui::TravelStyle under_travel_, laid_travel_;
    std::optional<omui::TravelStyle> over_travel_;
    std::string tables_;  // the tables laid last, as one text
    // A project's data module evaluated, by its file, until its text changes.
    struct Read {
        std::string source;
        std::expected<std::string, std::string> json;
    };
    std::map<std::string, Read, std::less<>> read_;
    std::vector<std::string> left_out_;
    // The layer turned, and what to.
    omui::NodeId node_{};
    std::string shown_;
    double pace_ = 1;
};

}  // namespace workbench
