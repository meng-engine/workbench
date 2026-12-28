// workbench.view:documents — a plugin's view as the document it is: evaluated from its declaration, ready for
// omui.viewdoc. Where it stands and what it is given is the program's whose place it is.
export module workbench.view:documents;

import std;
import omui.viewdoc;

export namespace workbench {

// A view document's JSON: its declaration evaluated (`defineView` from "openmui/define"), or its snapshot (`….json`);
// why it is none.
[[nodiscard]] std::expected<std::string, std::string> read_view(const std::filesystem::path& file);
// What is wrong with one, a line each, at its place in the file.
[[nodiscard]] std::string said_of(const std::vector<omui::viewdoc::Diagnostic>& diagnostics, std::string_view file);

}  // namespace workbench
