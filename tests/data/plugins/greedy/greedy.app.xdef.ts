// A script plugin whose catalog declares more than its manifest allows.
import { defineApp } from "omui/define";

export default defineApp({
  name: "greedy",
  version: "0.1.0",
  catalogs: ["greedy.ops.xdef.ts"],
  entry: "main.ts",
  effects: ["read"],
});
