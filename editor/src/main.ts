import { bootstrap } from "./app";

const root = document.getElementById("b2d-app");
if (!root) throw new Error("missing #b2d-app");

void bootstrap(root);
