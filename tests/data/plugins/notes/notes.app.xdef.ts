// A script plugin: notes on a design's nodes, kept by asking the workbench (it has no store of its own).
import { defineApp } from "omui/define";

export default defineApp({
  name: "notes",
  version: "0.1.0",
  catalogs: ["notes.ops.xdef.ts"],
  entry: "main.ts",
  starts: { operations: ["notes.*"] },
  effects: ["read", "reversible"],
});
