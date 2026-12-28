// Who workbench is (D-515): read by the lint and the export; it lands at the root of meng-engine/workbench.
import { defineProject } from "mlibs/define";

export default defineProject({
    name: "workbench",
    display: "workbench",
    summary: "The base of an interface people and agents share, made of plugins: which there are, what each may do, how each runs, and what becomes of it.",
    packages: "workbench",
    tier: "framework",
    layer: 4,
    repository: "https://github.com/meng-engine/workbench",
    dependsOn: ["mlibs", "magent", "mrender", "hanim", "omui"],
    lint: {
        layers: { tools: "tools" },
        closures: [
            // what a desktop's core takes of it: no toolkit, no engine
            { package: "workbench", never: ["omui.core", "omui.viewdoc", "meng.sdk", "sunrisepeak.hanim", "mcpplibs.mrender", "mstudio"] },
        ],
    },
});
