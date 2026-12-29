// workbench:apps — a plugin is an application (omui.app) that stands among others: what it says of itself, its code and what it
// keeps are omui.app's, here by the same names. What this package adds is how many of them live together.
export module workbench:apps;

export import omui.app;

export namespace workbench {

using omui::app::CardPlace, omui::app::DeskPlace, omui::app::EditorPlace, omui::app::WidgetPlace, omui::app::WindowPlace;
using omui::app::Interface, omui::app::Manifest, omui::app::Requirement, omui::app::Role, omui::app::Setting, omui::app::Tier, omui::app::Version;
using omui::app::declared_snapshot, omui::app::dotted_name, omui::app::interface_of, omui::app::load_manifest, omui::app::parse_version, omui::app::read_manifest;
using omui::app::role_name, omui::app::tier_name, omui::app::to_text, omui::app::version_text;

}  // namespace workbench
