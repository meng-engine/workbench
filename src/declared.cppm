// workbench:declared — a declaration in TypeScript evaluated to its snapshot, for the kinds this package owns (xdef):
// `plugin@1` and `cases@1` (a plugin's cases), each defined by `workbench/define` (`definePlugin`, `defineCases`), and for
// those of a program that has plugins, which gives its own define modules beside.
export module workbench:declared;

import std;
import mlibs.json;
import mlibs.ts;

export namespace workbench {

inline constexpr std::string_view define_name = "workbench/define";
// The define module's JavaScript: `definePlugin`, `defineCases`.
[[nodiscard]] std::string define_module();

// A declaration's snapshot: `<name>.<kind>.xdef.ts` evaluated, or a `….xdef.json` read as it is; `kind` is the one it
// must be. `beside`: the define modules of other owners it may import too (a cut is hanim's, a table of acts omui's).
// Error: the problems, at the file's place.
[[nodiscard]] std::expected<std::string, std::vector<mlibs::json::Problem>> declared_snapshot(const std::filesystem::path& file, std::string_view kind, mlibs::ts::DataOptions beside = {});

}  // namespace workbench
