// workbench.view:words — what plugins' views say, in the person's language: each active plugin's messages
// (`contributes.messages`, D-454) given to omui's languages under its name.
export module workbench.view:words;

import std;
import workbench;

export namespace workbench {

// The words of every plugin the host has found, as its manifest has them now; again after one is found or reloaded.
void speak(const PluginHost& plugins);
// Another whenever a word of theirs, or the person's language, is.
[[nodiscard]] std::uint64_t words_state();

}  // namespace workbench
